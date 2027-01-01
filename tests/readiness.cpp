#include "readiness.hpp"
using namespace cm;
#define CHECK(x) if(!(x)) throw std::runtime_error(#x)
int main(){
    Readiness gate;
    Sample s;
    s.origin="live";s.device="en0";s.channel=36;s.dbm=-54;s.noise=-90;
    Link l;
    Baseline base{-55,1};
    CHECK(!gate.check(s,l,base,3)&&gate.count==0);
    l.power="On";l.path="Available";l.gateway="Configured";
    for(int i=0;i<5;i++) CHECK(!gate.check(s,l,base,3));
    s.dbm=-62;
    CHECK(!gate.check(s,l,base,3)&&gate.count==0);
    s.dbm=-55;
    for(int i=0;i<5;i++) CHECK(!gate.check(s,l,base,3));
    CHECK(gate.check(s,l,base,3));
    s.noise=-66;
    CHECK(!gate.check(s,l,base,3)&&gate.count==0);
    s.noise.reset();s.dbm=-80;
    CHECK(!gate.check(s,l,{-80,1},3)&&gate.count==0);
    s.dbm=-59;
    CHECK(!gate.check(s,l,base,8)&&gate.count==1);
    s.dbm=-51;
    CHECK(!gate.check(s,l,base,8)&&gate.count==0);
    s.dbm.reset();
    CHECK(!gate.check(s,l,base,3)&&gate.count==0);
    s.dbm=-55;l.gateway="Unknown";
    CHECK(!gate.check(s,l,base,3)&&gate.count==0);
}
