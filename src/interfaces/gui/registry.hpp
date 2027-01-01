#pragma once
#include "protection.hpp"
#include <QtWidgets>
#include <QSvgGenerator>
#include <arpa/inet.h>
#include <numbers>

namespace cm::desktop {
// This format is for an explicitly selected local file. Data supplied by a file
// never changes application permissions or becomes a live observation.
struct Snapshot {
    QString utc,source;
    QMap<QString,QJsonObject> devices;
    QJsonArray links;
};
inline QList<Snapshot> readSnapshots(const QByteArray& bytes){
    auto require=[](bool ok){if(!ok)throw PublicError("Invalid topology dataset or limit exceeded");};
    require(!bytes.isEmpty()&&bytes.size()<=4*1024*1024);
    auto root=QJsonDocument::fromJson(bytes).object();
    require(root["schema"]=="cmst.topology.v1");
    auto records=root["snapshots"].toArray();
    require(!records.empty()&&records.size()<=3600);
    QList<Snapshot> result;
    QRegularExpression token("^[A-Za-z0-9_.-]{1,64}\\z");
    QStringList categories={"router","access-point","mac","phone","computer","iot","client","unknown","gateway"};
    int total=0;
    for(auto record:records){
        auto obj=record.toObject();
        Snapshot s;
        s.utc=obj["utc"].toString();s.source=obj["source"].toString();
        auto date=QDateTime::fromString(s.utc,Qt::ISODateWithMs);
        require(date.isValid()&&s.utc.endsWith("Z")&&date.toUTC().toString(Qt::ISODateWithMs)==s.utc);
        require(result.empty()||result.last().utc<s.utc);
        require(token.match(s.source).hasMatch());
        auto devices=obj["devices"].toArray();
        require(!devices.empty()&&devices.size()<=128);
        total+=devices.size();require(total<=25000);
        for(auto value:devices){
            const auto device=value.toObject();
            auto id=device["id"].toString();
            require(token.match(id).hasMatch()&&!s.devices.contains(id));
            require(categories.contains(device["kind"].toString()));
            auto host=device["hostname"].toString();
            require(!device.contains("hostname")||token.match(host).hasMatch());
            QJsonObject clean{{"id",id},{"kind",device["kind"]}};
            if(!host.isEmpty())clean["hostname"]=host;
            for(auto name:{"ipv4","ipv6"}){
                if(!device.contains(name))continue;
                auto ip=device[name].toString().toLatin1();
                unsigned char address[16]{};
                require(protect::usableAddress(ip.toStdString(),"")&&ip.size()<=45&&!ip.contains('\0')&&inet_pton(name[3]=='4'?AF_INET:AF_INET6,ip.constData(),address)==1);
                clean[name]=device[name];
            }
            s.devices[id]=clean;
        }
        require(obj["links"].isArray()&&obj["links"].toArray().size()<=256);
        QSet<QPair<QString,QString>> seen;
        for(auto edge:obj["links"].toArray()){
            auto e=edge.toObject();
            auto a=e["from"].toString(),b=e["to"].toString(),type=e["evidence"].toString();
            require(a!=b&&s.devices.contains(a)&&s.devices.contains(b)&&!seen.contains({a,b}));
            require(type=="reported"||type=="unknown"||type=="simulated"||type=="inferred");
            seen.insert({a,b});
            s.links.append(QJsonObject{{"from",a},{"to",b},{"evidence",type}});
        }
        result.append(s);
    }
    return result;
}
class GraphView:public QGraphicsView {
public:
    void wheelEvent(QWheelEvent* event)override{
        auto next=transform().m11()*(event->angleDelta().y()>0?1.15:1/1.15);
        if(next>.1&&next<6)setTransform(QTransform::fromScale(next,next));
    }
};
class Registry:public QDialog {
    QList<Snapshot> history;
    GraphView* view=new GraphView;
    QGraphicsScene* scene=new QGraphicsScene(this);
    QLineEdit* search=new QLineEdit;
    QLabel* summary=new QLabel;
    QLabel* details=new QLabel;
    QSlider* timeline=new QSlider(Qt::Horizontal);
    QTimer* play=new QTimer(this);
    void showFrame(){
        auto& s=history[timeline->value()];
        scene->clear();
        auto matches=[&](auto device){
            for(auto v:device)if(v.toString().contains(search->text(),Qt::CaseInsensitive))return true;
            return false;
        };
        QStringList ids;
        for(auto it=s.devices.begin();it!=s.devices.end();++it)
            if(matches(it.value()))ids.append(it.key());
        double radius=std::max(165.,ids.size()*26.);
        QMap<QString,QPointF> pos;
        for(int i=0;i<ids.size();i++){
            double angle=2*std::numbers::pi*i/ids.size();
            pos[ids[i]]=QPointF(radius*std::cos(angle),radius*std::sin(angle));
        }
        for(auto value:s.links){
            auto edge=value.toObject();
            auto a=edge["from"].toString(),b=edge["to"].toString(),e=edge["evidence"].toString();
            if(!pos.contains(a)||!pos.contains(b))continue;
            auto line=scene->addLine(QLineF(pos[a],pos[b]),QPen(QColor(e=="reported"?"#60dcf4":e=="simulated"?"#b59af8":"#91a1b5"),
                                     2,e=="reported"?Qt::SolidLine:Qt::DashLine));
            line->setFlag(QGraphicsItem::ItemIsSelectable);
            line->setData(0,a+" → "+b+"   ·   "+e+"   ·   "+s.source+"   ·   "+s.utc);
        }
        for(auto id:ids){
            auto node=scene->addEllipse(-34,-34,68,68,QPen(QColor("#67dec7"),2),QColor("#193446"));
            node->setPos(pos[id]);node->setFlag(QGraphicsItem::ItemIsSelectable);
            auto label=new QGraphicsSimpleTextItem(id.left(10),node);label->setBrush(Qt::white);
            label->setPos(-label->boundingRect().width()/2,-10);
            auto device=s.devices[id];QStringList lines;
            for(auto it=device.begin();it!=device.end();++it)lines<<it.key()+" "+it.value().toString();
            node->setData(0,lines.join("   ·   ")+"   ·   "+s.source+"   ·   "+s.utc);
        }
        summary->setText(QString("FILE    /    %1    /    %2    /    %3 of %4 nodes").arg(s.source,s.utc).arg(ids.size()).arg(s.devices.size()));
        details->setText("Select a node or edge. Solid = reported, violet = simulated, dashed gray = unknown or inferred.");
        scene->setSceneRect(scene->itemsBoundingRect().adjusted(-48,-48,48,48));
        view->fitInView(scene->sceneRect(),Qt::KeepAspectRatio);
    }
    void save(){
        auto path=QFileDialog::getSaveFileName(this,"Export topology",{},"Topology (*.svg *.png *.json)");
        if(path.isEmpty())return;
        auto ext=QFileInfo(path).suffix();
        QByteArray bytes;QBuffer buffer(&bytes);buffer.open(QIODevice::WriteOnly);
        if(ext=="json"){
            QJsonArray frames;
            for(auto& s:history){
                QJsonArray nodes;
                for(auto device:s.devices)nodes.append(device);
                frames.append(QJsonObject{{"utc",s.utc},{"source",s.source},{"devices",nodes},{"links",s.links}});
            }
            bytes=QJsonDocument(QJsonObject{{"schema","cmst.topology.v1"},{"snapshots",frames}}).toJson(QJsonDocument::Compact);
        }else if(ext=="png")view->grab().save(&buffer,"PNG");
        else if(ext=="svg"){
            QSvgGenerator svg;svg.setOutputDevice(&buffer);svg.setSize(view->size());svg.setViewBox(view->rect());
            QPainter p(&svg);view->render(&p);
        }
        QFile output(path);
        if(bytes.isEmpty()||!output.open(QIODevice::NewOnly|QIODevice::WriteOnly)||output.write(bytes)!=bytes.size()||!output.flush())
            details->setText("Export failed. Choose a new file with a supported extension.");
        else details->setText("Saved. JSON includes all observations, including filtered devices.");
    }
public:
    Registry(QWidget* parent,QList<Snapshot> snapshots):QDialog(parent),history(std::move(snapshots)){
        setWindowTitle("Topology history · file observations only");resize(920,660);
        auto layout=new QVBoxLayout(this);
        layout->addWidget(summary);
        auto tools=new QHBoxLayout;layout->addLayout(tools);
        search->setPlaceholderText("Filter by type, ID, hostname or address");tools->addWidget(search);
        auto replay=new QPushButton("Play / pause");tools->addWidget(replay);
        auto saveButton=new QPushButton("Export…");tools->addWidget(saveButton);
        connect(saveButton,&QPushButton::clicked,this,[this]{save();});
        view->setScene(scene);view->setDragMode(QGraphicsView::ScrollHandDrag);
        view->setRenderHint(QPainter::Antialiasing);view->setBackgroundBrush(QColor("#0d1b2c"));
        layout->addWidget(view,1);
        timeline->setRange(0,int(history.size())-1);layout->addWidget(timeline);
        details->setTextFormat(Qt::PlainText);details->setWordWrap(true);layout->addWidget(details);
        layout->addWidget(new QLabel("One snapshot per second. File assertions are unverified. Missing observations do not imply disconnection."));
        connect(search,&QLineEdit::textChanged,this,[this]{showFrame();});
        connect(scene,&QGraphicsScene::selectionChanged,this,[this]{
            auto items=scene->selectedItems();if(!items.empty())details->setText(items.first()->data(0).toString());
        });
        connect(timeline,&QSlider::valueChanged,this,[this]{showFrame();});
        connect(play,&QTimer::timeout,this,[this]{
            if(timeline->value()==timeline->maximum())play->stop();else timeline->setValue(timeline->value()+1);
        });
        connect(replay,&QPushButton::clicked,this,[this]{
            if(play->isActive())play->stop();
            else{if(timeline->value()==timeline->maximum())timeline->setValue(0);play->start(1000);}
        });
        QTimer::singleShot(0,this,[this]{showFrame();});
    }
};
}
