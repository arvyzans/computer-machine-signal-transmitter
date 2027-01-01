#include "radio.hpp"
#include <unistd.h>
using namespace cm;
#define CHECK(x) if(!(x)) throw std::runtime_error(#x)
template<class F> void rejects(F f){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error("Expected rejection");
}
int main(){
    char temp[]="/tmp/cmst-XXXXXX";
    if(!mkdtemp(temp)) return 2;
    setenv("CMST_HOME",temp,1);
    Continuity connection;
    Link l;
    Sample reading;
    reading.origin="live";reading.device="en0";reading.channel=36;reading.dbm=-52;
    CHECK(connection.update(reading,l)==Continuity::restored);
    CHECK(connection.update(reading,l)==Continuity::same);
    l.interruptions++;
    CHECK(connection.update(reading,l)==Continuity::switched);
    reading.channel=44;
    CHECK(connection.update(reading,l)==Continuity::switched);
    reading.dbm.reset();
    CHECK(connection.update(reading,l)==Continuity::lost);
    CHECK(connection.update(reading,l)==Continuity::same);
    reading.dbm=-55;
    CHECK(connection.update(reading,l)==Continuity::restored);
    Store db;
    CHECK(!db.allowed());
    std::atomic_bool stop=false;
    auto quiet=[](string){};
    auto skip=[](Frame){};
    rejects([&]{run({},stop,quiet,skip);});
    configure("interval_ms","100");
    configure("record_samples","true");
    rejects([]{configure("threshold","nan");});
    run({"simulation",0,true},stop,quiet,skip);
    CHECK(db.profile("simulation:synthetic:0:").has_value());
    CHECK(!db.profile("live:synthetic:0:").has_value());
    auto detail=db.sql("SELECT count,hz,duration_ms FROM calibration_details");
    CHECK(detail.size()==1 && detail[0][0]=="20" && std::stod(detail[0][1])>0 && std::stoi(detail[0][2])>0);
    run({"simulation",3},stop,quiet,skip);
    auto a=db.load("1");
    CHECK(a.size()==3&&a[0].origin=="simulation");
    a[1].dbm.reset();
    for(auto ext:{"a.csv","a.json"}){
        writeFile(home()/ext,a);
        rejects([&]{writeFile(home()/ext,a);});
        auto b=readFile(home()/ext);
        CHECK(b[0].dbm==a[0].dbm&&!b[1].dbm&&b[2].utc==a[2].utc);
        CHECK(!db.load(db.save(b))[1].dbm);
        run({"replay",0,false,false,b},stop,quiet,[](Frame f){CHECK(!f.score);});
    }
    auto dest=home()/"atomic.csv";
    rejects([&]{atomicExport(dest,[&](FILE* f){
        fputs("partial",f);
        CHECK(!fs::exists(dest));
        throw PublicError("Simulated interruption");
    });});
    CHECK(!fs::exists(dest));
    rejects([&]{atomicExport(dest,[&](FILE* f){
        fputs("unpublished",f);
        std::ofstream(dest)<<"existing";
    });});
    string retained;
    std::ifstream(dest)>>retained;
    CHECK(retained=="existing");
    for(auto& item:fs::directory_iterator(home()))
        CHECK(!item.path().filename().string().starts_with(".cmst-export."));
    vector<Sample> large(1100,a[0]);
    for(size_t i=0;i<large.size();++i)large[i].ms=i;
    auto saved=db.save(large);
    auto backwards=a;
    backwards[1].utc="2000-01-01T00:00:00.000Z";
    rejects([&]{db.save(backwards);});
    std::ofstream(home()/"backwards.json")<<jsonEncode(backwards);
    rejects([&]{readFile(home()/"backwards.json");});
    std::ofstream(home()/"backwards.csv")<<"timestamp_utc,elapsed_ms,source,rssi_dbm,valid\n"
        <<"2026-01-01T00:00:01.000Z,0,RSSI,-50,true\n2026-01-01T00:00:00.000Z,1000,RSSI,-51,true\n";
    rejects([&]{readFile(home()/"backwards.csv");});
    CHECK(db.load(saved).back().ms==1099);
    int visits=0;
    db.visitSession(saved,[&](const Sample&){return ++visits<513;});
    CHECK(visits==513);
    rejects([]{jsonDecode("{}");});
    auto bad=a;bad[1].ms=0;rejects([&]{validate(bad);});
    bad=a;bad[0].utc="2026-02-30T12:00:00.000Z";rejects([&]{validate(bad);});
    Filter filter;
    auto s=a[0];s.dbm=-60;
    auto f=filter.push(s,Baseline{-50,1},3);
    CHECK(f.newEvent&&f.events==1&&f.score==10);
    s.dbm=-58;s.ms+=1000;
    f=filter.push(s,Baseline{-50,1},3);
    CHECK(!f.newEvent&&f.mean==-59&&f.sd==1&&f.median==-59&&f.hz==1);
    s.dbm=-50;
    for(int i=0;i<12;i++){s.ms+=1000;CHECK(!filter.push(s,Baseline{-50,1},3).newEvent);}
    s.ms+=1000;s.dbm=-80;
    auto next=filter.push(s,Baseline{-50,1},3);
    CHECK(next.newEvent&&next.events==2);
    CHECK(!filter.push(a[1],{},3).score);
    CHECK(!filter.push(s,{},3).newEvent);
    Filter timing;
    s.ms=1000;s.dbm=-60;
    auto first=timing.push(s,Baseline{-55,1},4);
    CHECK(first.activeEvent&&first.duration==0);
    s.ms=1375;
    CHECK(timing.push(s,Baseline{-55,1},4).duration==375);
    s.ms=1650;s.dbm=-50;
    auto end=timing.push(s,Baseline{-55,1},4);
    CHECK(end.endedEvent&&!end.activeEvent&&end.duration==650);
    s.ms=1800;
    auto after=timing.push(s,Baseline{-55,1},4);
    CHECK(!after.endedEvent&&after.duration==650);
    int seen=0;
    string active;
    run({"simulation",3},stop,quiet,[&](Frame frame){
        if(++seen==1){
            CHECK(frame.score);
            active=db.sql("SELECT max(id) FROM sessions")[0][0];
            db.sql("UPDATE sessions SET utc='2000-01-01T00:00:00.000Z' WHERE id=?",{active});
            db.sql("UPDATE profiles SET utc=strftime('%Y-%m-%dT%H:%M:%fZ','now','-25 hours')");
            Store concurrent;
            CHECK(concurrent.load(active).size()==1);
        }else{
            CHECK(!frame.score);
        }
    });
    CHECK(db.load(active).size()==3);
    Store cleanup;
    CHECK(db.sql("SELECT id FROM sessions WHERE id=?",{active}).empty());
    string huge=R"({"schema_version":1,"measurement_source":"RSSI","measurement_unit":"dBm","samples":[0)";
    for(int i=0;i<500000;i++) huge+=",0";
    try{
        jsonDecode(huge+"]}");
        CHECK(false);
    }catch(const std::runtime_error& e){
        CHECK(string(e.what())=="JSON row limit exceeded");
    }
    db.sql("ALTER TABLE events DROP COLUMN duration_ms");
    db.sql("ALTER TABLE events DROP COLUMN ended_utc");
    db.sql("INSERT INTO events VALUES(1,?,'Signal anomaly',4)",{now()});
    db.sql("PRAGMA user_version=1");
    Store upgraded;
    CHECK(upgraded.report("history").find("duration N/A")!=string::npos);
    fs::remove_all(temp);
}
