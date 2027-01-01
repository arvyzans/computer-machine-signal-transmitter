#pragma once
#include "network.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QWidget>
#include <QSvgGenerator>
#include <QBuffer>
#include <numbers>

namespace cm::desktop {
inline QString qs(const string& s){return QString::fromStdString(s);}
inline QString number(double n,int decimals=2){return QString::number(n,'f',decimals);}
inline QString value(optional<double> n,QString suffix={}){return n?number(*n)+suffix:"N/A";}
struct Reading { Frame frame; Link link; };
enum View { Signal, Normalized, Variance, Spectrum, Topology, TrafficView };
inline QStringList views={"Waveform","Normalized","Variance","Spectrum","Neural topology","Traffic"};
inline QColor cyan("#60dcf4"),violet("#b59af8"),mint("#59dfae"),amber("#ffbb61"),muted("#94a9c2");
using Line=QList<QPointF>;
inline Line spectrum(const std::deque<Reading>& data,int lo,int hi){
    Line out;
    lo=std::max(lo,hi-255);
    int n=hi-lo+1;
    if(n<8) return out;
    auto sample=[&](int i)->const Sample& {return data[i].frame.sample;};
    double mean=0;
    double dt=(sample(hi).ms-sample(lo).ms)/1000.0/(n-1);
    if(dt<=0)return out;
    for(int i=lo;i<=hi;++i){
        if(!sample(i).dbm || sample(i).key()!=sample(hi).key())return {};
        if(i>lo && std::abs((sample(i).ms-sample(i-1).ms)/1000.0-dt)>.1*dt)return {};
        mean+=*sample(i).dbm/n;
    }
    for(int k=1;k<=n/2;++k){
        double re=0,im=0,f=k/(n*dt);
        for(int i=lo;i<=hi;++i){
            double angle=2*std::numbers::pi*f*(sample(i).ms-sample(lo).ms)/1000.;
            double centered=*sample(i).dbm-mean;
            re+=centered*std::cos(angle);im+=centered*std::sin(angle);
        }
        out.append({f,std::hypot(re,im)*(2*k==n?1:2)/n});
    }
    return out;
}
class Plot : public QWidget {
    QPointF dragStart,offset;
    bool dragging=false;
    double scale=1;
    int selected=-1;
    QList<QPointF> nodes;
public:
    std::deque<Reading> readings;
    std::deque<Traffic> traffic;
    int mode=Signal,window=120,cursor=-1;
    QString source="Idle";
    bool localOnly=false;
    std::function<void(int)> seek;
    Plot(){setMinimumSize(460,245);setMouseTracking(true);}
    int sizeOfData() const{return mode==TrafficView?int(traffic.size()):int(readings.size());}
    int firstIndex() const{return std::max(0,endIndex()-window+1);}
    int endIndex() const{return cursor<0?sizeOfData()-1:std::min(cursor,sizeOfData()-1);}
    void zoom(bool in){
        if(mode==Topology)scale=std::clamp(scale*(in?1.15:1/1.15),.55,3.);
        else window=std::clamp(in?window/2:window*2,8,3600);
        update();
    }
    void wheelEvent(QWheelEvent* e) override{zoom(e->angleDelta().y()>0);}
    void mousePressEvent(QMouseEvent* e) override{
        if(mode==Topology){
            dragStart=e->position();dragging=true;selected=-1;
            for(int i=0;i<nodes.size();++i)
                if(QLineF(nodes[i],dragStart).length()<40*scale)selected=i;
            update();
        }else if(mode!=Spectrum&&seek&&endIndex()>=0){
            double fraction=std::clamp((e->position().x()-68)/std::max(1,width()-96),0.,1.);
            int hi=endIndex(),lo=firstIndex();
            auto time=[&](int i){return mode==TrafficView?traffic[i].elapsed:readings[i].frame.sample.ms/1000.;};
            double target=time(lo)+(time(hi)-time(lo))*fraction;
            int nearest=lo;
            for(int i=lo+1;i<=hi;++i)if(std::abs(time(i)-target)<std::abs(time(nearest)-target)) nearest=i;
            seek(nearest);
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override{
        if(dragging){offset+=e->position()-dragStart;dragStart=e->position();update();}
    }
    void mouseReleaseEvent(QMouseEvent*) override{dragging=false;}
    void topology(QPainter& p,QRectF r,const Reading& row){
        const auto& s=row.frame.sample;
        Observation observation{s,row.link};
        bool simulated=s.origin=="simulation"&&source.startsWith("Simulation");
        bool routed=observation.routed()&&!localOnly;
        bool paired=routed||(simulated&&!localOnly);
        QPointF center=r.center()+offset;
        nodes={center-QPointF(paired?r.width()*.22*scale:0,0)};
        if(paired)nodes.append(center+QPointF(r.width()*.22*scale,0));
        QColor state=row.frame.activeEvent?amber:row.frame.score?mint:muted;
        if(paired){
            p.setPen(QPen(simulated?violet:cyan,2,simulated?Qt::DashLine:Qt::SolidLine));
            p.drawLine(nodes.first(),nodes.last());
            p.drawText(QRectF(center.x()-95,center.y()-31,190,25),Qt::AlignCenter,simulated?"Synthetic link":"Logical route");
        }
        for(int i=0;i<nodes.size();++i){
            auto pos=nodes[i];
            auto color=i?(simulated?violet:cyan):state;
            p.setBrush(QColor("#162c42"));p.setPen(QPen(color,selected==i?4:2));
            p.drawEllipse(pos,34*scale,34*scale);
            p.setPen(Qt::white);
            QString role=i?(simulated?"Test peer":"Gateway"):(simulated?"Test Mac":s.origin=="live"?"Mac":"Source");
            p.drawText(QRectF(pos.x()-60,pos.y()-13,120,26),Qt::AlignCenter,role);
            QString ip=simulated?"Simulation":qs(i?row.link.gatewayIP:row.link.localIP);
            p.setPen(muted);
            p.drawText(QRectF(pos.x()-140,pos.y()+36*scale,280,28),Qt::AlignCenter,ip);
        }
        p.setPen(state);
        QString detail=row.frame.activeEvent?"RSSI anomaly · cause and location unknown":
            !paired?"No verified peer relationship":simulated?"Simulated relationship":"Wi-Fi route · access point identity unknown";
        if(selected==0)detail="Source · "+qs(s.device)+" · "+qs(s.utc)+" · "+value(s.dbm," dBm");
        if(selected==1&&paired)detail=simulated?"Synthetic peer":"Network.framework gateway · "+qs(s.utc);
        p.drawText(QRectF(8,height()-42,width()-16,28),Qt::AlignCenter,detail);
    }
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),QColor("#0c1726"));
        QRectF r(68,54,width()-96,height()-104);
        int hi=endIndex(),lo=firstIndex();
        auto note=[&](QString text){p.setPen(muted);p.drawText(rect(),Qt::AlignCenter,text);};
        p.setPen(Qt::white);
        p.drawText(20,27,views[mode]+"    /    "+source);
        if(hi<0){note(mode==TrafficView?"Start authorized local traffic monitoring":"Choose a source and press Start, or open a recording");return;}
        if(mode==Topology){topology(p,r,readings[hi]);return;}
        Line a,b;
        QString unit="dBm",legend="Raw RSSI     /     EMA";
        if(mode==Spectrum){
            a=spectrum(readings,lo,hi);
            if(a.isEmpty()){note("Need 8+ valid readings with interval jitter ≤ 10%");return;}
            unit="dB";legend="RSSI amplitude · mean removed";
        }else{
            if(mode==TrafficView){unit="Mbit/s";legend="Download     /     Upload";}
            if(mode==Normalized){unit="z";legend="Rolling z-score";}
            if(mode==Variance){unit="dB²";legend="Rolling variance";}
            for(int i=lo;i<=hi;++i){
                if(mode==TrafficView){
                    auto& t=traffic[i];
                    a.append({t.elapsed,t.valid?t.rate.downBps/1e6:NAN});
                    b.append({t.elapsed,t.valid?t.rate.upBps/1e6:NAN});
                }else{
                    auto& f=readings[i].frame;
                    double x=f.sample.ms/1000.;
                    double v=f.sample.dbm.value_or(NAN);
                    if(mode==Normalized)v=f.sample.dbm&&f.sd>0?f.normalized:NAN;
                    if(mode==Variance)v=f.sample.dbm?f.variance:NAN;
                    a.append({x,v});
                    if(mode==Signal)b.append({x,f.sample.dbm?f.ema:NAN});
                }
            }
        }
        double low=INFINITY,high=-INFINITY;
        auto extend=[&](double v){if(std::isfinite(v)){low=std::min(low,v);high=std::max(high,v);}};
        for(auto& pt:a)extend(pt.y());
        for(auto& pt:b)extend(pt.y());
        optional<double> base;
        if(mode==Signal)base=readings[hi].frame.base;
        if(base)extend(*base);
        if(!std::isfinite(low)){note("No usable values for this view");return;}
        double pad=std::max(.001,(high-low)*.15);
        if(mode==Signal)pad=std::max(1.,pad);
        low-=pad;high+=pad;
        if(mode==TrafficView||mode==Variance||mode==Spectrum)low=0;
        double left=a.first().x(),right=std::max(left+.001,a.last().x());
        auto x=[&](double t){return r.left()+r.width()*(t-left)/(right-left);};
        auto y=[&](double t){return r.bottom()-r.height()*(t-low)/(high-low);};
        p.setPen(cyan);p.drawText(QRect(10,10,width()-30,23),Qt::AlignRight,legend+"   ·   "+unit);
        for(int i=0;i<=4;++i){
            double fx=r.left()+r.width()*i/4,fy=r.top()+r.height()*i/4;
            p.setPen(QColor("#203449"));p.drawLine(QPointF(fx,r.top()),QPointF(fx,r.bottom()));
            p.drawLine(QPointF(r.left(),fy),QPointF(r.right(),fy));
            p.setPen(muted);
            p.drawText(QRectF(0,fy-9,60,18),Qt::AlignRight,QString::number(high-(high-low)*i/4,'g',4));
            p.drawText(QRectF(fx-35,r.bottom()+8,70,20),Qt::AlignCenter,number(left+(right-left)*i/4,2));
        }
        p.drawText(QRectF(0,height()-23,width(),20),Qt::AlignCenter,mode==Spectrum?"Variation frequency (Hz)":"Elapsed time (s)");
        if(base){p.setPen(QPen(mint,1,Qt::DashLine));p.drawLine(QPointF(r.left(),y(*base)),QPointF(r.right(),y(*base)));}
        auto draw=[&](const Line& line,QColor color){
            QPainterPath path;
            bool connected=false;
            for(int i=0;i<line.size();++i){
                auto pt=line[i];
                if(!std::isfinite(pt.y())){connected=false;continue;}
                QPointF pos(x(pt.x()),y(pt.y()));
                if(i>0 && mode!=Spectrum && mode!=TrafficView &&
                   readings[lo+i].frame.sample.key()!=readings[lo+i-1].frame.sample.key())connected=false;
                if(connected)path.lineTo(pos);
                else {path.moveTo(pos);p.setPen(color);p.drawEllipse(pos,2,2);}
                connected=true;
                if(&line==&a&&mode==Signal&&readings[lo+i].frame.newEvent){p.setPen(amber);p.drawEllipse(pos,5,5);}
            }
            p.setPen(QPen(color,1.9));p.drawPath(path);
        };
        draw(a,cyan);draw(b,violet);
    }
};
}
