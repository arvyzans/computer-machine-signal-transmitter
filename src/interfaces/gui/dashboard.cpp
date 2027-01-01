#include "plot.hpp"
#include "registry.hpp"
#include <QtWidgets>
#include <thread>
#include <sys/stat.h>
#include <unistd.h>

using namespace cm;
using namespace cm::desktop;

class Table : public QTableWidget {
public:
    Table(QString title,QStringList names):QTableWidget(names.size(),2){
        setHorizontalHeaderLabels({title,"VALUE"});
        horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
        horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        verticalHeader()->hide();verticalHeader()->setDefaultSectionSize(28);
        setEditTriggers(NoEditTriggers);setShowGrid(false);setAlternatingRowColors(true);
        for(int i=0;i<names.size();++i){
            setItem(i,0,new QTableWidgetItem(names[i]));
            setItem(i,1,new QTableWidgetItem("N/A"));
            item(i,1)->setForeground(cyan);
        }
    }
    void fill(QStringList fields){
        for(int i=0;i<fields.size()&&i<rowCount();++i){
            item(i,1)->setText(fields[i]);item(i,1)->setToolTip(fields[i]);
        }
    }
};

class Dashboard : public QMainWindow {
    Table *signalTable=new Table("SIGNAL",{"RSSI","EMA","Mean","Median","Variance","Read rate","CSI"});
    Table *events=new Table("DISTURBANCE",{"State","Score","Events","Duration","Baseline","Cause","Confidence"});
    Table *wireless=new Table("WI-FI LINK",{"Interface","Channel","Band","Local IP","Gateway","Path","Clients"});
    QLabel *trafficSummary=new QLabel,*info=new QLabel,*notice=new QLabel("Select a source to begin."),*position=new QLabel;
    QComboBox *mode=new QComboBox,*input=new QComboBox;
    QSlider *timeline=new QSlider(Qt::Horizontal);
    QPushButton *startButton=nullptr,*pauseButton=nullptr,*grantButton=nullptr;
    QVBoxLayout *sidebar=nullptr;
    std::thread worker;
    std::atomic_bool stop{false};
    bool busy=false,paused=false,granted=false;
    QStringList diagnostic;
    std::atomic_int queued{0};
    using Action=std::function<void()>;
    void safe(Action action){
        try{action();}catch(const std::exception& e){notice->setText(qs(safeError(e)));}
    }
    void post(Action action){
        QMetaObject::invokeMethod(this,[this,action]{safe(action);},Qt::QueuedConnection);
    }
    void postReading(Action action){
        while(!stop&&queued>=128)std::this_thread::sleep_for(10ms);
        if(stop)return;
        ++queued;
        post([this,action]{--queued;action();});
    }
    QPushButton* button(QBoxLayout* layout,QString label,Action action){
        auto b=new QPushButton(label);layout->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,action]{safe(action);});
        return b;
    }
    void menuItem(QMenu* m,QString title,Action action){
        connect(m->addAction(title),&QAction::triggered,this,[this,action]{safe(action);});
    }
    bool confirm(QString text){
        return QMessageBox::question(this,"CMST · Confirm",text,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
    }
    void report(QString title,QString text){
        auto dlg=new QDialog(this);
        dlg->setWindowTitle(title);dlg->setAttribute(Qt::WA_DeleteOnClose);
        auto layout=new QVBoxLayout(dlg);
        auto body=new QPlainTextEdit(text);body->setReadOnly(true);layout->addWidget(body);
        dlg->resize(780,440);dlg->show();
    }
    void status(){
        granted=Store(Store::Access::Authorization).allowed();
        QString recording;
        try{recording=config().record?"on":"off";}
        catch(const PublicError&){recording="unknown (invalid config.toml)";}
        info->setText("CMST     /     "+qs(cm::version)+"\n\n"+qs(machine())+"\n"+(granted?"Wi-Fi authorized":"Restricted")+
            "\nRaw recording "+recording+"\nCSI unavailable");
        grantButton->setText(granted?"Revoke Wi-Fi access":"Authorize Wi-Fi");
        statusBar()->showMessage(QString("LOCAL ONLY    /    ")+(granted?"AUTHORIZED":"RESTRICTED")+"    /    "+plot->source);
    }
    void idle(){
        if(busy)throw PublicError("Stop the active task first.");
    }
    void launch(Action work){
        idle();
        if(worker.joinable())worker.join();
        stop=false;busy=true;
        startButton->setEnabled(false);input->setEnabled(false);
        try{worker=std::thread([this,work]{
            QString error;
            try{work();}catch(const std::exception& e){error=qs(safeError(e));}
            post([this,error]{
                busy=false;startButton->setEnabled(true);input->setEnabled(true);
                if(!error.isEmpty())notice->setText(error);
                else if(stop)notice->setText("Stopped · displayed data retained for inspection");
                status();refresh();
            });
        });}catch(...){
            busy=false;startButton->setEnabled(true);input->setEnabled(true);
            throw;
        }
    }
    void reset(QString label,int view){
        idle();
        plot->source=label;plot->readings.clear();plot->traffic.clear();
        plot->cursor=-1;paused=false;pauseButton->setText("Freeze view");
        mode->setCurrentIndex(view);plot->mode=view;
        notice->setText(label);refresh();status();
    }
    void add(Reading row){
        plot->readings.push_back(std::move(row));
        if(plot->readings.size()>3600){
            plot->readings.pop_front();
            if(plot->cursor>0)--plot->cursor;
        }
    }
    void freeze(int i){
        paused=i>=0;plot->cursor=i;
        pauseButton->setText(paused?"Follow latest":"Freeze view");
        refresh();
    }
    void refresh(){
        if(paused&&plot->cursor<0&&plot->sizeOfData())plot->cursor=0;
        int end=plot->endIndex();
        QSignalBlocker block(timeline);
        timeline->setRange(0,std::max(0,plot->sizeOfData()-1));timeline->setValue(std::max(0,end));
        position->setText(QString("%1 / %2").arg(end+1).arg(plot->sizeOfData()));
        plot->update();
        trafficSummary->setVisible(plot->mode==TrafficView&&end>=0);
        if(end<0||plot->mode==TrafficView){
            QStringList empty;
            for(int i=0;i<7;++i)empty<<"N/A";
            signalTable->fill(empty);events->fill(empty);wireless->fill(empty);
            if(end>=0){
                const auto& t=plot->traffic[end];
                wireless->fill({"Local Mac","N/A","N/A","N/A","N/A","Interface only","N/A"});
                trafficSummary->setText(t.valid?QString("↓ %1 Mbit/s   ↑ %2 Mbit/s    ·    RX %3 B    TX %4 B    ·    %5")
                    .arg(number(t.rate.downBps/1e6,4),number(t.rate.upBps/1e6,4)).arg(t.received).arg(t.sent).arg(qs(t.utc)):
                    "Counter discontinuity · interval skipped");
            }
            return;
        }
        auto& row=plot->readings[end];auto& f=row.frame;auto& s=f.sample;auto& link=row.link;
        auto measure=[&](double v){return s.dbm?number(v):"N/A";};
        signalTable->fill({value(s.dbm," dBm"),measure(f.ema),measure(f.mean),measure(f.median),measure(f.variance),
                           f.hz?number(f.hz)+" Hz":"N/A","Unsupported"});
        events->fill({qs(f.state),value(f.score),QString::number(f.events),f.events?number(f.duration/1000.,3)+" s":"N/A",
                      value(f.base," dBm"),"Unknown","N/A"});
        wireless->fill({s.device.empty()?"N/A":qs(s.device),s.channel?QString::number(s.channel):"N/A",
                        s.band.empty()?"N/A":qs(s.band),qs(link.localIP),qs(link.gatewayIP),qs(link.path),"N/A"});
        position->setText(qs(s.utc)+"   ·   "+position->text());
    }
    void measure(bool calibration=false){
        idle();
        if(input->currentIndex()==2){openFile(false);return;}
        Run r;r.mode=input->currentIndex()==1?"simulation":"live";r.calibrate=calibration;
        if(r.mode=="live"&&!Store().allowed())throw PublicError("Authorize Wi-Fi before live measurement.");
        if(calibration&&r.mode=="live"&&!confirm("Confirm the room is still and the path to the access point is clear. Save a new baseline?"))return;
        reset((r.mode=="live"?QString("Live Wi-Fi"):QString("Simulation"))+(calibration?" · calibration":""),Signal);
        launch([this,r]{
            Link latest;
            run(r,stop,[this](string text){post([this,text]{notice->setText(qs(text));});},
                [this,&latest](Frame f){
                    postReading([this,row=Reading{f,latest}]{add(row);if(row.frame.newEvent)
                        notice->setText("Signal anomaly · "+qs(row.frame.sample.utc)+" · cause unknown");});
                },[&](const Sample&,const Link& link){latest=link;});
            if(!stop&&!r.calibrate)post([this]{notice->setText("Session complete");});
        });
    }
    void authorize(){
        Store access(Store::Access::Authorization);
        if(access.allowed()){
            stop=true;access.authorize(false);
            notice->setText("Access revoked. Active acquisition stopping.");
        }else if(confirm("Allow local Wi-Fi status, signal, noise, channel, link rate, local IP and gateway information? Traffic has a separate prompt.")){
            (void)config();
            access.authorize(true);
        }
        status();
    }
    void showDiagnostic(){
        if(diagnostic.empty())return;
        auto dialog=new QDialog(this);
        dialog->setWindowTitle("System Doctor · read-only checks");
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        auto layout=new QVBoxLayout(dialog);
        auto table=new QTableWidget(diagnostic.size(),2);
        table->setHorizontalHeaderLabels({"RESULT","OBSERVATION"});table->verticalHeader()->hide();
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);table->horizontalHeader()->setStretchLastSection(true);
        table->setColumnWidth(0,155);table->setAlternatingRowColors(true);
        for(int i=0;i<diagnostic.size();++i){
            QString code=diagnostic[i].section(' ',0,0);
            auto cell=new QTableWidgetItem(code);
            cell->setForeground(code=="PASS"?mint:code=="FAIL"?QColor("#ff786d"):code=="WARNING"?amber:muted);
            table->setItem(i,0,cell);table->setItem(i,1,new QTableWidgetItem(diagnostic[i].mid(code.size()+1)));
        }
        layout->addWidget(table);dialog->resize(875,540);dialog->show();table->resizeRowsToContents();
    }
    void diagnostics(){
        idle();diagnostic.clear();notice->setText("Running read-only diagnostics…");
        launch([this]{
            QStringList lines;
            try{feasibility([&](string line){lines<<qs(line);},&stop);}
            catch(const std::exception& e){lines<<qs(safeError(e));}
            post([this,lines]{diagnostic=lines;notice->setText(lines.last());showDiagnostic();});
        });
    }
    void inspect(){
        reset("Local route snapshot",Topology);
        launch([this]{
            auto o=inspectLocal();
            Frame f;f.sample=o.sample;f.state="Snapshot";
            post([this,o,f]{add({f,o.link});notice->setText("Gateway ≠ verified access point");report("Connection inspector",qs(o.describe()));});
        });
    }
    void rates(){
        idle();
        if(!Store().allowed())throw PublicError("Authorize Wi-Fi first.");
        if(!confirm("Read local Mac Wi-Fi byte counters every second until Stop or one hour? No packet capture or WAN statistics."))return;
        bool record=confirm("Save local rates and byte totals to SQLite? Choose No for memory only.");
        reset("Local Mac Wi-Fi · interface only",TrafficView);
        launch([this,record]{
            monitorTraffic(true,record,3600,stop,[this](Traffic point){postReading([this,point]{plot->traffic.push_back(point);});});
        });
    }
    void trafficArchive(){
        reset("Last recorded Mac interface series",TrafficView);
        launch([this]{
            Store db;auto points=trafficHistory(db);
            post([this,points=std::move(points)]{plot->traffic.assign(points.begin(),points.end());
                if(points.empty())notice->setText("No recorded interface rates");});
        });
    }
    using Reader=std::function<void(const SampleVisitor&)>;
    void preview(QString label,Reader read,bool save=false){
        Filter filter;
        auto rows=std::make_shared<std::deque<Reading>>();
        vector<Sample> imported;
        string first,origin;
        size_t count=0;
        read([&](const Sample& sample){
            if(stop)return false;
            if(!count++){first=sample.utc;origin=sample.origin;}
            if(save)imported.push_back(sample);
            rows->push_back({filter.push(sample,{},3),{}});
            if(rows->size()>3600)rows->pop_front();
            return true;
        });
        if(stop||rows->empty())return;
        if(save)Store().save(imported);
        label+=" · "+qs(origin);
        auto summary=QString("%1 readings  ·  %2 to %3  ·  last %4 shown").arg(count)
            .arg(qs(first),qs(rows->back().frame.sample.utc)).arg(rows->size());
        post([this,rows,label,summary]{plot->source=label;plot->readings.swap(*rows);notice->setText(summary);});
    }
    void loadDataset(QString file,bool save){
        reset("Reading file",Signal);
        launch([this,file,save]{
            preview(save?"Imported":"File preview",[&](const SampleVisitor& visit){
                visitFile(file.toStdString(),visit);
            },save);
        });
    }
    void topologyFile(){
        idle();
        auto path=QFileDialog::getOpenFileName(this,"Open authorized topology observations",{},"Topology (*.json)");
        if(path.isEmpty())return;
        launch([this,path]{
            QFile file(path);
            if(QFileInfo(file).isSymLink()||!QFileInfo(file).isFile()||!file.open(QIODevice::ReadOnly)||file.size()>4*1024*1024)
                throw PublicError("Choose a regular topology file up to 4 MiB");
            auto data=readSnapshots(file.read(4*1024*1024+1));
            if(stop)return;
            post([this,data]{
                auto registry=new Registry(this,data);
                registry->setAttribute(Qt::WA_DeleteOnClose);registry->show();
            });
        });
    }
    void compareFiles(){
        idle();
        auto paths=QFileDialog::getOpenFileNames(this,"Select two datasets",{},"CMST data (*.csv *.json)");
        if(paths.isEmpty())return;
        if(paths.size()!=2)throw PublicError("Select exactly two files");
        launch([this,paths]{
            QString summary;
            for(auto& path:paths){
                double mean=0,m2=0;
                int n=0,total=0;
                string origin;
                visitFile(path.toStdString(),[&](const Sample& sample){
                    origin=sample.origin;
                    ++total;
                    if(sample.dbm){
                        double diff=*sample.dbm-mean;
                        mean+=diff/++n;
                        m2+=diff*(*sample.dbm-mean);
                    }
                    return !stop;
                });
                if(stop)return;
                summary+=QFileInfo(path).fileName()+" · "+qs(origin)+"\n";
                summary+=QString("%1 valid readings of %2\n").arg(n).arg(total);
                if(n)summary+="Mean "+number(mean)+" dBm   ·   Population SD "+number(std::sqrt(m2/n))+" dB\n";
                summary+="\n";
            }
            post([this,summary]{report("Dataset comparison",summary+"Whole-file statistics. No time alignment or causality inferred.");});
        });
    }
    void replayFile(){
        idle();
        auto path=QFileDialog::getOpenFileName(this,"Replay at recorded speed",{},"CMST data (*.csv *.json)");
        if(path.isEmpty())return;
        reset("Replay",Signal);
        launch([this,path]{
            Run r;r.mode="replay";r.replay=readFile(path.toStdString());
            if(stop)return;
            auto source=qs(r.replay.front().origin);
            post([this,source]{plot->source="Replay · "+source;});
            run(std::move(r),stop,[](string){},[this](Frame f){
                postReading([this,f]{add({f,{}});});
            });
            post([this]{notice->setText("Replay finished · no live measurements");});
        });
    }
    void inspectEvents(){
        QString text="Anomalies in this buffer · "+plot->source+"\n";
        for(auto& row:plot->readings){
            const auto& f=row.frame;
            if(f.newEvent)text+="\n"+qs(f.sample.utc)+"   "+value(f.sample.dbm," dBm")+"   Score "+value(f.score);
            if(f.endedEvent)text+="   duration "+number(f.duration/1000.,3)+" s";
        }
        report("Event inspector",text+"\n\nCause and location unknown. A missing recovery leaves duration open.");
    }
    void openFile(bool save){
        idle();
        auto file=QFileDialog::getOpenFileName(this,"Inspect measurements",{},"CMST data (*.csv *.json)");
        if(file.isEmpty())return;
        if(save&&!confirm("Validate and save this file as a new local session?"))return;
        loadDataset(file,save);
    }
    void session(bool erase){
        idle();bool ok=false;
        auto id=QInputDialog::getInt(this,"Local history","Session ID",1,1,INT_MAX,1,&ok);
        if(!ok)return;
        if(erase){
            if(confirm(QString("Delete session %1, its readings and events? Backups are separate.").arg(id))){
                Store db;deleteSession(db,std::to_string(id));reset("Session deleted",Signal);
            }
            return;
        }
        reset("Recorded session",Signal);
        launch([this,id]{
            Store db;
            preview(QString("History · session %1").arg(id),[&](const SampleVisitor& visit){
                db.visitSession(std::to_string(id),visit);
            });
        });
    }
    void settings(){
        auto cfg=config();
        QDialog dlg(this);dlg.setWindowTitle("Settings · next session");
        auto form=new QFormLayout(&dlg);
        auto interval=new QSpinBox;interval->setRange(100,10000);interval->setValue(cfg.interval_ms);
        auto threshold=new QDoubleSpinBox;threshold->setRange(1,100);threshold->setValue(cfg.threshold);
        auto days=new QSpinBox;days->setRange(1,3650);days->setValue(cfg.retention_days);
        auto record=new QCheckBox("Save raw measurements");record->setChecked(cfg.record);
        form->addRow("Polling interval (ms)",interval);form->addRow("Anomaly threshold",threshold);
        form->addRow("Retention (days)",days);form->addRow(record);
        auto box=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        connect(box,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);connect(box,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        form->addRow(box);
        if(dlg.exec()!=QDialog::Accepted)return;
        if(days->value()<cfg.retention_days&&!confirm("Shorter retention may permanently remove older records at the next database open. Continue?"))return;
        configure("interval_ms",std::to_string(interval->value()));configure("threshold",std::to_string(threshold->value()));
        configure("retention_days",std::to_string(days->value()));configure("record_samples",record->isChecked()?"true":"false");status();
    }
    QByteArray exportBytes(QString ext){
        QByteArray bytes;
        QBuffer buffer(&bytes);buffer.open(QIODevice::WriteOnly);
        if(ext=="svg"){
            QSvgGenerator svg;svg.setOutputDevice(&buffer);svg.setSize(plot->size());svg.setViewBox(plot->rect());
            QPainter painter(&svg);plot->render(&painter);painter.end();
        }else if(ext=="png"){
            if(!plot->grab().save(&buffer,"PNG"))throw PublicError("PNG encoding failed");
        }else if(plot->mode==Topology){
            if(plot->endIndex()<0||ext!="json")throw PublicError("Choose JSON for topology data");
            auto& row=plot->readings[plot->endIndex()];
            Observation obs{row.frame.sample,row.link};
            bool simulated=plot->source.startsWith("Simulation");
            QJsonArray devices,links;
            QJsonObject mac{{"id","source"},{"kind",obs.sample.origin=="live"||simulated?"mac":"unknown"}};
            if(obs.routed()&&obs.link.localIP!="N/A"&&obs.link.localIP.find('%')==string::npos)
                mac[obs.link.localIP.find(':')==string::npos?"ipv4":"ipv6"]=qs(obs.link.localIP);
            devices.append(mac);
            if(!plot->localOnly&&(obs.routed()||simulated)){
                QJsonObject peer{{"id","peer"},{"kind",simulated?"unknown":"gateway"}};
                if(obs.routed()&&obs.link.gatewayIP.find('%')==string::npos)
                    peer[obs.link.gatewayIP.find(':')==string::npos?"ipv4":"ipv6"]=qs(obs.link.gatewayIP);
                devices.append(peer);
                links.append(QJsonObject{{"from","source"},{"to","peer"},{"evidence",simulated?"simulated":"reported"}});
            }
            QJsonObject snapshot{{"source",simulated?"simulation":obs.routed()?"network.framework":"recording"},
                                 {"utc",qs(obs.sample.utc)},{"devices",devices},{"links",links}};
            bytes=QJsonDocument(QJsonObject{{"schema","cmst.topology.v1"},{"snapshots",QJsonArray{snapshot}}}).toJson();
        }else if(plot->mode==TrafficView){
            QJsonArray data;
            if(ext=="csv")bytes="utc,elapsed_s,interval_s,down_bit_s,up_bit_s,rx_bytes,tx_bytes,scope\n";
            const int end=plot->endIndex();
            for(int i=plot->firstIndex();i<=end;++i){
                const auto& t=plot->traffic[i];
                if(!t.valid)continue;
                if(ext=="csv")bytes+=QByteArray::fromStdString(std::format("{},{},{},{},{},{},{},local_mac_wifi\n",
                    t.utc,t.elapsed,t.rate.seconds,t.rate.downBps,t.rate.upBps,t.received,t.sent));
                else data.append(QJsonObject{{"utc",qs(t.utc)},{"elapsed_s",t.elapsed},{"interval_s",t.rate.seconds},
                    {"down_bit_s",t.rate.downBps},{"up_bit_s",t.rate.upBps},{"rx_bytes",QString::number(t.received)},
                    {"tx_bytes",QString::number(t.sent)}});
            }
            if(ext=="json")bytes=QJsonDocument(QJsonObject{{"scope","local_mac_wifi"},{"samples",data}}).toJson();
        }
        return bytes;
    }
    void exportView(){
        if(plot->endIndex()<0)throw PublicError("No data selected");
        QString filters=plot->mode==Topology?"Chart or graph (*.png *.svg *.json)":"Chart or data (*.png *.svg *.csv *.json)";
        auto file=QFileDialog::getSaveFileName(this,"Export visible measurements or chart",{},filters);
        if(file.isEmpty())return;
        auto ext=QFileInfo(file).suffix();
        if(!QStringList{"png","svg","json","csv"}.contains(ext))throw PublicError("Choose PNG, SVG, CSV or JSON");
        if((ext=="json"||ext=="csv")&&plot->mode!=Topology&&plot->mode!=TrafficView){
            vector<Sample> samples;
            int end=plot->endIndex();
            for(int i=plot->firstIndex();i<=end;++i)samples.push_back(plot->readings[i].frame.sample);
            writeFile(file.toStdString(),samples);
        }else{
            auto bytes=exportBytes(ext);
            exportBytesToFile(file.toStdString(),{bytes.constData(),size_t(bytes.size())});
        }
        notice->setText("Export complete");
    }
    void numerical(){
        QString text="UTC    |    Elapsed (ms)    |    RSSI (dBm)    |    EMA    |    State\n";
        for(auto& row:plot->readings){
            auto& f=row.frame;
            text+=qs(f.sample.utc)+"    "+QString::number(f.sample.ms)+"    "+value(f.sample.dbm)+"    "+
                  (f.sample.dbm?number(f.ema):"N/A")+"    "+qs(f.state)+"\n";
        }
        report("Measurement table · "+plot->source,text);
    }
public:
    Plot* plot=new Plot;
    Dashboard(){
        setWindowTitle("CM Signal Transmitter");resize(1280,820);setMinimumSize(970,650);
        setStyleSheet(R"(
          QMainWindow,QDialog,QWidget { background:#0c1420; color:#d6e4f5; font-size:13px; }
          QSplitter::handle { background:#25364a; }
          QTableWidget,QPlainTextEdit { background:#101e30; alternate-background-color:#132336; border:0; }
          QTableWidget::item { padding:4px; }
          QHeaderView::section { background:#1a2c42;color:#94bed2;font-size:11px;font-weight:600;padding:8px;border:0; }
          QComboBox,QPushButton,QSpinBox,QDoubleSpinBox { background:#17283c; border:1px solid #29425e;
            padding:7px 10px; border-radius:6px; }
          QPushButton:hover { background:#25405c; border-color:#59cde5; }
          QPushButton:disabled {color:#788898;}
          #primary {background:#68e1d0;color:#0a2030;font-weight:700;}
          #system {font-size:15px;font-weight:600;color:#8ee9ea;padding:10px;}
          QStatusBar { color:#81c7d2; }
          QSlider::groove:horizontal {height:4px;background:#29425e;}
          QSlider::handle:horizontal {background:#66deef;width:12px;margin:-4px 0;border-radius:5px;}
        )");
        auto split=new QSplitter(Qt::Horizontal);setCentralWidget(split);
        auto left=new QWidget;sidebar=new QVBoxLayout(left);sidebar->setContentsMargins(14,16,14,10);
        split->addWidget(left);
        info->setObjectName("system");info->setTextFormat(Qt::PlainText);sidebar->addWidget(info);
        grantButton=button(sidebar,"Access",[this]{authorize();});
        button(sidebar,"System Doctor",[this]{diagnostics();});
        button(sidebar,"Calibrate selected source",[this]{measure(true);});
        sidebar->addSpacing(12);
        button(sidebar,"Network operator",[this]{inspect();});
        button(sidebar,"Traffic analytics",[this]{rates();});
        button(sidebar,"File manager",[this]{openFile(false);});
        button(sidebar,"Session history",[this]{report("Local sessions",qs(Store().report("sessions")));});
        button(sidebar,"System logs",[this]{report("Local diagnostics",qs(Store().report("logs")));});
        sidebar->addStretch();button(sidebar,"Settings",[this]{settings();});
        auto main=new QSplitter(Qt::Vertical);split->addWidget(main);
        auto top=new QSplitter(Qt::Horizontal);main->addWidget(top);
        top->addWidget(signalTable);top->addWidget(events);top->addWidget(wireless);
        auto bottom=new QWidget;main->addWidget(bottom);
        auto layout=new QVBoxLayout(bottom);layout->setContentsMargins(12,12,12,8);
        auto controls=new QHBoxLayout;layout->addLayout(controls);
        input->addItems({"Live Wi-Fi","Simulation","File preview"});input->setCurrentIndex(1);
        mode->addItems(views);controls->addWidget(input);controls->addWidget(mode);
        startButton=button(controls,"Start",[this]{measure();});startButton->setObjectName("primary");
        pauseButton=button(controls,"Freeze view",[this]{freeze(paused?-1:plot->endIndex());});
        button(controls,"Stop",[this]{stop=true;});
        controls->addStretch();button(controls,"−",[this]{plot->zoom(false);});
        button(controls,"+",[this]{plot->zoom(true);});button(controls,"Export",[this]{exportView();});
        layout->addWidget(plot,1);
        auto timeRow=new QHBoxLayout;layout->addLayout(timeRow);
        timeRow->addWidget(timeline,1);timeRow->addWidget(position);
        layout->addWidget(trafficSummary);trafficSummary->setTextFormat(Qt::PlainText);
        notice->setTextFormat(Qt::PlainText);notice->setWordWrap(true);layout->addWidget(notice);
        split->setSizes({280,1000});main->setSizes({270,510});top->setSizes({330,340,330});
        for(auto panel:{split,main,top}){panel->setChildrenCollapsible(false);panel->setHandleWidth(4);}
        auto files=menuBar()->addMenu("File");
        menuItem(files,"Clear calibration profiles…",[this]{
            idle();
            if(confirm("Remove all saved reference profiles? Recalibration will be required.")){
                Store().sql("DELETE FROM profiles");notice->setText("Calibration profiles removed");
            }
        });
        menuItem(files,"Open preview…",[this]{openFile(false);});
        menuItem(files,"Open topology history…",[this]{topologyFile();});
        menuItem(files,"Compare two datasets…",[this]{compareFiles();});
        menuItem(files,"Replay with recorded timing…",[this]{replayFile();});
        menuItem(files,"Import to database…",[this]{openFile(true);});
        menuItem(files,"Open session…",[this]{session(false);});
        menuItem(files,"Numerical preview",[this]{numerical();});
        menuItem(files,"Export…",[this]{exportView();});
        menuItem(files,"Delete session…",[this]{session(true);});
        auto monitoring=menuBar()->addMenu("Monitoring");
        menuItem(monitoring,"Neural Topology",[this]{mode->setCurrentIndex(Topology);});
        menuItem(monitoring,"Live Waveform",[this]{mode->setCurrentIndex(Signal);});
        menuItem(monitoring,"Connected Devices",[this]{inspect();});
        menuItem(monitoring,"Connection Inspector",[this]{inspect();});
        menuItem(monitoring,"Obstacle Visualization",[this]{mode->setCurrentIndex(Topology);notice->setText("Anomaly indicators only · no physical inference");});
        menuItem(monitoring,"Inspect buffered anomalies",[this]{inspectEvents();});
        menuItem(monitoring,"Calibration profiles",[this]{report("Calibration records",
            "UTC   Key   Mean (dBm)   SD (dB)   Variance (dB²)   Poll Hz   Span (ms)   Count\n"+qs(Store().report("calibrations")));});
        menuItem(monitoring,"Network Events",[this]{report("Signal events",qs(Store().report("history")));});
        menuItem(monitoring,"Network Statistics",[this]{numerical();});
        menuItem(monitoring,"Topology Replay",[this]{mode->setCurrentIndex(Topology);freeze(0);notice->setText("Scrub the session timeline. No historical routes are inferred.");});
        menuItem(monitoring,"Show local node only",[this]{plot->localOnly=!plot->localOnly;plot->update();});
        auto traffic=menuBar()->addMenu("Traffic");
        menuItem(traffic,"Start local counters…",[this]{rates();});
        menuItem(traffic,"Last saved timeline",[this]{trafficArchive();});
        menuItem(traffic,"Clear saved rates…",[this]{idle();if(confirm("Delete all recorded traffic intervals?")){Store().sql("DELETE FROM traffic_samples");reset("Traffic cleared",TrafficView);}});
        auto help=menuBar()->addMenu("Help");
        menuItem(help,"About CMST",[this]{report("About CMST","Developed by arvyzans\nCopyright (C) 2027 Computer Machine Open Source and CMST contributors.\nGNU GPL version 3 only. Redistribution permitted under LICENSE. No warranty.\n\nLocal measurements only. CSI, WAN and router client lists unavailable.\nSignal disturbances have unknown causes. Freeze holds the display while sampling continues.");});
        connect(mode,&QComboBox::currentIndexChanged,this,[this](int i){plot->mode=i;freeze(-1);});
        connect(timeline,&QSlider::valueChanged,this,[this](int i){freeze(i);});
        plot->seek=[this](int i){freeze(i);};
        auto timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this]{if(busy&&!paused)refresh();});
        timer->start(150);status();refresh();
    }
    ~Dashboard(){stop=true;if(worker.joinable())worker.join();}
    bool selfTest(const QString& folder){
        auto waitFor=[](auto condition){
            QElapsedTimer clock;clock.start();
            while(!condition()&&clock.elapsed()<5000){QApplication::processEvents();QThread::msleep(5);}
            return condition();
        };
        Store().authorize(true);
        std::ofstream(home()/"config.toml")<<"threshold = invalid\n";
        status();
        grantButton->click();
        if(granted||Store(Store::Access::Authorization).allowed())return false;
        fs::remove(home()/"config.toml");
        configure("interval_ms","100");
        startButton->click();
        if(!waitFor([this]{return plot->readings.size()>=4;}))return false;
        stop=true;
        if(!waitFor([this]{return !busy;}))return false;
        vector<Sample> previewSamples;
        for(auto& row:plot->readings)previewSamples.push_back(row.frame.sample);
        auto path=home()/"preview.csv";
        writeFile(path,previewSamples);
        loadDataset(qs(path.string()),false);
        if(!waitFor([this]{return !busy;})||plot->readings.size()!=previewSamples.size()||
           !plot->source.startsWith("File preview")||Store().sql("SELECT id FROM sessions").size()!=1)return false;
        reset("Simulation",Signal);
        Filter filter;
        for(int i=0;i<80;++i){
            Sample s;s.ms=i*250;s.dbm=-50+4*std::sin(i*std::numbers::pi/2);s.origin="simulation";s.utc=now();s.device="synthetic";
            add({filter.push(s,Baseline{-50,1},1),{}});
        }
        plot->traffic.push_back({now(),1,{1,1000000,300000},125000,37500,true});
        auto line=spectrum(plot->readings,0,79);
        if(line.size()!=40||std::abs(line[19].y()-4)>.01)return false;
        for(int i=0;i<views.size();i++){
            mode->setCurrentIndex(i);refresh();QApplication::processEvents();
            if(!exportBytes("png").startsWith("\x89PNG")||!exportBytes("svg").contains("<svg"))return false;
            if(i==Topology){
                auto raw=exportBytes("json");auto graph=readSnapshots(raw);
                if(graph.size()!=1||graph[0].devices.size()!=2||graph[0].links.first().toObject()["evidence"]!="simulated")return false;
                auto bad=QJsonDocument::fromJson(raw).object();
                auto sample=bad["snapshots"].toArray().first().toObject();
                sample["links"]=QJsonArray{QJsonObject{{"from","source"},{"to","missing"},{"evidence","reported"}}};
                bad["snapshots"]=QJsonArray{sample};
                try{readSnapshots(QJsonDocument(bad).toJson());return false;}catch(const PublicError&){}
                Registry dialog(this,graph);dialog.show();QApplication::processEvents();
                if(dialog.grab().isNull())return false;
            }
            if(i==TrafficView){
                for(int n=2;n<=16;++n)plot->traffic.push_back({now(),double(n),{1,8,8},1,1,n!=6});
                plot->window=8;freeze(10);
                auto csv=exportBytes("csv");
                auto data=QJsonDocument::fromJson(exportBytes("json")).object()["samples"].toArray();
                if(data.size()!=7||csv.count("local_mac_wifi")!=7)return false;
                int row=0;
                for(int n=4;n<=11;++n){
                    if(n==6)continue;
                    if(data[row++].toObject()["elapsed_s"].toInt()!=n||
                       !csv.contains(QByteArray(",")+QByteArray::number(n)+",1,8,8,1,1,")) return false;
                }
                plot->window=120;freeze(-1);
            }
        }
        mode->setCurrentIndex(Signal);freeze(35);if(plot->endIndex()!=35)return false;
        freeze(-1);QApplication::processEvents();
        if(!folder.isEmpty()){
            reset("Simulation",Signal);
            Filter demo;
            for(int i=0;i<120;++i){
                Sample s;s.ms=i*250;s.dbm=-55+std::sin(i*.63)+.75*std::sin(i*.27)+(i>=58&&i<74?8:0);
                s.utc=QDateTime::fromMSecsSinceEpoch(1767225600000LL+s.ms,QTimeZone::utc()).toString(Qt::ISODateWithMs).toStdString();
                s.device="synthetic";s.origin="simulation";add({demo.push(s,Baseline{-55,1},3),{}});
            }
            notice->setText("Synthetic dataset  ·  250 ms intervals  ·  Reference −55 dBm  ·  Amber marks a threshold crossing");
            refresh();QApplication::processEvents();
            if(!grab().save(folder+"/dashboard.png"))return false;
            mode->setCurrentIndex(Topology);freeze(65);QApplication::processEvents();
            if(!grab().save(folder+"/topology.png"))return false;
        }
        return true;
    }
};

int main(int argc,char** argv){
    umask(0077);
    bool test=argc==2&&std::string(argv[1])=="--self-test";
    QApplication app(argc,argv);
    QTemporaryDir temporary;
    if(test){
        if(!temporary.isValid())return 2;
        qputenv("CMST_HOME",temporary.path().toUtf8());
    }
    try{
        Dashboard window;window.show();
        if(test)return window.selfTest(qEnvironmentVariable("CMST_TEST_OUTPUT"))?0:1;
        return app.exec();
    }catch(const std::exception& e){std::cerr<<cm::safeError(e)<<std::endl;return 1;}
}
