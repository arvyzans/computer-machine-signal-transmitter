#include "protection.hpp"
#include "feasibility.hpp"
#include "radio.hpp"
#include <sys/sysctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <net/if_mib.h>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#include <thread>
#include <cstring>

namespace cm {
using namespace std;
optional<Counters> interfaceCounters(Store& db,bool consent,const string& name){
    protect::require(db,protect::Capability::LocalCounters,consent);
    if(name.empty()||name!=poweredWifiName(db,consent)) return {};
    unsigned index=if_nametoindex(name.c_str());
    if(!index || index>INT_MAX) return {};
    int mib[]={CTL_NET,PF_LINK,NETLINK_GENERIC,IFMIB_IFDATA,int(index),IFDATA_GENERAL};
    ifmibdata data{};
    size_t len=sizeof(data);
    if(sysctl(mib,6,&data,&len,nullptr,0) || len!=sizeof(data) ||
       strncmp(data.ifmd_name,name.c_str(),IFNAMSIZ) || !(data.ifmd_flags&IFF_UP))
        return {};
    return Counters{index,data.ifmd_data.ifi_ibytes,data.ifmd_data.ifi_obytes,Clock::now()};
}

// The probe never grants access, opens a session, logs identifiers or stores samples.
void feasibility(Notify report,const atomic_bool* stop){
    report("Live diagnostic • no recording");
    report("PASS macOS binary started • native model "+machine());
    report("UNKNOWN OS compatibility beyond the executing system");
    report("UNSUPPORTED CSI • no verified CMST provider");
    report("UNKNOWN Router compatibility • no router interface configured");
    report("UNSUPPORTED Router clients, WAN and per-device counters • no provider");
    report("UNKNOWN License compliance and application file authenticity • manual review required");
    report("UNKNOWN Hardware RSSI refresh frequency • no source timestamp");
    report("UNKNOWN Local Wi-Fi byte counters • separate traffic consent required");
    Store db(Store::Access::ReadOnly);
    if(db.sql("PRAGMA quick_check")!=Rows{{"ok"}}) throw PublicError("FAIL Database integrity");
    report(format("PASS SQLite {} read-only access and quick_check",sqlite3_libversion()));
    report("PASS Private database mode and owner • read-only connection");
    auto check=[&]{
        if(stop&&*stop)throw PublicError("Diagnostics stopped");
        protect::require(db,protect::Capability::Wifi);
    };
    check();
    report("PASS Wi-Fi authorization • existing local grant");
    struct Lock {
        int fd=open((home()/"radio.lock").c_str(),O_RDONLY|O_NOFOLLOW|O_CREAT,0600);
        ~Lock(){if(fd>=0) close(fd);}
    } lock;
    if(lock.fd<0 || flock(lock.fd,LOCK_EX|LOCK_NB)) throw PublicError("FAIL Radio busy or lock unavailable");
    check();
    auto count=wifiInterfaceCount(db);
    report(count?format("{} CoreWLAN interfaces reported: {}",*count?"PASS":"WARNING",*count):
                 "UNKNOWN CoreWLAN interface list unavailable");
    check();
    Radio radio(db);
    Link link;
    Continuity continuity;
    PollStats polls;
    constexpr int n=21;
    for(int i=0;i<n;i++){
        if(i) this_thread::sleep_for(250ms);
        check();
        auto sample=radio.read(link);
        auto at=Clock::now();
        check();
        if(!i){
            if(sample.device.empty()) throw PublicError("FAIL No default Wi-Fi interface reported");
            report("PASS Default Wi-Fi interface "+sample.device+" • power "+link.power);
            report(string(link.path=="Available"?"PASS ":"WARNING ")+"Wi-Fi path "+link.path+
                   " • gateway "+link.gateway+" • internet reachability unknown");
        }
        if(link.power!="On") throw PublicError("FAIL Wi-Fi not powered on");
        if(!sample.dbm || !polls.add(*sample.dbm,at))
            throw PublicError("FAIL RSSI unavailable or invalid • check association and OS access");
        auto change=continuity.update(sample,link);
        if(i && change!=Continuity::same) throw PublicError("FAIL Link discontinuity • sample discarded");
    }
    check();
    report(format("PASS Native RSSI • {} valid polls in {:.3f} s • {:.2f} polls/s • {} value transitions",
                      polls.count,chrono::duration<double>(polls.end-polls.start).count(),polls.hz(),polls.changes));
    report(format("{} RSSI span {:.0f} dB • short-window observation only",
                      polls.high-polls.low>6?"WARNING":"PASS",polls.high-polls.low));
}
}
