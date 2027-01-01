#include "protection.hpp"
#include <arpa/inet.h>
#include <unistd.h>

namespace cm::protect {
void require(Store& db,Capability cap,bool consent){
    if(cap!=Capability::Wifi && !(cap==Capability::LocalCounters && consent))
        throw PublicError("Capability unavailable or access denied");
    if(geteuid()==0||geteuid()!=getuid()||getegid()!=getgid())
        throw PublicError("Monitoring requires an unprivileged user");
    if(!db.allowed()) throw PublicError("FAIL Wi-Fi authorization missing or revoked");
}
bool usableAddress(const string& address,const string& device){
    if(address.empty()||address.size()>64||address.find('\0')!=string::npos) return false;
    in_addr v4{};
    if(inet_pton(AF_INET,address.c_str(),&v4)==1){
        auto first=ntohl(v4.s_addr)>>24;
        return first && first!=127 && first<224;
    }
    auto zone=address.find('%');
    in6_addr v6{};
    if(inet_pton(AF_INET6,address.substr(0,zone).c_str(),&v6)!=1) return false;
    if(zone!=string::npos && (!IN6_IS_ADDR_LINKLOCAL(&v6)||device.empty()||address.substr(zone+1)!=device))
        return false;
    return !IN6_IS_ADDR_UNSPECIFIED(&v6)&&!IN6_IS_ADDR_LOOPBACK(&v6)&&
           !IN6_IS_ADDR_MULTICAST(&v6)&&!IN6_IS_ADDR_V4MAPPED(&v6);
}
void validateNative(Sample& s,Link& link){
    if(s.origin!="live") throw PublicError("Unexpected radio source");
    if(!usableAddress(link.localIP,s.device)) link.localIP="N/A";
    if(!usableAddress(link.gatewayIP,s.device)) link.gatewayIP="N/A";
    if(link.rate&&(!std::isfinite(*link.rate)||*link.rate<=0)) link.rate.reset();
    if(s.noise&&!validRSSI(*s.noise)) s.noise.reset();
    if(link.power!="On"||s.device.empty()||s.channel<1||s.channel>255||
       !s.dbm||!validRSSI(*s.dbm)) s.dbm.reset();
}
bool validBaseline(Baseline b){
    return validRSSI(b.mean)&&std::isfinite(b.sd)&&b.sd>=0&&b.sd<=3;
}
void transaction(Store& db,const std::function<void()>& work){
    db.sql("BEGIN IMMEDIATE");
    try{
        work();
        db.sql("COMMIT");
    }catch(...){
        db.sql("ROLLBACK");
        throw;
    }
}
}
