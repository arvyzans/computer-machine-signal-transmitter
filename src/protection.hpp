#pragma once
#include "radio.hpp"
#include "feasibility.hpp"
#include <charconv>

namespace cm::protect {
enum class Capability { Wifi, LocalCounters, CSI, Router, Communication, NetworkWrite };
void require(Store&,Capability,bool consent=false);
bool usableAddress(const string&,const string& device);
void validateNative(Sample&,Link&);
bool validBaseline(Baseline);
void transaction(Store&,const std::function<void()>&);
template<class T> T numeric(const string& text){
    T value{};
    auto end=text.data()+text.size();
    auto result=std::from_chars(text.data(),end,value);
    if(result.ec!=std::errc{}||result.ptr!=end||!std::isfinite(value))
        throw PublicError("Invalid stored number");
    return value;
}
}
