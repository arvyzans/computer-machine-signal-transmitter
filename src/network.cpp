#include "network.hpp"
#include <thread>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>

namespace cm {
using namespace std;
string Observation::describe() const{
    if(sample.origin!="live") return "No live observations";
    string text=sample.utc+" • CoreWLAN / Network.framework\nMac • "+sample.device+
        " • "+link.localIP+" • path "+link.path;
    text+=routed()?"\nMac → Wi-Fi path gateway "+link.gatewayIP+" (logical route)":"\nGateway relationship unknown";
    return text+"\nAccess point identity and client list unavailable";
}
Observation inspectLocal(){
    Store db(Store::Access::ReadOnly);
    Radio radio(db);
    Observation observation;
    observation.sample=radio.read(observation.link);
    if(observation.sample.device.empty()) throw PublicError("No default Wi-Fi interface available");
    return observation;
}
Traffic Accounting::push(string name,optional<Counters> current){
    Traffic point;
    point.utc=now();
    if(current){
        if(!start) start=current->at;
        point.elapsed=chrono::duration<double>(current->at-*start).count();
    }
    if(name==previousName && !name.empty()){
        if(auto interval=difference(last,current)){
            if(current->received-last->received>UINT64_MAX-down||current->sent-last->sent>UINT64_MAX-up)
                throw PublicError("Traffic totals exceeded supported range");
            point.valid=true;
            point.rate=*interval;
            down+=current->received-last->received;
            up+=current->sent-last->sent;
        }
    }
    previousName=std::move(name);
    last=current;
    point.received=down;
    point.sent=up;
    return point;
}
void monitorTraffic(bool consent,bool persist,int count,atomic_bool& stop,function<void(Traffic)> emitPoint){
    if(!consent) throw PublicError("Traffic access denied");
    Store db(persist?Store::Access::Normal:Store::Access::ReadOnly);
    if(count<1||count>86400) throw PublicError("Invalid traffic duration");
    protect::require(db,protect::Capability::LocalCounters,consent);
    Accounting accounting;
    string series=persist?db.sql("SELECT hex(randomblob(16))")[0][0]:"";
    for(int i=0;!stop && i<=count;i++){
        if(i) for(int j=0;j<10 && !stop;j++) this_thread::sleep_for(100ms);
        if(stop) break;
        auto name=poweredWifiName(db,consent);
        if(name.empty()) throw PublicError("No powered default Wi-Fi interface");
        auto snapshot=interfaceCounters(db,consent,name);
        protect::require(db,protect::Capability::LocalCounters,consent);
        if(!snapshot) throw PublicError("Local interface counters unavailable");
        auto point=accounting.push(name,snapshot);
        if(!i) continue;
        if(persist && point.valid){
            db.sql("INSERT INTO traffic_samples VALUES(?,?,?,?,?,?,?,?)",
                   {series,point.utc,to_string(point.elapsed),to_string(point.rate.seconds),
                    to_string(point.rate.downBps),to_string(point.rate.upBps),
                    to_string(point.received),to_string(point.sent)});
        }
        emitPoint(point);
    }
}
vector<Traffic> trafficHistory(Store& db){
    vector<Traffic> points;
    auto rows=db.sql("SELECT utc,elapsed,dt,down,up,received,sent FROM traffic_samples WHERE series="
                     "(SELECT series FROM traffic_samples ORDER BY rowid DESC LIMIT 1) ORDER BY rowid DESC LIMIT 3600");
    for(auto it=rows.rbegin();it!=rows.rend();++it){
        auto& r=*it;
        using protect::numeric;
        Traffic t{r[0],numeric<double>(r[1]),{numeric<double>(r[2]),numeric<double>(r[3]),numeric<double>(r[4])},
                  numeric<uint64_t>(r[5]),numeric<uint64_t>(r[6]),true};
        if(t.rate.seconds<=0||t.rate.seconds>t.elapsed||t.rate.downBps<0||t.rate.upBps<0||
           (!points.empty()&&(t.elapsed<=points.back().elapsed||t.received<points.back().received||t.sent<points.back().sent)))
            throw PublicError("Inconsistent local traffic history");
        points.push_back(t);
    }
    return points;
}
void deleteSession(Store& db,const string& id){
    auto row=db.sql("SELECT id FROM sessions WHERE id=?",{id});
    if(row.empty() || row[0][0]!=id) throw PublicError("Unknown session");
    struct Guard{ int fd; ~Guard(){if(fd>=0)close(fd);} };
    Guard guard{open((home()/("session-"+id+".lock")).c_str(),O_RDWR|O_EXLOCK|O_NOFOLLOW|O_NONBLOCK)};
    if(guard.fd<0 && errno!=ENOENT) throw PublicError("Cannot delete active session");
    db.sql("DELETE FROM sessions WHERE id=?",{id});
}
}
