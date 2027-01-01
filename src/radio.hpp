#pragma once
#include "core.hpp"
#include <memory>
namespace cm {
// Ephemeral link metadata never enters the measurement model or storage.
struct Link {
    string power="Unavailable",path="Unknown",gateway="Unknown",phy="N/A",width="N/A";
    string localIP="N/A",gatewayIP="N/A";
    optional<double> rate;
    bool constrained=false;
    unsigned interruptions=0;
};
class Radio {
    Store& store;
    Sample acquire(Link&);
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    explicit Radio(Store&);
    ~Radio();
    Sample read(Link&);
};
struct Continuity {
    string key;
    unsigned interruptions=0;
    bool available=false;
    enum Change { same,lost,restored,switched };
    Change update(const Sample& s,const Link& l){
        bool valid=s.dbm.has_value();
        bool changed=available&&valid&&(key!=s.key()||interruptions!=l.interruptions);
        auto result=available&&!valid?lost:!available&&valid?restored:changed?switched:same;
        key=s.key();interruptions=l.interruptions;available=valid;
        return result;
    }
};
}
