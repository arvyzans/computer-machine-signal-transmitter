#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include "protection.hpp"
#include <charconv>
#include <regex>
#include <sys/stat.h>
namespace cm {
using namespace std;
fs::path home(){
    const auto custom=getenv("CMST_HOME");
    const auto user=getenv("HOME");
    if(!custom&&(!user||!*user)) throw PublicError("Home directory unavailable");
    auto p=custom?fs::path(custom):fs::path(user)/"Library/Application Support/CMST";
    if(p.empty()) throw PublicError("Missing data directory");
    fs::create_directories(p);
    struct stat st{};
    if(lstat(p.c_str(),&st)||!S_ISDIR(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0077))
        throw PublicError("Use a private, owner-only CMST directory (0700)");
    return p;
}
string now(){
    using namespace chrono;
    auto t=floor<milliseconds>(system_clock::now());
    auto seconds=floor<chrono::seconds>(t);
    auto u=system_clock::to_time_t(seconds);
    tm utc{};
    gmtime_r(&u,&utc);
    char buf[32];
    strftime(buf,sizeof buf,"%FT%T",&utc);
    return format("{}.{:03}Z",buf,(t-seconds).count());
}
template<class T> static T parse(const string& s){
    T n{};
    auto [p,e]=from_chars(s.data(),s.data()+s.size(),n);
    if(e!=errc()||p!=s.data()+s.size()||!isfinite(double(n))) throw PublicError("Invalid number");
    return n;
}
string Config::dump() const{
    return format("[monitoring]\ninterval_ms = {}\nthreshold = {}\nwindow_seconds = {}\nrecord_samples = {}\nretention_days = {}\ndistance_mm = {}\n",
        interval_ms,threshold,window_seconds,record,retention_days,distance_mm);
}
static void setOption(Config& c,string k,string v){
    if(k=="interval_ms") c.interval_ms=parse<int>(v);
    else if(k=="distance_mm") c.distance_mm=parse<int>(v);
    else if(k=="threshold") c.threshold=parse<double>(v);
    else if(k=="window_seconds") c.window_seconds=parse<int>(v);
    else if(k=="retention_days") c.retention_days=parse<int>(v);
    else if(k=="record_samples"&&(v=="true"||v=="false")) c.record=v=="true";
    else throw PublicError("Unsupported setting or value");
    if(c.distance_mm<0||c.interval_ms<100||c.interval_ms>10000||c.threshold<1||c.threshold>100||
       c.window_seconds<1||c.window_seconds>3600||c.retention_days<1||c.retention_days>3650)
        throw PublicError("Setting outside documented range");
}
Config config(){
    Config c;
    auto path=home()/"config.toml";
    if(fs::is_symlink(path)) throw PublicError("Unsafe configuration path");
    if(!fs::exists(path)) return c;
    if(!fs::is_regular_file(path)||fs::file_size(path)>65536) throw PublicError("Invalid configuration file");
    ifstream f(path);
    if(!f) throw PublicError("Cannot read config.toml");
    string line;
    static const regex option(R"(^\s*([a-z_]+)\s*=\s*(\S+)\s*$)");
    while(getline(f,line)){
        line=line.substr(0,line.find('#'));
        auto first=line.find_first_not_of(" \t\r");
        if(first==string::npos) continue;
        line=line.substr(first,line.find_last_not_of(" \t\r")-first+1);
        if(line=="[monitoring]") continue;
        smatch m;
        if(!regex_match(line,m,option)) throw PublicError("Invalid config.toml entry");
        setOption(c,m[1],m[2]);
    }
    return c;
}
void configure(string k,string v){
    // Lock a stable inode across the entire read-modify-rename sequence.
    struct ConfigLock {
        int fd=open((home()/"config.lock").c_str(),O_RDWR|O_CREAT|O_NOFOLLOW|O_EXLOCK,0600);
        ~ConfigLock(){if(fd>=0) close(fd);}
    } lock;
    if(lock.fd<0) throw PublicError("Cannot lock configuration");
    auto c=config();
    setOption(c,k,v);
    auto temp=home()/("config."+to_string(getpid())+".tmp");
    auto data=c.dump();
    FILE* f=fopen(temp.c_str(),"wx");
    if(!f) throw PublicError("Cannot create configuration");
    auto written=fwrite(data.data(),1,data.size(),f);
    if(fclose(f)||written!=data.size()){
        unlink(temp.c_str());
        throw PublicError("Configuration write failed");
    }
    fs::rename(temp,home()/"config.toml");
}
static const string header="timestamp_utc,elapsed_ms,source,rssi_dbm,valid";
struct Validation {
    size_t count=0;
    long long prev=-1;
    string origin,previousUTC;
    void check(const Sample& s){
        if(++count>500000) throw PublicError("Sample limit exceeded");
        if(count==1)origin=s.origin;
        static const regex stamp(R"(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}Z)");
        static const regex name("[A-Za-z0-9_.-]{0,40}");
        tm date{};
        if(!regex_match(s.utc,stamp)||!strptime(s.utc.c_str(),"%FT%T",&date)) throw PublicError("Invalid UTC timestamp");
        timegm(&date);
        char buf[32];
        strftime(buf,sizeof buf,"%FT%T",&date);
        if(s.utc.substr(0,19)!=buf||s.ms<=prev||s.ms>31536000000LL||
           (s.dbm&&!validRSSI(*s.dbm))||
           s.origin!=origin||(s.origin!="simulation"&&s.origin!="live"&&s.origin!="unknown")||
           !regex_match(s.device,name)||s.channel<0||s.channel>255||
           (!s.band.empty()&&s.band!="2.4 GHz"&&s.band!="5 GHz"&&s.band!="6 GHz"))
            throw PublicError("Invalid measurement at "+s.utc);
        if(s.utc<previousUTC) throw PublicError("UTC timestamps move backward at row "+to_string(count));
        previousUTC=s.utc;
        prev=s.ms;
    }
    void finish()const{if(!count) throw PublicError("Expected 1–500000 samples");}
};
void validate(const vector<Sample>& a){
    Validation state;
    for(auto& s:a)state.check(s);
    state.finish();
}
void visitFile(fs::path p,const SampleVisitor& visitor){
    Validation state;
    const bool json=p.extension()==".json";
    int fd=open(p.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0) throw PublicError("Cannot open input");
    unique_ptr<FILE,decltype(&fclose)> f(fdopen(fd,"r"),fclose);
    if(!f){close(fd);throw PublicError("Cannot read input");}
    struct stat info{};
    if(fstat(fd,&info)||!S_ISREG(info.st_mode)||info.st_size<0||
       info.st_size>(json?8:64)*1024*1024) throw PublicError("Expected regular CSV ≤64 MiB or JSON ≤8 MiB");
    if(json){
        string bytes(size_t(info.st_size),'\0');
        if(fread(bytes.data(),1,bytes.size(),f.get())!=bytes.size()||fgetc(f.get())!=EOF||ferror(f.get()))
            throw PublicError("Input changed or read failed");
        auto rows=jsonDecode(std::move(bytes));
        for(auto& s:rows){
            state.check(s);
            if(!visitor(s))return;
        }
    }else if(p.extension()==".csv"){
        string line;
        off_t consumed=0;
        auto next=[&]{
            line.clear();
            for(;;){
                int c=fgetc(f.get());
                if(c==EOF){
                    if(ferror(f.get())||consumed!=info.st_size) throw PublicError("Input changed or read failed");
                    if(line.empty()) return false;
                    break;
                }
                if(++consumed>info.st_size||!c) throw PublicError("Invalid CSV input");
                if(c=='\n') break;
                if(line.size()>=512) throw PublicError("CSV row too long");
                line+=char(c);
            }
            if(line.ends_with('\r')) line.pop_back();
            return true;
        };
        if(!next()) throw PublicError("Empty CSV");
        bool full=line==header+",data_origin,interface,channel,band";
        if(!full&&line!=header) throw PublicError("Unknown CSV header");
        while(next()){
            vector<string> v;
            istringstream input(line+",");
            string field;
            while(getline(input,field,',')) v.push_back(field);
            if(v.size()!=(full?9:5)||v[2]!="RSSI"||(v[4]!="false"&&v[4]!="true")||
                (v[4]=="false")!=v[3].empty()) throw PublicError("Invalid CSV row "+to_string(state.count+2));
            Sample s;
            s.utc=v[0];s.ms=parse<long long>(v[1]);s.origin=full?v[5]:"unknown";
            if(v[4]=="true") s.dbm=parse<double>(v[3]);
            if(full){s.device=v[6];s.channel=parse<int>(v[7]);s.band=v[8];}
            state.check(s);
            if(!visitor(s))return;
        }
    }else throw PublicError("Expected .csv or .json");

    state.finish();
}
vector<Sample> readFile(fs::path p){
    vector<Sample> a;
    visitFile(p,[&](const Sample& s){a.push_back(s);return true;});
    return a;
}
void atomicExport(const fs::path& destination,const function<void(FILE*)>& produce){
    // Stage alongside the destination so the exclusive rename stays on one volume.
    string temp=(destination.parent_path()/".cmst-export.XXXXXX").string();
    int fd=mkstemp(temp.data());
    if(fd<0) throw PublicError("Cannot stage export");
    struct Cleanup {
        const string& path;
        bool active=true;
        ~Cleanup(){if(active)unlink(path.c_str());}
    } cleanup{temp};
    unique_ptr<FILE,decltype(&fclose)> file(fdopen(fd,"wb"),fclose);
    if(!file){close(fd);throw PublicError("Cannot open export stream");}
    produce(file.get());
    if(ferror(file.get())||fflush(file.get())||fsync(fd)||fclose(file.release()))
        throw PublicError("Export failed");
    if(renamex_np(temp.c_str(),destination.c_str(),RENAME_EXCL))
        throw PublicError(errno==EEXIST?"Choose a new filename":"Cannot publish export");
    cleanup.active=false;
}
static void writeChunk(FILE* file,string_view text){
    if(fwrite(text.data(),1,text.size(),file)!=text.size())throw PublicError("Export failed");
}
void exportBytesToFile(const fs::path& path,string_view bytes){
    if(bytes.empty()) throw PublicError("No export data");
    atomicExport(path,[&](FILE* f){writeChunk(f,bytes);});
}
void writeFile(fs::path p,const vector<Sample>& a){
    validate(a);
    if(p.extension()==".json"){
        if(a.size()>50000) throw PublicError("Large datasets require CSV");
        auto json=jsonEncode(a);
        if(json.size()>8*1024*1024) throw PublicError("Large datasets require CSV");
        exportBytesToFile(p,json);
        return;
    }
    if(p.extension()!=".csv") throw PublicError("Choose .csv or .json");
    atomicExport(p,[&](FILE* f){
        writeChunk(f,header+",data_origin,interface,channel,band\n");
        for(auto& s:a) writeChunk(f,format("{},{},RSSI,{},{},{},{},{},{}\n",s.utc,s.ms,s.dbm?format("{}",*s.dbm):"",
            bool(s.dbm),s.origin,s.device,s.channel,s.band));
    });
}
}
