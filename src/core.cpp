#include "protection.hpp"
#include "readiness.hpp"
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <thread>
namespace cm {
using namespace std;
void record(Store&,string,const Frame&);
string Sample::key() const{return format("{}:{}:{}:{}",origin,device,channel,band);}
Frame Filter::push(Sample s,optional<Baseline> b,double threshold){
    Frame f;
    if(s.ms<0||(s.dbm&&!validRSSI(*s.dbm))||
       (s.origin!="simulation"&&s.origin!="live"&&s.origin!="unknown")||
       (!window.empty()&&s.ms<=window.back().ms)) s.dbm.reset();
    if(s.origin=="unknown"||!std::isfinite(threshold)||threshold<1||threshold>100||
       (b&&!protect::validBaseline(*b))) b.reset();
    f.sample=s;f.events=events;f.last=last;f.duration=lastDuration;
    if(!s.dbm||(!window.empty()&&(s.key()!=window.back().key()||s.ms-window.back().ms>30000))){
        window.clear();streak=0;
    }
    if(!b) streak=0;
    if(!s.dbm) return f;
    double x=*s.dbm;
    if(window.size()>=2) f.peak=*window.back().dbm>x&&*window.back().dbm>*window[window.size()-2].dbm;
    ema=window.empty()?x:0.25*x+0.75*ema;
    f.ema=ema;
    window.push_back(s);
    if(window.size()>20) window.pop_front();
    f.windowSize=window.size();
    vector<double> z;
    for(auto& p:window){z.push_back(*p.dbm);f.mean+=*p.dbm;}
    f.mean/=z.size();
    for(double v:z) f.variance+=pow(v-f.mean,2);
    f.variance/=z.size();
    f.sd=sqrt(f.variance);
    sort(z.begin(),z.end());
    f.median=(z[z.size()/2]+z[(z.size()-1)/2])/2;
    if(f.sd>0) f.normalized=(x-f.mean)/f.sd;
    f.outlier=abs(f.normalized)>3;
    if(s.ms>window.front().ms) f.hz=(window.size()-1)*1000./(s.ms-window.front().ms);
    f.state="Uncalibrated";
    if(b){
        f.base=b->mean;
        f.score=abs(ema-b->mean)/max(1.,b->sd);
        if(*f.score>=threshold){
            if(!streak++){f.newEvent=true;onset=s.ms;last=s.utc;++events;}
            f.state="Signal anomaly";
            f.activeEvent=true;
            f.events=events;f.last=last;
        }else{
            f.endedEvent=streak>0;
            streak=0;f.state="Stable signal";
        }
        if(f.activeEvent||f.endedEvent) f.duration=lastDuration=s.ms-onset;
    }
    return f;
}
string stats(const Frame& f){
    auto& s=f.sample;
    return format("{} +{} ms  {}  {}  {}",s.utc,s.ms,
        s.dbm?format("{:.2f} dBm  EMA {:.2f}  SD {:.2f}  {:.2f} Hz",*s.dbm,f.ema,f.sd,f.hz):"N/A",
        f.state,f.score?format("score {:.2f}",*f.score):"")+
        (f.activeEvent||f.endedEvent?format("  {} {:.3f} s",f.activeEvent?"ongoing":"duration",f.duration/1000.):"");
}
struct Lease {
    int fd=-1;
    bool acquire(){
        fd=open((home()/"radio.lock").c_str(),O_RDWR|O_NOFOLLOW|O_CREAT,0600);
        return fd>=0&&flock(fd,LOCK_EX|LOCK_NB)==0;
    }
    ~Lease(){if(fd>=0) close(fd);}
};
bool radioBusy(){Lease probe;return !probe.acquire();}
void run(Run r,atomic_bool& stop,Notify notify,function<void(Frame)> emitFrame,LinkUpdate update){
    Store db;
    auto cfg=config();
    bool live=r.mode=="live",replay=r.mode=="replay",sim=r.mode=="simulation";
    if(!live&&!sim&&!replay) throw PublicError("Unknown source");
    if(replay) validate(r.replay);
    if(r.calibrate&&replay) throw PublicError("Replay cannot calibrate live hardware");
    Lease lease;
    unique_ptr<Radio> radio;
    Link link;
    Continuity continuity;
    auto say=[&](string s){db.log(r.mode+" | "+s);notify(s);};
    say("Source: "+r.mode+(replay?" / "+r.replay.front().origin:"")+" • RSSI • CSI UNSUPPORTED");
    if(db.sql("PRAGMA quick_check")[0][0]!="ok"||fs::space(home()).available<1024*1024)
        throw PublicError("FAIL database integrity or disk space");
    say("PASS SQLite, storage and integrity • "+machine());
    if(live){
        if(!db.allowed()) throw PublicError("FAIL Restricted. Authorize hardware access first.");
        if(!lease.acquire()) throw PublicError("FAIL Wi-Fi acquisition busy");
        protect::require(db,protect::Capability::Wifi);
        radio=make_unique<Radio>(db);
        say("PASS Authorization");
    }
    int tick=0;
    auto sample=[&]{
        Sample s;
        if(live){
            s=radio->read(link);
        }else if(sim){
            s.origin="simulation";s.device="synthetic";
            s.dbm=-55+sin(tick*0.7)+(tick%48>=26&&tick%48<34?9:0);
            tick++;
        }
        if(sim) s.utc=now();
        if(live&&update) update(s,link);
        return s;
    };
    Sample probe;
    auto interval=chrono::milliseconds(cfg.interval_ms);
    if(live&&r.calibrate) interval=max(interval,1000ms);
    if(replay){
        probe=r.replay.front();
        say("PASS file validation • recorded timing");
    }else{
        auto start=Clock::now();
        double low=0,high=-128;
        for(int i=0;i<3;i++){
            if(stop) return;
            auto s=sample();
            if(live){
                auto change=continuity.update(s,link);
                if(!i) say("Wi-Fi "+link.power+" • path "+link.path+" • gateway "+link.gateway+" • reachability UNKNOWN");
                // Addresses belong in the terminal only, never the persistent log.
                if(!i) notify("Mac Wi-Fi IP "+link.localIP+" • Gateway IP "+link.gatewayIP+
                    " • Mac to access point (manual) "+cfg.distance());
                if(link.power=="Off") throw PublicError("FAIL Wi-Fi is off. Turn it on in System Settings and retry.");
                if(link.power=="Unavailable") throw PublicError("FAIL No Wi-Fi interface reported by macOS.");
                if(change==Continuity::switched) throw PublicError("FAIL Wi-Fi changed during diagnostics. Retry.");
                if(!i&&s.dbm) say(format("{} • {} • channel {} • {} • {} • {}",
                    s.device,s.band,s.channel,link.width,link.phy,link.rate?format("{:.1f} Mbps",*link.rate):"rate N/A"));
            }
            if(!s.dbm) throw PublicError("FAIL RSSI unavailable. Check Wi-Fi association and macOS permissions.");
            if(i&&s.key()!=probe.key()) throw PublicError("FAIL interface or channel changed");
            probe=s;
            low=min(low,*s.dbm);high=max(high,*s.dbm);
            if(i<2) this_thread::sleep_for(min(interval,250ms));
        }
        auto ms=chrono::duration<double,milli>(Clock::now()-start).count()/2;
        say(format("PASS {} RSSI • {} timing {:.1f} ms • {} span {:.2f} dB",probe.device,
            ms>min(interval,250ms).count()*1.5?"WARNING":"PASS",ms,high-low>6?"WARNING":"PASS",high-low));
    }
    // Older live profiles did not require a known-clear environment.
    const string profileKey=(live?format("clear-v2/{}/{}/",cfg.distance_mm,cfg.interval_ms):"")+probe.key();
    auto base=replay?optional<Baseline>{}:db.profile(profileKey);
    if(live&&!base&&!r.calibrate&&!r.doctor)
        throw PublicError("Start blocked • calibrate with a clear, still Wi-Fi link first.");
    say(base?"PASS calibration":"WARNING Uncalibrated • estimation off");
    if(r.doctor||stop) return;
    if(r.calibrate) {base.reset();r.count=20;say("Calibration • keep environment still for 20 readings");}
    else if(live){
        Readiness gate;
        auto deadline=Clock::now()+30s;
        while(!stop){
            if(Clock::now()>=deadline)
                throw PublicError("Start blocked • no stable baseline match within 30 seconds. Check the link and retry.");
            auto s=sample();
            if(s.key()!=probe.key()||continuity.update(s,link)!=Continuity::same)
                throw PublicError("Start blocked • Wi-Fi link changed. Check the connection and recalibrate.");
            if(gate.check(s,link,*base,cfg.threshold)) break;
            notify(gate.reason.empty()?format("Waiting • clear-link check {}/{}",gate.count,Readiness::required)
                                       :"Waiting • "+gate.reason);
            auto until=Clock::now()+1s;
            while(!stop&&Clock::now()<until){
                this_thread::sleep_until(min(until,Clock::now()+100ms));
                protect::require(db,protect::Capability::Wifi);
            }
        }
        if(stop) return;
        if(!db.allowed()||!db.profile(profileKey))
            throw PublicError("Start blocked • check authorization and calibration.");
        say("PASS stable Wi-Fi • matches clear-link reference");
    }
    struct SessionLock {
        fs::path path;
        int fd=-1;
        ~SessionLock(){
            if(fd>=0){unlink(path.c_str());close(fd);}
        }
    } session;
    string id;
    if(!replay&&!r.calibrate){
        id=db.sql("INSERT INTO sessions(utc,mode,origin) VALUES(?,?,?) RETURNING id",{now(),r.mode,probe.origin})[0][0];
        session.path=home()/("session-"+id+".lock");
        session.fd=open(session.path.c_str(),O_RDWR|O_NOFOLLOW|O_CREAT|O_EXLOCK|O_NONBLOCK,0600);
        if(session.fd<0){
            db.sql("DELETE FROM sessions WHERE id=?",{id});
            throw PublicError("Cannot protect active session from retention cleanup");
        }
        say("Session "+id+(cfg.record?" • recording":" • sample storage off"));
    }
    auto start=Clock::now(),next=start;
    Filter filter;
    string eventId;
    Frame frame;
    long long firstMs=0;
    for(size_t i=0;!stop&&(!r.count||i<size_t(r.count));i++){
        if(replay){
            if(i>=r.replay.size()) break;
            next=start+chrono::milliseconds(r.replay[i].ms-r.replay.front().ms);
        }
        while(!stop&&Clock::now()<next){
            this_thread::sleep_until(min(next,Clock::now()+250ms));
            if(live&&!db.allowed()) throw PublicError("Authorization revoked");
        }
        if(stop) break;
        Sample s=replay?r.replay[i]:sample();
        if(!replay){
            auto t=Clock::now();
            s.ms=chrono::duration_cast<chrono::milliseconds>(t-start).count();
            next+=interval;
            if(next<=t+interval/2) next=t+interval;
            auto current=base?db.profile(profileKey):optional<Baseline>{};
            if(base&&(!current||current->mean!=base->mean||current->sd!=base->sd)){
                if(live) throw PublicError("Monitoring stopped • calibration expired. Recalibrate.");
                base.reset();
                say("WARNING Calibration expired");
            }
            if(live){
                if(continuity.update(s,link)!=Continuity::same||link.path!="Available"||link.gateway!="Configured"){
                    db.sql("DELETE FROM profiles WHERE key=?",{profileKey});
                    throw PublicError("Wi-Fi connection changed or lost • stopped. Recalibrate before restarting.");
                }
                if(r.calibrate){
                    auto problem=linkProblem(s,link);
                    if(!problem.empty()) throw PublicError("Calibration blocked • "+problem);
                }
            }
        }
        if(!i)firstMs=s.ms;
        frame=filter.push(s,base,cfg.threshold);
        frame.replay=replay;
        if(!id.empty()&&(cfg.record||frame.newEvent||!eventId.empty())) protect::transaction(db,[&]{
            if(live) protect::require(db,protect::Capability::Wifi);
            if(cfg.record){
                if(!config().record) throw PublicError("Recording disabled. Restart without recording.");
                if(i>=500000) throw PublicError("Recording limit reached. Start a new session.");
                record(db,id,frame);
            }
            if(frame.newEvent&&!id.empty()){
                eventId=db.sql("INSERT INTO events(session,utc,state,score,duration_ms) VALUES(?,?,?,?,0) RETURNING rowid",
                    {id,s.utc,frame.state,to_string(*frame.score)})[0][0];
            }else if(!eventId.empty()&&(frame.activeEvent||frame.endedEvent)){
                db.sql("UPDATE events SET duration_ms=?,ended_utc=NULLIF(?,'') WHERE rowid=? AND session=?",
                    {to_string(frame.duration),frame.endedEvent?s.utc:"",eventId,id});
                if(frame.endedEvent)eventId.clear();
            }
        });
        emitFrame(frame);
    }
    if(stop) return;
    if(r.calibrate){
        if(frame.windowSize!=20||frame.hz<=0||!std::isfinite(frame.hz))
            throw PublicError("Incomplete calibration window");
        if(frame.sd>3) throw PublicError("Unstable baseline (SD > 3 dB). Retry.");
        db.sql("BEGIN IMMEDIATE");
        try{
            if(live&&!db.allowed())throw PublicError("Authorization revoked");
            db.sql("INSERT OR REPLACE INTO profiles VALUES(?,?,?,?)",
                   {profileKey,now(),to_string(frame.mean),to_string(frame.sd)});
            db.sql("INSERT OR REPLACE INTO calibration_details VALUES(?,?,?,?,20)",
                   {profileKey,to_string(frame.variance),to_string(frame.hz),to_string(frame.sample.ms-firstMs)});
            db.sql("COMMIT");
        }catch(...){db.sql("ROLLBACK");throw;}
        say(format("Baseline saved • {:.2f} dBm, SD {:.2f} dB",frame.mean,frame.sd));
    }
}
}
