#pragma once
#include "monitor_panel.hpp"
#include <mutex>
#include <thread>
#include <unistd.h>
#include <ftxui/screen/terminal.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>

namespace cm {
inline string warning(const Frame& f){
    return std::format("WARNING [{}] Signal anomaly #{} at {} • {:.1f} dBm • score {:.2f}",
        f.sample.origin,f.events,f.sample.utc,*f.sample.dbm,*f.score);
}
inline void bell(){
    if(isatty(STDERR_FILENO)) std::cerr<<'\a'<<std::flush;
}

inline void monitorView(const Run& r){
    using namespace ftxui;
    auto screen=ScreenInteractive::Fullscreen();
    std::atomic_bool stop=false;
    std::mutex lock;
    Frame latest;
    std::deque<Frame> readings;
    Link link;
    string message="Checking system and signal…",alert;
    const auto cfg=config();
    bool done=false;
    int panel=0;
    auto view=Renderer([&]{
        std::lock_guard guard(lock);
        auto banner=alert;
        if(!banner.empty()){
            auto phase=latest.activeEvent?(done?"Observed at least":"Ongoing"):"Duration";
            banner+=std::format(" • {} {:.3f} s",phase,latest.duration/1000.);
        }
        return ui::monitorPanel(r,latest,link,readings,message,banner,cfg,done,Terminal::Size(),panel);
    });
    auto component=CatchEvent(view,[&](Event e){
        {
            std::lock_guard guard(lock);
            if(e==Event::ArrowLeft||e==Event::ArrowRight){
                panel=e==Event::ArrowRight?panel%6+1:(panel<=1?6:panel-1);
                return true;
            }
            if(e.is_character()&&e.character().size()==1&&e.character()[0]>='0'&&e.character()[0]<='6'){
                panel=e.character()[0]-'0';
                return true;
            }
        }
        if(e==Event::Character('a')||e==Event::Character('A')){
            std::lock_guard guard(lock);
            alert.clear();
            return true;
        }
        if(e==Event::Character('q')||e==Event::Character('Q')||e==Event::Escape){
            stop=true;
            screen.Exit();
            return true;
        }
        return false;
    });
    std::thread worker([&]{
        auto notify=[&](string msg){
            {std::lock_guard guard(lock); message=std::move(msg);}
            screen.PostEvent(Event::Custom);
        };
        try{
            run(r,stop,notify,[&](Frame f){
                {
                    std::lock_guard guard(lock);
                    latest=f;
                    readings.push_front(f);
                    if(readings.size()>128) readings.pop_back();
                    if(f.newEvent) alert=warning(f);
                }
                if(f.newEvent) bell();
                screen.PostEvent(Event::Custom);
            },[&](const Sample&,const Link& current){
                std::lock_guard guard(lock);link=current;
            });
        }catch(const std::exception& e){notify(safeError(e));}
        {std::lock_guard guard(lock);done=true;}
        screen.PostEvent(Event::Custom);
    });
    try{screen.Loop(component);}
    catch(...){stop=true;worker.join();throw;}
    stop=true;
    worker.join();
}
}
