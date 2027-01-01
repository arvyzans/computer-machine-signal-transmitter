#include "monitor_panel.hpp"
#include <ftxui/screen/screen.hpp>
using namespace cm;
#define CHECK(x) if(!(x))throw std::runtime_error(#x)
int main(){
    Config cfg;
    cfg.interval_ms=250;cfg.window_seconds=2;
    Frame f;
    cfg.distance_mm=2350;
    Link link;
    link.localIP="192.0.2.44";link.gatewayIP="192.0.2.1";
    auto render=[&](string mode){
        auto screen=ftxui::Screen::Create(ftxui::Dimension::Fixed(108),ftxui::Dimension::Fixed(32));
        auto panel=ui::monitorPanel(Run{mode},f,link,{},"","",cfg,false,{108,32},2);
        ftxui::Render(screen,panel);
        return screen.ToString();
    };
    auto live=render("live"),sim=render("simulation");
    CHECK(live.find(link.localIP)!=string::npos&&live.find(link.gatewayIP)!=string::npos);
    CHECK(live.find("2350 mm")!=string::npos);
    CHECK(sim.find("192.0.2.")==string::npos&&sim.find("2350 mm")==string::npos);
}
