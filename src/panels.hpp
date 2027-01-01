#pragma once
#include "radio.hpp"
#include <ftxui/component/component.hpp>
#include <ftxui/screen/terminal.hpp>

namespace cm::ui {
using namespace ftxui;
using std::format;
inline const auto navy=Color::RGB(16,23,38), ink=Color::RGB(229,234,245),
    muted=Color::RGB(154,169,195), blue=Color::RGB(53,157,255),
    purple=Color::RGB(164,128,245), gold=Color::RGB(255,197,48),
    orange=Color::RGB(255,132,58), mint=Color::RGB(78,216,183),
    track=Color::RGB(40,53,80), selected=Color::RGB(31,46,76);

inline Element label(string s,Color c=muted){return text(s)|color(c);}
inline Element field(string s,int width,Color c=ink){
    return label(s,c)|size(WIDTH,EQUAL,width);
}
inline Element pairRow(string name,string value,Color c=ink){
    return hbox({label(" "+name),filler(),label(value+" ",c)});
}
inline Element box(string n,string title,Color shade,Element inside){
    return window(hbox({label(n,gold),label(title+" ",ink)|bold}),
                  inside|color(ink))|color(shade);
}
inline Element page(Elements children){
    return vbox(std::move(children))|color(ink)|bgcolor(navy);
}
inline Element header(string section,string state,Color accent,int width){
    return hbox({label(string(" cmst v")+cm::version+" ",ink)|bold,
        label(width>=68?"─  "+section:""),filler(),label("● "+state+"  ",accent)|bold,
        label(width>=68?now().substr(11,8)+" UTC ":"")});
}
inline Element key(string k,string action){
    return hbox({label(" "+k,gold)|bold,label(" "+action+" ",ink)});
}
inline Element cards(int width,Elements panels){
    Elements columns;
    for(auto& p:panels){
        if(!columns.empty())columns.push_back(text(" "));
        columns.push_back(p|size(WIDTH,EQUAL,(width-3)/4)|xflex_grow);
    }
    return hbox(std::move(columns))|size(HEIGHT,EQUAL,6);
}

struct Overview {
    Config cfg;
    bool configured=true;
    string model=machine();
    bool busy=radioBusy(),authorized;
    int live=0,sim=0,imports=0,total=0;
    string events,profiles;
    Rows recent;
    Overview(){
        Store db(Store::Access::Authorization);
        authorized=db.allowed();
        try{cfg=config();}
        catch(const PublicError&){configured=false;model+=" · Invalid config.toml";}
        for(auto& r:db.sql("SELECT mode,count(*) FROM sessions GROUP BY mode")){
            int n=std::stoi(r[1]);
            total+=n;
            if(r[0]=="live")live=n;
            if(r[0]=="simulation")sim=n;
            if(r[0]=="import")imports=n;
        }
        events=db.sql("SELECT count(*) FROM events")[0][0];
        profiles=db.sql("SELECT count(*) FROM profiles WHERE key LIKE 'clear-v2/%' AND julianday('now')-julianday(utc) BETWEEN 0 AND 1")[0][0];
        recent=db.sql("SELECT id,utc,mode,origin,(SELECT count(*) FROM samples WHERE session=id) FROM sessions ORDER BY id DESC LIMIT 4");
    }
};
struct Action {string name,group,summary;};
inline const vector<Action> actions={
    {"authorize","system","Grant or revoke Wi-Fi access"},
    {"doctor","system","Check the Wi-Fi interface, signal and storage"},
    {"calibrate","live","Capture 20 readings with a clear, still link"},
    {"monitor","live","Check six stable readings, then arm alerts"},
    {"calibrate simulation","test","Build a separate synthetic reference"},
    {"simulation","test","Test the warning system without Wi-Fi"},
    {"history","records","Review recent signal anomalies"},
    {"sessions","records","List monitoring sessions and saved samples"},
    {"config","system","Edit the sample interval, threshold and retention"},
    {"import","files","Save a CSV or JSON recording in the local library"},
    {"export","files","Write a saved session to CSV or JSON"},
    {"replay","files","Read a recording with alerts disabled"},
    {"logs","system","Review recent diagnostics and messages"},
    {"exit","system","Close CMST and return to the shell"}
};
inline Element actionRow(const EntryState& e,int width){
    auto it=std::find_if(actions.begin(),actions.end(),[&](auto& a){return a.name==e.label;});
    auto tone=it->group=="test"?purple:it->group=="live"?mint:blue;
    Elements row={label(e.active?" ▶ ":"   ",gold),label(format("{:2}  ",it-actions.begin()+1),gold),field(e.label,22,e.active?gold:ink)};
    if(width>=42)row.push_back(field(it->group,11,tone));
    if(width>=66)row.push_back(label(it->summary,e.active?ink:muted)|xflex);
    row.push_back(filler());
    auto line=hbox(std::move(row));
    return e.active?line|bold|bgcolor(selected):line;
}
inline Element dashboard(const Overview& o,Element menu,int index,Dimensions d){
    int w=d.dimx,h=d.dimy;
    bool wide=w>=100&&h>=26;
    Elements rows={header("signal monitor",o.authorized?"Authorized":"Restricted",o.authorized?mint:gold,w)};
    if(w>=68&&h>=19){
        auto share=[&](string name,int n){
            return hbox({field(name,12),
                         field(format("{:>6} ",n),7,blue)});
        };
        rows.push_back(box(" ","overview",blue,hbox({
            vbox({label(" "+o.model,ink)|bold,label(o.busy?" ● Radio busy":" ○ Radio idle",blue),
                  label(format(" {} sessions   {} anomalies",o.total,o.events))}),
            filler(),vbox({share("Live",o.live),share("Simulation",o.sim),share("Imported",o.imports)})
        })));
    }
    if(wide){
        rows.push_back(cards(w,{
            box(" ","sampling",blue,vbox({
                pairRow("Source","RSSI",blue),pairRow("Interval",o.configured?format("{} ms",o.cfg.interval_ms):"N/A"),
                pairRow("Target",o.configured?format("{:.1f} Hz",1000./o.cfg.interval_ms):"N/A"),pairRow("CSI","N/A")})),
            box(" ","readiness",purple,vbox({
                pairRow("Profiles",o.profiles,purple),pairRow("Window","6 reads"),
                pairRow("Timeout","30 s"),pairRow("Link","Unchecked")})),
            box(" ","alerts",gold,vbox({
                pairRow("Threshold",o.configured?format("{:g}",o.cfg.threshold):"N/A",gold),pairRow("Saved",o.events),
                pairRow("Output","Terminal"),pairRow("Status","Idle")})),
            box(" ","storage",orange,vbox({
                pairRow("Database","SQLite"),pairRow("Recording",!o.configured?"N/A":o.cfg.record?"On":"Off",orange),
                pairRow("Retention",o.configured?format("{} d",o.cfg.retention_days):"N/A"),pairRow("Imports",std::to_string(o.imports))}))
        }));
    }
    Elements table;
    if(h>=15){
        table.push_back(hbox({field("    #  Command",29),field(w>=42?"Group":"",11),
                              label(w>=66?"Description":"",ink)})|bold);
    }
    table.push_back(menu|vscroll_indicator|yframe|yflex);
    if(h>=32&&w>=76){
        table.push_back(separator()|color(orange));
        table.push_back(hbox({label(" SELECTED  ",gold)|bold,label(actions[index].summary,ink)}));
        if(h>=37){
            table.push_back(label(" RECENT SESSIONS    UTC                    MODE           ORIGIN         SAMPLES",muted)|bold);
            if(o.recent.empty())table.push_back(label(" No sessions recorded yet."));
            for(auto& r:o.recent)table.push_back(hbox({field(" #"+r[0],20,blue),field(r[1].substr(0,19),23),
                field(r[2],15),field(r[3],15,purple),label(r[4],gold)}));
        }
    }
    rows.push_back(box(" ","commands",orange,vbox(std::move(table)))|yflex);
    Elements footer={key("←→↑↓",w>=53?"select":"")};
    if(w>=39)footer.push_back(key("1–14",w>=53?"jump":""));
    footer.push_back(key("Enter","open"));
    if(w>=92){footer.push_back(key("m","monitor"));footer.push_back(key("h","history"));footer.push_back(key("c","config"));}
    footer.push_back(key("Q","Quit"));footer.push_back(filler());
    if(w>=111)footer.push_back(label("LOCAL ONLY  "));
    rows.push_back(hbox(std::move(footer)));
    return page(std::move(rows));
}
}
