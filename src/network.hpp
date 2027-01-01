#pragma once
#include "protection.hpp"

namespace cm {
// An OS-reported route is a logical relationship. It is never an AP association.
struct Observation {
    Sample sample;
    Link link;
    bool routed() const {
        return sample.origin=="live" && !sample.device.empty() && link.power=="On" &&
               link.path=="Available" && link.gateway=="Configured" &&
               protect::usableAddress(link.gatewayIP,sample.device);
    }
    string describe() const;
};
Observation inspectLocal();

struct Traffic {
    string utc;
    double elapsed=0;
    Rate rate{};
    uint64_t received=0,sent=0;
    bool valid=false;
};
class Accounting {
    optional<Counters> last;
    string previousName;
    optional<Clock::time_point> start;
    uint64_t down=0,up=0;
public:
    Traffic push(string name,optional<Counters> current);
};
void monitorTraffic(bool consent,bool persist,int count,std::atomic_bool& stop,
                    std::function<void(Traffic)> emitPoint);
vector<Traffic> trafficHistory(Store& db);
void deleteSession(Store& db,const string& id);
}
