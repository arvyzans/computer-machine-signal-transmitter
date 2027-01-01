#pragma once
#include "panels.hpp"

namespace cm::ui {
inline string number(optional<double> v,string unit=""){
    return v?format("{:.2f}{}",*v,unit):"—";
}

inline Element monitorPanel(const Run& run,const Frame& f,const Link& link,
        const std::deque<Frame>& readings,const string& message,const string& alert,
        const Config& cfg,bool done,Dimensions d,int panel=0){
    double threshold=cfg.threshold;
    auto& s=f.sample;
    int w=d.dimx,h=d.dimy;
    bool live=run.mode=="live",waiting=s.utc.empty(),wide=!panel&&w>=100&&h>=25;
    bool summaryVisible=panel<=1&&h>=15;
    auto state=done?"Stopped":waiting?"Checking link":f.state;
    auto stateColor=done?muted:!alert.empty()?orange:f.base?mint:gold;
    const string status=done?"Monitoring stopped":waiting?"Not monitoring yet":
        f.base?"Alerts enabled":"Alerts off • calibrate before monitoring";
    Elements rows={header("MONITOR",live?"LIVE WI-FI":"SIMULATION",live?blue:gold,w)};
    if(summaryVisible){
        Elements left={
            hbox({label(" RSSI  "),label(number(s.dbm," dBm"),blue)|bold}),
            hbox({label(" State "),label(state,stateColor)|bold}),
            label(waiting?" Waiting for diagnostics":" "+s.utc)
        };
        Elements summary={vbox(left),filler()};
        if(w>=78){

            summary.push_back(vbox({
                hbox({label("Score    "),
                      label("  "+number(f.score)+" / "+format("{:g}",threshold)+" ",gold)}),
                pairRow("Baseline",number(f.base," dBm"),purple),
                pairRow("Read rate",f.hz?number(f.hz," Hz"):"—",blue)
            }));
        }
        rows.push_back(box("¹","signal",blue,hbox(std::move(summary))));
    }
    if(wide||(panel>=2&&panel<=5)){
        auto address=[&](string ip){
            if(!live)return string("N/A");
            return wide&&int(ip.size())>w/4-10?string("See 2"):ip;
        };
        Elements network={
            pairRow("Wi-Fi",s.device.empty()?"—":s.device,blue),
            pairRow("Mac IP",address(link.localIP)),
            pairRow("GW IP",address(link.gatewayIP)),
            pairRow("Manual",live?cfg.distance():"N/A",gold)
        };
        if(panel==2){
            network.push_back(pairRow("Wi-Fi path",live?link.path:"N/A"));
            network.push_back(pairRow("Gateway",live?link.gateway:"N/A"));
            network.push_back(pairRow("Band",s.band.empty()?"—":s.band));
            network.push_back(label(" GW IP = gateway address"));
            if(live)network.push_back(paragraph(" Manual = Mac to Wi-Fi access point. Set distance_mm in config."));
        }
        Elements metrics={
            box("²","link",blue,vbox(std::move(network))),
            box("³","radio",purple,vbox({
                pairRow("Channel",s.channel?std::to_string(s.channel):"—",purple),
                pairRow("Mode",link.phy),pairRow("Noise",number(s.noise," dBm")),
                pairRow("Tx rate",number(link.rate," Mbps"))})),
            box("⁴","statistics",purple,vbox({
                pairRow("Average",s.dbm?number(f.mean," dBm"):"—",purple),
                pairRow("Median",s.dbm?number(f.median," dBm"):"—"),
                pairRow("SD",s.dbm?number(f.sd," dB"):"—"),
                pairRow("Variance",s.dbm?number(f.variance," dB²"):"—")})),
            box("⁵","events",gold,vbox({
                pairRow("Count",std::to_string(f.events),gold),
                pairRow("Last UTC",f.last.empty()?"—":f.last.substr(11,8)),
                pairRow(f.activeEvent?(done?"Observed":"Ongoing"):"Duration",
                    f.events?format("{:.3f} s",f.duration/1000.):"—",gold),
                pairRow("Elapsed",waiting?"—":number(s.ms/1000.," s"))}))
        };
        if(wide)rows.push_back(cards(w,std::move(metrics)));
        else rows.push_back(metrics[panel-2]);
    }
    // Reserve room for the warning even on a short terminal.
    if((!panel||panel==6)&&h>=12){
        bool medium=w>=76;
        Elements table={hbox({field("    UTC",17),field("RSSI dBm",13),field("Score",10),
                              field(medium?"EMA dBm":"",medium?13:0),label("State",ink)})|bold};
        auto capacity=std::max(1,h-(wide?6:0)-(summaryVisible?5:0)-10);
        for(int i=0;i<std::min(capacity,int(readings.size()));++i){
            auto& row=readings[i];
            auto line=hbox({
                label(i?"    ":" ▶  ",gold),field(row.sample.utc.substr(11,12),13,muted),
                field(number(row.sample.dbm),13,blue),field(number(row.score),10,gold),
                field(medium&&row.sample.dbm?number(row.ema):"",medium?13:0,purple),
                label(row.state,row.score&&*row.score>=threshold?orange:ink)|xflex,filler()
            });
            table.push_back(i?line:line|bold|bgcolor(selected));
        }
        if(readings.empty())table.push_back(label(" No readings yet"));
        table.push_back(filler());
        rows.push_back(box("⁶","readings",orange,vbox(std::move(table)))|yflex);
    }else rows.push_back(filler());
    if(!alert.empty())rows.push_back(paragraph(alert)|bold|color(Color::White)|bgcolor(Color::Red));
    else rows.push_back(label(" "+status,stateColor)|bold);
    if(h>=18)rows.push_back(label(" Signal changes alone cannot confirm human motion."));
    rows.push_back(paragraph(" "+message)|color(ink));
    Elements keys={key("A","Acknowledge"),key("Q","Stop")};
    if(w>=56){
        keys.push_back(key("←→", "panel"));
        keys.push_back(key(panel?"0":"1–6",panel?"all":"focus"));
    }else if(w>=39)keys.push_back(key("←→","panel"));
    keys.push_back(filler());
    if(w>=100)keys.push_back(label(panel?format("Panel {} / 6  ",panel):"All panels  "));
    rows.push_back(hbox(std::move(keys)));
    return page(std::move(rows));
}
}
