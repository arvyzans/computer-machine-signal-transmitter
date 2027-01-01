#include "feasibility.hpp"
#include <limits>
#define CHECK(x) do{if(!(x)) throw std::runtime_error(#x);}while(false)
using namespace cm;
int main(){
    Clock::time_point start{};
    Counters first{1,1000,50,start};
    Counters last{1,15001000,55,start+5s};
    auto result=difference(first,last);
    CHECK(result && result->downBps==24000000 && result->upBps==8);
    CHECK(!difference({},last) && !difference(first,{}));
    CHECK(!difference(first,first));
    last.at=start+250ms;
    CHECK(difference(first,last)->upBps==160);
    last.index=2;
    CHECK(!difference(first,last));
    last.index=1;last.sent=0;
    CHECK(!difference(first,last));
    last.sent=55;last.received=0;
    CHECK(!difference(first,last));
    PollStats stats;
    CHECK(!stats.add(0,start) && !stats.add(-128,start));
    CHECK(!stats.add(std::numeric_limits<double>::quiet_NaN(),start));
    CHECK(stats.add(-50,start) && stats.add(-50,start+400ms));
    CHECK(!stats.add(-40,start+400ms));
    CHECK(stats.add(-55,start+1s) && stats.changes==1 && stats.hz()==2);
    CHECK(stats.high-stats.low==5);
}
