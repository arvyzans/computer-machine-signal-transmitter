#include "network.hpp"
#include <unistd.h>
using namespace cm;
using namespace cm::protect;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
template<class F> void denied(F action){
    try{ action(); }catch(const PublicError&){return;}
    throw std::runtime_error("Unexpected success");
}
int main(){
    char path[]="/tmp/cmst-protect-XXXXXX";
    CHECK(mkdtemp(path));
    setenv("CMST_HOME",path,1);
    Store db;
    denied([&]{require(db,Capability::Wifi);});
    denied([&]{Radio radio(db);});
    denied([&]{wifiInterfaceCount(db);});
    denied([&]{interfaceCounters(db,true,"en0");});
    db.authorize(true);
    denied([&]{poweredWifiName(db,false);});
    for(auto c:{Capability::Router,Capability::CSI,Capability::Communication,Capability::NetworkWrite})
        denied([&]{require(db,c,true);});
    denied([&]{require(db,Capability::LocalCounters);});
    db.sql("CREATE TRIGGER fail_log BEFORE INSERT ON logs BEGIN SELECT RAISE(ABORT,'test'); END");
    denied([&]{db.authorize(false);});
    CHECK(!db.allowed());
    denied([&]{db.authorize(true);});
    CHECK(!db.allowed());
    db.sql("DROP TRIGGER fail_log");
    db.sql("INSERT INTO profiles VALUES('test',?,-55,1)",{now()});
    CHECK(!db.profile("test"));
    db.sql("INSERT INTO calibration_details VALUES('test',1,1,19000,20)");
    CHECK(db.profile("test"));
    db.sql("UPDATE calibration_details SET variance=9");
    CHECK(!db.profile("test"));
    denied([&]{transaction(db,[&]{
        db.sql("UPDATE prefs SET value='yes' WHERE key='authorized'");
        db.sql("INSERT INTO missing_table VALUES(1)");
    });});
    CHECK(!db.allowed());
    db.log("Recovered");
    CHECK(db.sql("SELECT 1 FROM logs WHERE rowid=last_insert_rowid()").size()==1);
    denied([&]{db.sql("SELECT zeroblob(1048577)");});
    for(auto address:{"::","127.0.0.1","224.0.0.1","fe80::1%en1","::ffff:127.0.0.1","malformed"})
        CHECK(!usableAddress(address,"en0"));
    CHECK(usableAddress("fe80::1%en0","en0"));
    db.sql("INSERT INTO traffic_samples VALUES('one',?,2,1,'bad',2,1,1)",{now()});
    denied([&]{trafficHistory(db);});
    Sample s;
    s.utc=now();s.device="en0";s.channel=36;s.origin="live";s.dbm=-60;
    Link link;
    validateNative(s,link);
    CHECK(!s.dbm);
    link.power="On";s.dbm=-55;
    validateNative(s,link);
    CHECK(s.dbm);
    s.origin="simulation";
    Filter filter;
    for(double bad:{0.,-128.,double(NAN),double(INFINITY)}){
        s.dbm=bad;
        CHECK(!filter.push(s,Baseline{-55,1},3).score);
    }
    s.dbm=-55;
    CHECK(!filter.push(s,Baseline{-60,4},3).score);
    CHECK(!filter.push(s,Baseline{-60,1},3).sample.dbm);
    s.ms=1;
    CHECK(!filter.push(s,Baseline{-60,1},NAN).score);
    s.ms=40000;
    CHECK(filter.push(s,{},3).windowSize==1);
    s.ms=0;
    std::atomic_bool stop=false;
    Run replay;replay.mode="replay";replay.replay={s};
    bool seen=false;
    run(replay,stop,[](string){},[&](Frame f){seen=f.replay&&!f.score;});
    CHECK(seen);
    auto file=home()/"data.csv";
    std::ofstream(file)<<string(513,'a');
    denied([&]{readFile(file);});
    fs::create_symlink(file,home()/"alias.csv");
    denied([&]{readFile(home()/"alias.csv");});
    auto start=Clock::now();
    Filter stress;
    for(int i=0;i<100000;i++){
        s.ms=i*100;s.dbm=-55+i%3;
        auto f=stress.push(s,Baseline{-54,1},3);
        CHECK(f.windowSize<=20&&!f.newEvent&&f.score);
    }
    std::cout<<"100000 synthetic frames, seconds "<<std::chrono::duration<double>(Clock::now()-start).count()<<'\n';
    fs::remove_all(path);
}
