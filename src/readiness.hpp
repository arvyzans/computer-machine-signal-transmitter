#pragma once
#include "radio.hpp"
namespace cm {
// These are startup quality heuristics. Once armed, RSSI changes must
// continue to reach the anomaly detector.
inline string linkProblem(const Sample& s,const Link& link){
    if(link.power!="On"||link.path!="Available") return "Wi-Fi path unavailable";
    if(link.gateway!="Configured") return "no Wi-Fi gateway reported";
    if(s.device.empty()||s.channel<=0||!s.dbm||!std::isfinite(*s.dbm)||*s.dbm>=0)
        return "missing Wi-Fi measurements";
    if(*s.dbm < -75) return "weak signal (below -75 dBm)";
    if(s.noise&&(!std::isfinite(*s.noise)||*s.dbm-*s.noise<15))
        return "low signal-to-noise ratio (below 15 dB)";
    return {};
}
struct Readiness {
    static constexpr int required=6;
    int count=0;
    double low=0,high=0;
    string reason;
    bool check(const Sample& s,const Link& link,const Baseline& base,double threshold){
        reason=linkProblem(s,link);
        if(reason.empty()){
            double delta=std::abs(*s.dbm-base.mean);
            if(delta>4||delta>=threshold*std::max(1.,base.sd))
                reason="signal differs from clear-link calibration";
            low=count?std::min(low,*s.dbm):*s.dbm;
            high=count?std::max(high,*s.dbm):*s.dbm;
            if(high-low>6) reason="unstable signal (span above 6 dB)";
        }
        if(!reason.empty()){count=0;return false;}
        return ++count>=required;
    }
};
}
