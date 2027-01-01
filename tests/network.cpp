#include "network.hpp"
#include <unistd.h>
using namespace cm;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(){
    char tmp[]="/tmp/cmst-net-XXXXXX";
    CHECK(mkdtemp(tmp));
    setenv("CMST_HOME",tmp,1);
    Store db;
    CHECK(db.sql("PRAGMA user_version")[0][0]=="2");
    Observation o;
    o.sample.device="en0";o.link.power="On";o.link.gateway="Configured";
    o.link.gatewayIP="192.0.2.1";o.link.path="Available";
    o.sample.origin="simulation";
    CHECK(!o.routed());
    o.sample.origin="live";
    CHECK(o.routed());
    o.link.path="Unknown";
    CHECK(!o.routed());
    Accounting a;
    auto time=Clock::now();
    CHECK(!a.push("en0",Counters{1,5,10,time}).valid);
    auto p=a.push("en0",Counters{1,15,30,time+2s});
    CHECK(p.valid&&p.rate.downBps==40&&p.rate.upBps==80&&p.sent==20);
    CHECK(!a.push("en0",{}).valid);
    CHECK(!a.push("en0",Counters{1,200,200,time+4s}).valid);
    CHECK(!a.push("en1",Counters{1,250,250,time+5s}).valid);
    CHECK(!a.push("en1",Counters{1,0,0,time+6s}).valid);
    CHECK(a.push("en1",Counters{1,5,5,time+7s}).received==15);
    db.sql("INSERT INTO traffic_samples VALUES('run',?,1,1,80,40,10,5)",{now()});
    CHECK(trafficHistory(db).at(0).received==10);
    db.sql("INSERT INTO sessions(utc,mode,origin) VALUES(?,'simulation','simulation')",{now()});
    deleteSession(db,"1");
    CHECK(db.sql("SELECT * FROM sessions").empty());
    fs::remove_all(tmp);
}
