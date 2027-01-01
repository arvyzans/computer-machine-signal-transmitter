#include "protection.hpp"
#include "core.hpp"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
namespace cm {
using namespace std;
static void constrain(sqlite3* db){
    sqlite3_busy_timeout(db,3000);
    sqlite3_limit(db,SQLITE_LIMIT_LENGTH,1024*1024);
    sqlite3_limit(db,SQLITE_LIMIT_SQL_LENGTH,65536);
    if(sqlite3_db_config(db,SQLITE_DBCONFIG_DEFENSIVE,1,nullptr)!=SQLITE_OK)
        throw PublicError("SQLite defensive mode unavailable");
}
Rows Store::sql(string query, vector<string> args){
    sqlite3_stmt *raw=nullptr;
    if(sqlite3_prepare_v2(db,query.c_str(),-1,&raw,nullptr)!=SQLITE_OK) throw PublicError("Database operation failed");
    unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)> statement(raw,sqlite3_finalize);
    int i=0;
    for(auto& a:args)
        if(sqlite3_bind_text(raw,++i,a.c_str(),-1,SQLITE_TRANSIENT)!=SQLITE_OK) throw PublicError("Database operation failed");
    Rows result;
    int rc;
    size_t budget=16*1024*1024;
    while((rc=sqlite3_step(raw))==SQLITE_ROW){
        vector<string> row;
        for(int j=0;j<sqlite3_column_count(raw);j++){
            auto p=sqlite3_column_text(raw,j);
            size_t bytes=sqlite3_column_bytes(raw,j);
            if(bytes+sizeof(string)>budget||result.size()>=100000) throw PublicError("Database result limit exceeded");
            budget-=bytes+sizeof(string);
            row.emplace_back(p?(const char*)p:"",bytes);
            if(row.back().find('\0')!=string::npos) throw PublicError("Invalid stored text");
        }
        result.push_back(row);
    }
    if(rc!=SQLITE_DONE) throw PublicError("Database operation failed");
    return result;
}
Store::Store(Access access){
    try{
        auto path=fs::canonical(home())/"cmst.sqlite3";
        if(access==Access::ReadOnly){
            struct stat info{};
            if(lstat(path.c_str(),&info)||!S_ISREG(info.st_mode)||info.st_nlink!=1||
               info.st_uid!=geteuid()||(info.st_mode&0077))
                throw PublicError("FAIL Missing or unsafe database • authorize explicitly before diagnostics");
            if(sqlite3_open_v2(path.c_str(),&db,SQLITE_OPEN_READONLY|SQLITE_OPEN_NOFOLLOW,nullptr)!=SQLITE_OK)
                throw PublicError("FAIL Cannot open database read-only");
            constrain(db);
            sql("PRAGMA trusted_schema=OFF");
            sql("PRAGMA query_only=ON");
            auto schema=sql("PRAGMA user_version");
            if(schema!=Rows{{"2"}}&&schema!=Rows{{"3"}}) throw PublicError("FAIL Unsupported database version");
            return;
        }
        // Avoid closing an extra descriptor on a database with active SQLite locks.
        struct stat st{};
        if(lstat(path.c_str(),&st)==0){
            if(!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||st.st_nlink!=1||
               ((st.st_mode&0777)!=0600&&chmod(path.c_str(),0600)))
                throw PublicError("Unsafe database file");
        }else if(errno!=ENOENT) throw PublicError("Cannot inspect database");
        if(sqlite3_open_v2(path.c_str(),&db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_NOFOLLOW,nullptr)!=SQLITE_OK)
            throw PublicError("Cannot open private database");
        constrain(db);
        sql("PRAGMA trusted_schema=OFF");
        sql("PRAGMA secure_delete=ON");
        sql("PRAGMA foreign_keys=ON");
        sql("BEGIN IMMEDIATE");
        auto version=sql("PRAGMA user_version")[0][0];
        if(version=="0"){
            sql("CREATE TABLE prefs(key TEXT PRIMARY KEY,value TEXT)");
            sql("CREATE TABLE logs(utc TEXT,message TEXT)");
            sql("CREATE TABLE profiles(key TEXT PRIMARY KEY,utc TEXT,mean REAL,sd REAL)");
            sql("CREATE TABLE sessions(id INTEGER PRIMARY KEY AUTOINCREMENT,utc TEXT,mode TEXT,origin TEXT)");
            sql("CREATE TABLE samples(session INTEGER REFERENCES sessions ON DELETE CASCADE,utc TEXT,ms INTEGER,dbm REAL,device TEXT,channel INTEGER,band TEXT,ema REAL,variance REAL,PRIMARY KEY(session,ms))");
            sql("CREATE INDEX timestamps ON samples(utc)");
            sql("CREATE TABLE events(session INTEGER REFERENCES sessions ON DELETE CASCADE,utc TEXT,state TEXT,score REAL)");
            sql("PRAGMA user_version=1");
        }else if(version!="1"&&version!="2"&&version!="3") throw PublicError("Unsupported database version");
        if(version=="0"||version=="1"){
            sql("ALTER TABLE events ADD COLUMN duration_ms INTEGER");
            sql("ALTER TABLE events ADD COLUMN ended_utc TEXT");
            sql("PRAGMA user_version=2");
        }
        // Additive extensions preserve v2 interoperability with existing transtart installs.
        sql("CREATE TABLE IF NOT EXISTS traffic_samples(series TEXT,utc TEXT,elapsed REAL,dt REAL,down REAL,up REAL,received INTEGER,sent INTEGER)");
        sql("CREATE INDEX IF NOT EXISTS traffic_time ON traffic_samples(utc)");
        sql("CREATE INDEX IF NOT EXISTS traffic_series ON traffic_samples(series)");
        sql("CREATE TABLE IF NOT EXISTS calibration_details(key TEXT PRIMARY KEY REFERENCES profiles(key) ON DELETE CASCADE, variance REAL, hz REAL, duration_ms INTEGER, count INTEGER)");
        // Revocation must remain possible when settings or retention fail.
        if(access==Access::Authorization){
            sql("COMMIT");
            return;
        }
        auto age="-"+to_string(config().retention_days)+" days";
        // A running monitor holds an exclusive lock. A crash releases it automatically.
        for(auto& row:sql("SELECT id FROM sessions WHERE utc < strftime('%Y-%m-%dT%H:%M:%fZ','now',?) LIMIT 10000",{age})){
            auto path=home()/("session-"+row[0]+".lock");
            int fd=open(path.c_str(),O_RDWR|O_NOFOLLOW|O_EXLOCK|O_NONBLOCK);
            if(fd<0 && errno!=ENOENT) continue;
            if(fd>=0){
                unlink(path.c_str());
                close(fd);
            }
            sql("DELETE FROM sessions WHERE id=?",{row[0]});
        }
        for(string table:{"logs","profiles","traffic_samples"})
            sql("DELETE FROM "+table+" WHERE utc < strftime('%Y-%m-%dT%H:%M:%fZ','now',?)",{age});
        sql("COMMIT");
    }catch(...){sqlite3_close(db);throw;}
}
Store::~Store(){sqlite3_close(db);}
bool Store::allowed(){return !sql("SELECT 1 FROM prefs WHERE key='authorized' AND value='yes'").empty();}
void Store::authorize(bool yes){
    if(!yes){
        // A failed audit write must never restore the previous grant.
        sql("DELETE FROM prefs WHERE key='authorized'");
        log("Restricted mode");
        return;
    }
    protect::transaction(*this,[&]{
        sql("INSERT OR REPLACE INTO prefs VALUES('authorized','yes')");
        log("Hardware authorized");
    });
}
void Store::log(string msg){sql("INSERT INTO logs VALUES(?,?)",{now(),msg});}
optional<Baseline> Store::profile(string key){
    auto r=sql("SELECT mean,sd,d.variance,d.hz,d.duration_ms FROM profiles JOIN calibration_details d USING(key) WHERE key=? AND d.count=20 AND julianday('now')-julianday(utc)  >= 0 AND julianday('now')-julianday(utc) < 1",{key});
    if(r.empty()) return {};
    Baseline b{protect::numeric<double>(r[0][0]),protect::numeric<double>(r[0][1])};
    auto variance=protect::numeric<double>(r[0][2]);
    auto hz=protect::numeric<double>(r[0][3]);
    auto duration=protect::numeric<long long>(r[0][4]);
    if(!protect::validBaseline(b)||variance<0||abs(variance-b.sd*b.sd)>0.00001||
       duration<=0||hz<=0||abs(hz-19000./duration)>0.000001) return {};
    return b;
}
void record(Store& db,string id,const Frame& f){
    auto& s=f.sample;
    db.sql("INSERT INTO samples VALUES(?,?,?,NULLIF(?,''),?,?,?,NULLIF(?,''),NULLIF(?,''))",
        {id,s.utc,to_string(s.ms),s.dbm?format("{}",*s.dbm):"",s.device,to_string(s.channel),s.band,
        s.dbm?format("{}",f.ema):"",s.dbm?format("{}",f.variance):""});
}
string Store::save(const vector<Sample>& rows){
    validate(rows);
    sql("BEGIN IMMEDIATE");
    try {
        auto id=sql("INSERT INTO sessions(utc,mode,origin) VALUES(?,'import',?) RETURNING id",
                    {now(),rows[0].origin})[0][0];
        Filter filter;
        for(auto& s:rows) record(*this,id,filter.push(s,{},3));
        sql("COMMIT");
        return id;
    }catch(...){sql("ROLLBACK");throw;}
}
void Store::visitSession(const string& id,const SampleVisitor& visitor){
    long long cursor=-1;
    string previousUTC;
    size_t count=0;
    sql("BEGIN");
    try{
        for(;;){
            auto rows=sql("SELECT s.utc,s.ms,s.dbm,s.device,s.channel,s.band,t.origin FROM samples s "
                          "JOIN sessions t ON s.session=t.id WHERE t.id=? AND s.ms>? ORDER BY s.ms LIMIT 512",
                          {id,to_string(cursor)});
            vector<Sample> page;
            for(auto& v:rows){
                Sample s;
                s.utc=v[0];s.ms=protect::numeric<long long>(v[1]);s.device=v[3];s.channel=protect::numeric<int>(v[4]);s.band=v[5];s.origin=v[6];
                if(!v[2].empty())s.dbm=protect::numeric<double>(v[2]);
                page.push_back(s);
                if(++count>500000)throw PublicError("Sample limit exceeded");
            }
            if(page.empty())break;
            validate(page);
            if(page.front().utc<previousUTC) throw PublicError("Stored timestamps move backward");
            previousUTC=page.back().utc;
            bool more=true;
            for(auto& s:page)if(!visitor(s)){more=false;break;}
            if(!more||page.size()<512)break;
            cursor=page.back().ms;
        }
        if(!count)throw PublicError("Session has no recorded readings");
        sql("COMMIT");
    }catch(...){sql("ROLLBACK");throw;}
}
vector<Sample> Store::load(string id){
    vector<Sample> rows;
    visitSession(id,[&](const Sample& s){rows.push_back(s);return true;});
    return rows;
}
string Store::report(string type){
    string q="SELECT utc,message FROM logs ORDER BY rowid DESC LIMIT 100";
    if(type=="calibrations") q="SELECT p.utc,p.key,p.mean,p.sd,d.variance,d.hz,d.duration_ms,d.count FROM profiles p LEFT JOIN calibration_details d ON d.key=p.key ORDER BY p.utc DESC LIMIT 100";
    if(type=="history") q="SELECT e.utc,t.id,t.mode,t.origin,e.state,e.score,"
        "CASE WHEN e.duration_ms IS NULL THEN 'duration N/A' WHEN e.ended_utc IS NULL THEN printf('observed >= %.3f s',e.duration_ms/1000.0) "
        "ELSE printf('duration %.3f s',e.duration_ms/1000.0) END,e.ended_utc FROM events e JOIN sessions t ON t.id=e.session ORDER BY e.rowid DESC LIMIT 100";
    if(type=="sessions") q="SELECT id,utc,mode,origin,(SELECT count(*) FROM samples WHERE session=id) FROM sessions ORDER BY id DESC LIMIT 100";
    string result;
    for(auto& row:sql(q)){
        for(auto& v:row) result+=v+"  ";
        result+="\n";
    }
    return result.empty()?"No records\n":result;
}
}
