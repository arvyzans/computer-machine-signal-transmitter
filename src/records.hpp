#pragma once
#include "panels.hpp"

namespace cm::ui {
inline void records(const string& kind){
    Store db;
    const bool sessions=kind=="sessions",events=kind=="history";
    auto rows=db.sql(sessions?
        "SELECT id,utc,mode,origin,(SELECT count(*) FROM samples WHERE session=id),"
        "(SELECT count(*) FROM events WHERE session=id) FROM sessions ORDER BY id DESC LIMIT 100":
        events?"SELECT t.id,e.utc,t.mode,t.origin,e.state,printf('%.2f',e.score),"
        "CASE WHEN e.duration_ms IS NULL THEN 'N/A' WHEN e.ended_utc IS NULL THEN printf('>=%.3f s',e.duration_ms/1000.0) "
        "ELSE printf('%.3f s',e.duration_ms/1000.0) END,e.ended_utc FROM events e "
        "JOIN sessions t ON t.id=e.session ORDER BY e.rowid DESC LIMIT 100":
        "SELECT rowid,utc,message FROM logs ORDER BY rowid DESC LIMIT 100");
    auto screen=ScreenInteractive::Fullscreen();
    int index=0;
    auto view=Renderer([&]{
        auto d=Terminal::Size();
        bool wide=d.dimx>=85;
        bool detail=d.dimy>=16&&!rows.empty();
        int capacity=std::max(1,d.dimy-(detail?11:5));
        int start=std::max(0,std::min(index-capacity/2,int(rows.size())-capacity));
        Elements table;
        auto row=[&](const vector<string>& r,bool active,bool heading){
            Elements cells={label(active?" ▶ ":"   ",gold),field(r[0],9,blue),
                field(wide?r[1]:r[1].substr(0,10),wide?26:12,muted)};
            if(sessions||events){
                if(wide)cells.push_back(field(r[2],15,purple));
                cells.push_back(field(r[3],13,ink));
                cells.push_back(field(r[4],sessions?12:17,gold));
                if(wide)cells.push_back(field(r[5],9,orange));
                if(events&&d.dimx>=107)cells.push_back(label(r[6],gold));
            }else cells.push_back(label(r[2],ink)|xflex);
            cells.push_back(filler());
            auto line=hbox(std::move(cells));
            if(heading)return line|bold;
            return active?line|bgcolor(selected)|bold:line;
        };
        table.push_back(row({sessions||events?"Session":"Log","UTC",sessions||events?"Mode":"Message","Origin",
                             sessions?"Samples":"Event",sessions?"Events":"Score","Duration"},false,true));
        if(rows.empty())table.push_back(label(" No records yet."));
        for(int i=start;i<int(rows.size())&&i<start+capacity;i++)
            table.push_back(row(rows[i],i==index,false));
        table.push_back(filler());
        if(detail){
            auto& r=rows[index];
            table.push_back(separator()|color(orange));
            table.push_back(label(" "+string(sessions||events?"SESSION":"LOG")+"  #"+r[0]+"   "+r[1],ink)|bold);
            if(sessions||events){
                table.push_back(label(" "+r[2]+"  /  "+r[3],blue));
                table.push_back(label(sessions?" "+r[4]+" saved samples    "+r[5]+" events":
                                     " "+r[4]+"    score "+r[5]+"    Duration "+r[6],gold));
                table.push_back(label(sessions?(r[4]=="0"?" No stored readings":" Use this session ID with export"):
                                     r[7].empty()?" End time unknown":" End UTC  "+r[7]));
            }else table.push_back(paragraph(" "+r[2])|size(HEIGHT,EQUAL,3));
        }
        return page({header("local records",format("{} rows",rows.size()),blue,d.dimx),
                     box(" ",kind,orange,vbox(std::move(table)))|yflex,
                     hbox({key("←→↑↓","select"),key("Q","return"),filler(),label("Latest 100  ")})});
    });
    auto keys=CatchEvent(view,[&](Event e){
        if(e==Event::Escape||e==Event::Character('q')||e==Event::Character('Q')) screen.Exit();
        else if((e==Event::ArrowDown||e==Event::ArrowRight)&&index+1<int(rows.size())) ++index;
        else if((e==Event::ArrowUp||e==Event::ArrowLeft)&&index>0) --index;
        else return false;
        return true;
    });
    screen.Loop(keys);
}
}
