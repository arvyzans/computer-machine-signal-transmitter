#import <CoreWLAN/CoreWLAN.h>
#import <Network/Network.h>
#include <sys/sysctl.h>

#include "protection.hpp"
#include "feasibility.hpp"
#include <mutex>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
namespace cm {
string poweredWifiName(Store& db,bool consent){
    protect::require(db,protect::Capability::LocalCounters,consent);
    @autoreleasepool {
        auto iface=CWWiFiClient.sharedWiFiClient.interface;
        if(!iface || !iface.powerOn) return {};
        return iface.interfaceName.UTF8String ?: "";
    }
}
optional<size_t> wifiInterfaceCount(Store& db){
    protect::require(db,protect::Capability::Wifi);
    @autoreleasepool {
        auto interfaces=CWWiFiClient.sharedWiFiClient.interfaces;
        if(!interfaces) return {};
        return interfaces.count;
    }
}
string machine(){
    char model[256]={};
    size_t n=sizeof model;
    return sysctlbyname("hw.model",model,&n,nullptr,0) ? "N/A" : model;
}
// Prefer IPv4, otherwise show the IPv6 address including its interface scope.
static bool chooseAddress(const sockaddr* address,string& result){
    if(!address||(address->sa_family!=AF_INET&&address->sa_family!=AF_INET6))return false;
    char host[NI_MAXHOST]{};
    if(getnameinfo(address,address->sa_len,host,sizeof(host),nullptr,0,NI_NUMERICHOST))return false;
    if(address->sa_family==AF_INET){result=host;return true;}
    if(result=="N/A"||result.starts_with("fe80:"))result=host;
    return false;
}
static string interfaceAddress(const string& device){
    ifaddrs* list=nullptr;
    if(device.empty()||getifaddrs(&list))return "N/A";
    std::unique_ptr<ifaddrs,decltype(&freeifaddrs)> owner(list,freeifaddrs);
    string ip="N/A";
    for(auto p=list;p;p=p->ifa_next){
        if(p->ifa_name&&device==p->ifa_name&&(p->ifa_flags&IFF_UP)&&chooseAddress(p->ifa_addr,ip))break;
    }
    return ip;
}
struct PathState {
    string gatewayIP="N/A";
    std::mutex mutex;
    string path="Unknown",gateway="Unknown";
    unsigned interruptions=0;
    bool constrained=false;
};
struct Radio::Impl {
    nw_path_monitor_t monitor=nw_path_monitor_create_with_type(nw_interface_type_wifi);
    std::shared_ptr<PathState> state=std::make_shared<PathState>();
    string lastDevice,lastIP;
    Clock::time_point nextAddressCheck{};
    Impl(){
        if(!monitor) throw PublicError("Wi-Fi path monitor unavailable");
        auto shared=state;
        auto ready=dispatch_semaphore_create(0);
        nw_path_monitor_set_queue(monitor,dispatch_queue_create("cmst.path",nullptr));
        nw_path_monitor_set_update_handler(monitor,^(nw_path_t path){
            bool up=nw_path_get_status(path)==nw_path_status_satisfied;
            __block bool gateway=false;
            __block string gatewayIP="N/A";
            nw_path_enumerate_gateways(path,^bool(nw_endpoint_t endpoint){
                gateway=true;
                return !chooseAddress(nw_endpoint_get_address(endpoint),gatewayIP);
            });
            std::lock_guard guard(shared->mutex);
            if(!up&&shared->path=="Available") ++shared->interruptions;
            shared->path=up?"Available":"Unavailable";
            shared->gatewayIP=up?gatewayIP:"N/A";
            shared->gateway=gateway?"Configured":"None reported";
            shared->constrained=nw_path_is_constrained(path);
            dispatch_semaphore_signal(ready);
        });
        nw_path_monitor_start(monitor);
        dispatch_semaphore_wait(ready,dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC));
    }
    ~Impl(){nw_path_monitor_cancel(monitor);}
};
Radio::Radio(Store& db):store(db){
    protect::require(store,protect::Capability::Wifi);
    impl=std::make_unique<Impl>();
}
Radio::~Radio()=default;
Sample Radio::read(Link& link){
    protect::require(store,protect::Capability::Wifi);
    Link observed;
    auto sample=acquire(observed);
    protect::require(store,protect::Capability::Wifi);
    protect::validateNative(sample,observed);
    sample.utc=now();
    link=std::move(observed);
    return sample;
}
Sample Radio::acquire(Link& link){
    @autoreleasepool {
        link=Link{};
        {
            auto& state=*impl->state;
            std::lock_guard guard(state.mutex);
            link.path=state.path;link.gateway=state.gateway;link.gatewayIP=state.gatewayIP;
            link.constrained=state.constrained;link.interruptions=state.interruptions;
        }
        CWInterface *i=CWWiFiClient.sharedWiFiClient.interface;
        Sample s;
        s.origin="live";
        if(!i) return s;
        s.device=i.interfaceName.UTF8String ?: "";
        link.power=i.powerOn?"On":"Off";
        if(link.power=="Off") return s;
        if(impl->lastDevice!=s.device||Clock::now()>=impl->nextAddressCheck){
            impl->lastIP=interfaceAddress(s.device);
            impl->lastDevice=s.device;
            impl->nextAddressCheck=Clock::now()+1s;
        }
        link.localIP=impl->lastIP;
        auto c=i.wlanChannel;
        s.channel=(int)c.channelNumber;
        switch(c.channelBand){
            case kCWChannelBand2GHz:s.band="2.4 GHz";break;
            case kCWChannelBand5GHz:s.band="5 GHz";break;
            case kCWChannelBand6GHz:s.band="6 GHz";break;
            default:break;
        }
        auto r=i.rssiValue, noise=i.noiseMeasurement;
        if(c && validRSSI(r)) s.dbm=r;
        if(noise<0 && noise>=-127) s.noise=noise;
        if(s.dbm){
            auto rate=i.transmitRate;
            if(rate>0&&std::isfinite(rate)) link.rate=rate;
            switch(c.channelWidth){
                case kCWChannelWidth20MHz:link.width="20 MHz";break;
                case kCWChannelWidth40MHz:link.width="40 MHz";break;
                case kCWChannelWidth80MHz:link.width="80 MHz";break;
                case kCWChannelWidth160MHz:link.width="160 MHz";break;
                default:break;
            }
            const char* modes[]={"N/A","802.11a","802.11b","802.11g","802.11n","802.11ac","802.11ax","802.11be"};
            auto phy=static_cast<unsigned>(i.activePHYMode);
            if(phy<std::size(modes)) link.phy=modes[phy];

        }
        return s;
    }
}
static NSString* str(const string& s){return [NSString stringWithUTF8String:s.c_str()];}
string jsonEncode(const vector<Sample>& rows){
    @autoreleasepool {
        NSMutableArray *a=[NSMutableArray array];
        for(auto& s:rows){
            id value=s.dbm ? (id)@(*s.dbm) : NSNull.null;
            [a addObject:@{@"timestamp_utc":str(s.utc),@"elapsed_ms":@(s.ms),@"rssi_dbm":value,
                @"valid":@(bool(s.dbm)),@"interface":str(s.device),@"channel":@(s.channel),@"band":str(s.band)}];
        }
        NSDictionary *root=@{@"application":@"CMST",@"schema_version":@1,@"measurement_source":@"RSSI",
            @"measurement_unit":@"dBm",@"data_origin":str(rows.front().origin),@"csi_supported":NSNull.null,@"samples":a};
        NSData *data=[NSJSONSerialization dataWithJSONObject:root options:NSJSONWritingPrettyPrinted error:nil];
        if(!data) throw PublicError("JSON serialization failed");
        return string((const char*)data.bytes,data.length);
    }
}
vector<Sample> jsonDecode(string bytes){
    @autoreleasepool {
        auto fail=[](){throw PublicError("Invalid CMST JSON v1");};
        auto number=[](id x){return [x isKindOfClass:NSNumber.class] && CFGetTypeID((__bridge CFTypeRef)x)!=CFBooleanGetTypeID();};
        auto field=[&](id x)->string{
            if(![x isKindOfClass:NSString.class] || [(NSString*)x length]>64 || ![x UTF8String]) fail();
            return string([x UTF8String],[x lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);
        };
        if(bytes.size()>8*1024*1024) fail();
        NSDictionary *r=[NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:bytes.data() length:bytes.size()] options:0 error:nil];
        if(![r isKindOfClass:NSDictionary.class] || !number(r[@"schema_version"]) || ![r[@"schema_version"] isEqual:@1] ||
            field(r[@"measurement_source"])!="RSSI" || field(r[@"measurement_unit"])!="dBm" ||
            ![r[@"samples"] isKindOfClass:NSArray.class]) fail();
        if([(NSArray*)r[@"samples"] count]>500000) throw PublicError("JSON row limit exceeded");
        NSSet *header=[NSSet setWithArray:@[@"application",@"schema_version",@"measurement_source",@"measurement_unit",@"data_origin",@"csi_supported",@"samples"]];
        NSSet *fields=[NSSet setWithArray:@[@"timestamp_utc",@"elapsed_ms",@"valid",@"rssi_dbm",@"channel",@"interface",@"band"]];
        for(id key in r) if(![header containsObject:key]) fail();
        if((r[@"application"]&&field(r[@"application"])!="CMST")||
           (r[@"csi_supported"]&&r[@"csi_supported"]!=NSNull.null)) fail();
        auto origin=field(r[@"data_origin"]);
        if(origin!="live"&&origin!="simulation"&&origin!="unknown") fail();
        vector<Sample> rows;
        for(NSDictionary *d in r[@"samples"]){
            if(![d isKindOfClass:NSDictionary.class]) fail();
            Sample s;
            for(id key in d) if(![fields containsObject:key]) fail();
            s.origin=origin;
            s.utc=field(d[@"timestamp_utc"]);
            NSNumber *ms=d[@"elapsed_ms"], *valid=d[@"valid"], *v=d[@"rssi_dbm"], *ch=d[@"channel"] ?: @0;
            if(!number(ms)||ms.doubleValue!=ms.longLongValue||!number(ch)||ch.doubleValue!=ch.intValue||
                !valid||CFGetTypeID((__bridge CFTypeRef)valid)!=CFBooleanGetTypeID()) fail();
            s.ms=ms.longLongValue;
            s.channel=ch.intValue;
            s.device=field(d[@"interface"] ?: @"");
            s.band=field(d[@"band"] ?: @"");
            if(valid.boolValue){ if(!number(v)) fail(); s.dbm=v.doubleValue; }
            else if((id)v!=NSNull.null) fail();
            rows.push_back(s);
        }
        return rows;
    }
}
}
