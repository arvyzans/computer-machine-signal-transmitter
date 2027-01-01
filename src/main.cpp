#include "core.hpp"
#include "network.hpp"
#include <csignal>
#include <mach-o/dyld.h>
#include <unistd.h>
#include <sys/stat.h>
#include "terminal.hpp"
#include "records.hpp"
using namespace cm;
using namespace std;
static atomic_bool stopped;
static_assert(atomic_bool::is_always_lock_free);
struct InterruptScope {
    using Handler=void(*)(int);
    Handler previous;
    InterruptScope(){
        stopped=false;
        previous=signal(SIGINT,[](int){stopped=true;});
        if(previous==SIG_ERR) throw PublicError("Cannot install interrupt handler");
    }
    ~InterruptScope(){signal(SIGINT,previous);}
};
static const string help=string("CM Signal Transmitter ")+cm::version+R"(  |  Local RSSI research
cmst authorize [grant|revoke]   Read Wi-Fi status, channel, noise and RSSI
cmst gui                         Open the companion CMST.app
cmst status | hardware | logs | history | sessions | version
cmst doctor | calibrate | monitor  [--simulation] [--count N]
cmst doctor --feasibility       Check the authorized Wi-Fi link without recording
cmst devices | topology         Local Mac and reported Wi-Fi route only
cmst traffic [--count N]        Local interface rates with one-time consent
cmst replay FILE [--count N]
cmst inspect FILE | import FILE | export SESSION FILE
cmst config [interval_ms|window_seconds|threshold|record_samples|retention_days|distance_mm VALUE]
Developed by arvyzans
Copyright (C) 2027 Computer Machine Open Source and CMST contributors.
GNU GPL version 3 only. Redistribution permitted under LICENSE. No warranty.
The dashboard monitor uses A to acknowledge warnings and Q to stop.
Live monitoring requires a clear-link calibration and six stable readings. Signal anomalies cannot identify people.
)";
static string prompt(string s){
    cout<<s<<flush;
    string line;
    if(!getline(cin,line)||line.size()>4096||line.find_first_of("\r\n\033\0",0,4)!=string::npos)
        throw PublicError("Invalid input");
    return line;
}
static int command(vector<string> args,bool interactive=false){
    string cmd=args.at(0);
    const auto n=args.size();
    for(auto& arg:args)
        if(arg.empty()||arg.size()>4096||any_of(arg.begin(),arg.end(),[](unsigned char c){return c<32||c==127;}))
            throw PublicError("Invalid argument");
    if(cmd=="export"){
        if(n!=3||args[1].find_first_not_of("0123456789")!=string::npos||args[1].front()=='0'
           ||args[1].size()>19||(args[1].size()==19&&args[1]>"9223372036854775807"))
            throw PublicError("Expected a positive session ID and file path");
    }else if(cmd=="inspect"||cmd=="import"||cmd=="replay"){
        if(n<2||(cmd!="replay"&&n!=2)) throw PublicError("Expected a file path");
    }else if(cmd=="authorize"){
        if(n>2) throw PublicError("Expected grant or revoke");
    }else if(cmd!="traffic"&&cmd!="config"&&cmd!="doctor"&&cmd!="monitor"&&cmd!="calibrate"&&n!=1)
        throw PublicError("Unexpected arguments");
    if(cmd=="gui"){
        char binary[PATH_MAX];
        uint32_t capacity=sizeof binary;
        if(_NSGetExecutablePath(binary,&capacity)==0){
            auto path=fs::canonical(binary).parent_path()/"CMST.app/Contents/MacOS/CMST";
            execl(path.c_str(),path.c_str(),static_cast<char*>(nullptr));
        }
        throw PublicError("Companion CMST.app unavailable. Build with CMST_GUI enabled.");
    }
    if(cmd=="version"){cout<<"CMST "<<cm::version<<"\n";return 0;}
    if(cmd=="help"||cmd=="--help"){cout<<help;return 0;}
    if(cmd=="config"){
        if(args.size()==3) configure(args[1],args[2]);
        else if(args.size()!=1) throw PublicError(help);
        cout<<config().dump();return 0;
    }
    if(cmd=="devices"||cmd=="topology"){
        cout<<inspectLocal().describe()<<endl;
        return 0;
    }
    if(cmd=="traffic"){
        int count=1;
        if(n!=1){
            if(n!=3||args[1]!="--count"||args[2].size()>5||args[2].find_first_not_of("0123456789")!=string::npos)
                throw PublicError("Expected --count 1 to 86400");
            count=stoi(args[2]);
            if(count<1||count>86400) throw PublicError("Expected --count 1 to 86400");
        }
        auto consent=prompt(format("Allow {} local Wi-Fi byte counter reads? Type allow: ",count+1))=="allow";
        InterruptScope interrupts;
        monitorTraffic(consent,false,count,stopped,[](Traffic t){
            if(!t.valid){cout<<"Counter discontinuity • rate unavailable"<<endl;return;}
            cout<<format("{} • Mac Wi-Fi only • {:.3f} s • down {:.1f} bit/s • up {:.1f} bit/s • RX {} B • TX {} B",
                t.utc,t.rate.seconds,t.rate.downBps,t.rate.upBps,t.received,t.sent)<<endl;
        });
        return 0;
    }
    if(cmd=="doctor"&&n==2&&args[1]=="--feasibility"){
        InterruptScope interrupts;
        feasibility([](string line){cout<<line<<endl;},&stopped);
        return 0;
    }
    Store db(cmd=="authorize"?Store::Access::Authorization:Store::Access::Normal);
    if(cmd=="status"||cmd=="hardware"){
        cout<<machine()<<" • "<<(db.allowed()?"Authorized":"Restricted")<<" • CSI unavailable\n";
        cout<<"Radio session: "<<(radioBusy()?"busy":"idle")<<" • run doctor to verify RSSI.\n";
    }else if(cmd=="authorize"){
        cout<<"Allow CMST to read Wi-Fi interface status, local Wi-Fi IP, network path, gateway IP and configuration, radio mode, transmit rate, channel, noise and signal strength. macOS restrictions still apply.\n";
        auto choice=args.size()==2?args[1]:prompt("Type grant or revoke: ");
        if(choice!="grant"&&choice!="revoke") throw PublicError("Authorization unchanged");
        if(choice=="grant") (void)config();
        db.authorize(choice=="grant");cout<<(db.allowed()?"Authorized":"Restricted")<<"\n";
    }else if(cmd=="logs"||cmd=="history"||cmd=="sessions") cout<<db.report(cmd);
    else if(cmd=="inspect"||cmd=="import"){
        auto a=readFile(args.at(1));
        cout<<"Validated replay • "<<a.front().origin<<" • "<<a.size()<<" RSSI rows • "<<a.front().utc<<" to "<<a.back().utc<<"\n";
        if(cmd=="import") cout<<"Session "<<db.save(a)<<"\n";
    }else if(cmd=="export") writeFile(args.at(2),db.load(args.at(1)));
    else if(cmd=="doctor"||cmd=="monitor"||cmd=="calibrate"||cmd=="replay"){
        Run r;
        r.doctor=cmd=="doctor";r.calibrate=cmd=="calibrate";
        if(cmd=="replay"){r.mode="replay";r.replay=readFile(args.at(1));}
        for(size_t i=r.mode=="replay"?2:1;i<args.size();++i){
            if(args[i]=="--simulation"&&r.mode=="live") r.mode="simulation";
            else if(args[i]=="--count"&&!r.count&&i+1<args.size()){
                if(args[i+1].find_first_not_of("0123456789")!=string::npos) throw PublicError("Expected positive count");
                auto value=args.at(++i);
                size_t used=0;
                r.count=stoi(value,&used);
                if(r.count<=0||used!=value.size()) throw PublicError("Expected positive count");
            }else throw PublicError(help);
        }
        if(r.calibrate&&r.mode=="live"&&prompt("Confirm the path between the Mac and router is clear and the room is still. Type ready to calibrate: ")!="ready") return 1;
        if(interactive&&cmd=="monitor"){
            monitorView(r);
            return 0;
        }
        InterruptScope interrupts;
        {
            run(r,stopped,[](string s){cout<<s<<endl;},[&](Frame f){
                if(f.newEvent){
                    bell();
                    if(isatty(STDERR_FILENO)) cerr<<"\033[1;37;41m";
                    cerr<<warning(f);
                    if(isatty(STDERR_FILENO)) cerr<<"\033[0m";
                    cerr<<" • Cause unknown"<<endl;
                }
                cout<<r.mode<<(r.mode=="replay"?" / "+f.sample.origin:"")<<" • "<<stats(f)<<endl;});
        }
    }else throw PublicError(help);
    return 0;
}
// Keep command prompts inside the dashboard's alternate terminal buffer.
struct TaskScreen {
    bool active=isatty(STDOUT_FILENO);
    explicit TaskScreen(const string& name){
        if(active) cout<<"\033[?1049h\033[2J\033[H\033[1;36m CMST  /  "<<name<<"\033[0m\n\n"<<flush;
    }
    ~TaskScreen(){if(active)cout<<"\033[?1049l"<<flush;}
};
static int dashboard(){
    vector<string> items;
    for(auto& a:ui::actions) items.push_back(a.name);
    int index=0;
    while(cin){
        using namespace ftxui;
        const ui::Overview overview;
        auto screen=ScreenInteractive::Fullscreen();
        MenuOption options;
        bool selected=false;
        options.on_enter=[&]{selected=true;screen.Exit();};
        options.entries_option.transform=[](const EntryState& e){
            return ui::actionRow(e,Terminal::Size().dimx);
        };
        auto menu=Menu(&items,&index,options);
        auto view=Renderer(menu,[&]{return ui::dashboard(overview,menu->Render(),index,Terminal::Size());});
        bool leadingOne=false;
        auto controls=CatchEvent(view,[&](Event e){
            if(e.is_character()&&e.character().size()==1&&e.character()[0]>='0'&&e.character()[0]<='9'){
                int number=e.character()[0]-'0';
                if(leadingOne&&10+number<=int(items.size()))number+=10;
                leadingOne=number==1;
                if(number>0&&number<=int(items.size()))index=number-1;
                return true;
            }
            if(!e.is_mouse()&&e!=Event::Custom)leadingOne=false;
            if(e==Event::ArrowLeft||e==Event::ArrowRight){
                int count=int(items.size());
                index=(index+count+(e==Event::ArrowRight?1:-1))%count;
                return true;
            }
            for(auto [key,target]:{std::pair{"m","monitor"},{"h","history"},{"c","config"}}){
                if(e==Event::Character(key)){
                    index=int(find(items.begin(),items.end(),target)-items.begin());
                    selected=true;screen.Exit();return true;
                }
            }
            if(e!=Event::Character('q')&&e!=Event::Character('Q')&&e!=Event::Escape)return false;
            screen.Exit();
            return true;
        });
        screen.Loop(controls);
        if(!selected)return 0;
        string cmd=items[index];
        if(cmd=="exit") return 0;
        vector<string> a{cmd};
        if(cmd=="calibrate simulation") a={"calibrate","--simulation"};
        if(cmd=="simulation") a={"monitor","--simulation"};
        if(a[0]=="monitor"){
            command(a,true);
            continue;
        }
        if(cmd=="sessions"||cmd=="history"||cmd=="logs"){
            ui::records(cmd);
            continue;
        }
        TaskScreen task(cmd);
        if(cmd=="export") a.push_back(prompt("Session ID: "));
        if(cmd=="import"||cmd=="export"||cmd=="replay") a.push_back(prompt("File path: "));
        if(cmd=="config"){
            cout<<config().dump();
            string key=prompt("Setting (blank to return): ");
            if(key.empty()) continue;
            a={cmd,key,prompt("New value: ")};
        }
        try{command(a,true);}catch(exception& e){cerr<<safeError(e)<<endl;}
        prompt("Return to dashboard [Enter] ");
    }
    return 0;
}
int main(int argc,char** argv){
    umask(0077);
    try{return argc==1?dashboard():command({argv+1,argv+argc});}
    catch(exception& e){cerr<<"CMST: "<<safeError(e)<<'\n';return 1;}
}
