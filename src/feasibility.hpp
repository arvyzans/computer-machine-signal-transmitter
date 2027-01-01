#pragma once
#include "core.hpp"
#include <cstdint>

namespace cm {
struct Counters {
    unsigned index;
    uint64_t received, sent;
    Clock::time_point at;
};
struct Rate {
    double seconds, downBps, upBps;
};
inline optional<Rate> difference(const optional<Counters>& first,const optional<Counters>& last){
    if(!first || !last || !first->index || first->index!=last->index ||
       last->received<first->received || last->sent<first->sent || last->at<=first->at)
        return {};
    auto dt=std::chrono::duration<double>(last->at-first->at).count();
    return Rate{dt,8.0*(last->received-first->received)/dt,8.0*(last->sent-first->sent)/dt};
}
inline bool validRSSI(double value){
    return std::isfinite(value) && value>=-127 && value<0;
}
struct PollStats {
    int count=0, changes=0;
    double previous=0, low=0, high=0;
    Clock::time_point start{}, end{};
    bool add(double value,Clock::time_point time){
        if(!validRSSI(value)||(count && time<=end)) return false;
        if(!count){start=time;low=high=value;}
        else if(previous!=value) ++changes;
        previous=value;
        low=std::min(low,value);
        high=std::max(high,value);
        end=time;
        ++count;
        return true;
    }
    double hz() const{
        return count<2?0:(count-1)/std::chrono::duration<double>(end-start).count();
    }
};
optional<size_t> wifiInterfaceCount(Store&);
string poweredWifiName(Store&,bool consent);
optional<Counters> interfaceCounters(Store&,bool consent,const string& name);
void feasibility(Notify report,const std::atomic_bool* stop=nullptr);
}
