#include "camera_panel.hpp"
#include "editor.hpp"
#include <QApplication>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QWheelEvent>
#include <QHideEvent>
#include <QElapsedTimer>
#include <QScrollBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
using namespace spatial;
namespace {
QString str(const std::string&s){return QString::fromStdString(s);}
QStringList transitions(){return {"硬切","黑场","白场","镜头运动"};}
// Scroll the dock instead of accidentally changing the live rotation interval.
template<class Base> class FocusWheel final:public Base {
public:
    FocusWheel(){this->setFocusPolicy(Qt::StrongFocus);}
protected:
    void wheelEvent(QWheelEvent*e)override{if(this->hasFocus())Base::wheelEvent(e);else e->ignore();}
};
QDoubleSpinBox* number(double min,double max,double value,int decimals=3){
    auto*f=new FocusWheel<QDoubleSpinBox>;f->setDecimals(decimals);f->setRange(min,max);f->setValue(value);f->setKeyboardTracking(false);
    f->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);f->setMinimumWidth(68);return f;
}
QHBoxLayout* line(QVBoxLayout*box){auto*r=new QHBoxLayout;r->setSpacing(4);box->addLayout(r);return r;}
QPushButton* button(QHBoxLayout*r,QString label,const char*id){
    auto*b=new QPushButton(label);b->setObjectName(id);r->addWidget(b);return b;
}
// Keep card-body, grip and settings hit targets disjoint: no release after a drag may cue a camera.
class CardList final:public QListWidget {
    int grip=-1,target=-1,pressed=-1;QPoint origin;bool dragging=false;
    QTimer scroll;QPoint current;
    void trackDrop(){
        if(!dragging)return;
        const auto box=viewport()->rect();auto*bar=verticalScrollBar();
        if(current.x()>=0&&current.x()<box.width()){
            if(current.y()<18)bar->setValue(bar->value()-10);
            else if(current.y()>box.height()-18)bar->setValue(bar->value()+10);
        }
        target=box.contains(current)?row(itemAt(current)):-1;viewport()->update();
    }
    void resetDrag(){scroll.stop();grip=target=pressed=-1;dragging=false;viewport()->update();}
public:
    std::function<void(int,int)> reorder;
    std::function<void(int,bool)> click;
    int expanded=-1;
    CardList(){scroll.setInterval(40);connect(&scroll,&QTimer::timeout,this,[this]{trackDrop();});setObjectName("spatial.camera-cards390");setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);setSelectionMode(NoSelection);setVerticalScrollMode(ScrollPerPixel);setMouseTracking(true);}
    void paintEvent(QPaintEvent*e)override{
        QListWidget::paintEvent(e);QPainter p(viewport());
        for(int i=0;i<count();++i){auto r=visualItemRect(item(i));if(!r.intersects(viewport()->rect()))continue;
            p.setPen(QColor("#95a9ba"));p.drawText(r.adjusted(0,0,-10,0),Qt::AlignRight|Qt::AlignVCenter,i==expanded?"收起":"设置");
            if(dragging&&target==i){int y=target>grip?r.bottom()-1:r.top()+1;p.setPen(QPen(QColor("#53dfc8"),3));p.drawLine(0,y,r.right(),y);}
        }
    }
    void hideEvent(QHideEvent*e)override{resetDrag();QListWidget::hideEvent(e);}
    void keyPressEvent(QKeyEvent*e)override{if(e->key()==Qt::Key_Escape)resetDrag();else QListWidget::keyPressEvent(e);}
    void mousePressEvent(QMouseEvent*e)override{
        resetDrag();if(e->button()!=Qt::LeftButton)return;setFocus();origin=e->pos();pressed=row(itemAt(origin));if(origin.x()<36)grip=pressed;
    }
    void mouseMoveEvent(QMouseEvent*e)override{
        if(grip<0){viewport()->setCursor(e->pos().x()<36?Qt::OpenHandCursor:Qt::PointingHandCursor);return;}
        if((origin-e->pos()).manhattanLength()>=QApplication::startDragDistance())dragging=true;
        if(!dragging)return;
        current=e->pos();if(!scroll.isActive())scroll.start();trackDrop();
    }
    void mouseReleaseEvent(QMouseEvent*e)override{
        int from=grip,to=row(itemAt(e->pos())),start=pressed;bool drag=dragging;resetDrag();
        if(to<0||e->button()!=Qt::LeftButton||!viewport()->rect().contains(e->pos()))return;
        if(from>=0){if(drag&&from!=to)reorder(from,to);return;}
        if(start==to&&(origin-e->pos()).manhattanLength()<QApplication::startDragDistance())click(to,origin.x()>=viewport()->width()-52);
    }
};
class ClipTrack final:public QWidget {
    int drag=-1,edge=0;double origin=0;CameraClip draft{};
    double span()const{return std::max(6.,toSeconds(program->duration())*1.12);}
    double scale()const{return (width()-12)/span();}
    double x(TimeUs t)const{return 6+toSeconds(t)*scale();}
    TimeUs time(double x0)const{return toTime((x0-6)/scale());}
public:
    CameraProgram*program=nullptr;int selected=-1;double cursor=0;
    std::function<void(int)> select;
    std::function<void(TimeUs)> seek;
    std::function<void(CameraClip,int)> moveClip;
    ClipTrack(){setFixedHeight(76);setMinimumWidth(268);setObjectName("spatial.camera-track390");setToolTip("点击刻度定位；拖动片段移动，拖两端裁剪。双击编辑时间，按住 Alt 暂停吸附。");}
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.fillRect(rect(),QColor("#192230"));const double step=std::max(1.,std::ceil(46/scale()));p.setPen(QColor("#a8becd"));
        for(double t=0;t<span();t+=step)p.drawText(QPointF(5+t*scale(),16),QString::number(t,'f',0)+"s");
        if(program->clips.empty())p.drawText(rect().adjusted(8,18,-8,0),Qt::AlignCenter,"选择机位，点击「＋ 片段」排镜头");
        TimeUs prior=0;
        auto gap=[&](TimeUs end){if(x(end)-x(prior)>42){p.setPen(QColor("#9fb4bd"));p.drawText(QRectF(x(prior),24,x(end)-x(prior),45),Qt::AlignCenter,"保持");}};
        for(int i=0;i<int(program->clips.size());++i){const auto&c=i==drag?draft:program->clips[i];auto*s=program->find(c.id);if(!s)continue;
            gap(c.start);prior=c.end();
            QRectF r(x(c.start),24,std::max(2.,x(c.end())-x(c.start)-2),45);p.setBrush(QColor(i==selected?"#226d76":"#355783"));p.setPen(QColor(i==selected?"#6bf3d4":"#5689c0"));p.drawRoundedRect(r,4,4);
            p.setPen(Qt::white);const int w=std::max(0,int(r.width())-8);
            const auto label=p.fontMetrics().elidedText(str(s->name),Qt::ElideRight,w);
            const auto range=QString("%1–%2s").arg(toSeconds(c.start)).arg(toSeconds(c.end()));
            p.drawText(r.adjusted(5,3,-3,-1),Qt::AlignLeft|Qt::AlignVCenter,
                       p.fontMetrics().horizontalAdvance(range)<=w?label+"\n"+range:label);
        }
        gap(program->duration());
        p.setPen(QPen(QColor("#58e2cf"),2));int pos=int(x(toTime(cursor)));p.drawLine(pos,1,pos,height());
    }
    void mousePressEvent(QMouseEvent*e)override{
        if(e->button()!=Qt::LeftButton)return;origin=e->position().x();drag=-1;auto t=time(origin);
        if(e->position().y()<23){seek(t);return;}
        for(int i=0;i<int(program->clips.size());++i){const auto&c=program->clips[i];if(t<c.start||t>=c.end())continue;
            draft=c;drag=i;edge=origin-x(c.start)<6?-1:x(c.end())-origin<7?1:0;select(i);return;
        }select(-1);
    }
    void mouseMoveEvent(QMouseEvent*e)override{
        if(drag<0||drag>=int(program->clips.size()))return;auto c=program->clips[drag];
        const auto d=time(e->position().x())-time(origin);const auto left=drag?program->clips[drag-1].end():0;
        const auto right=drag+1<int(program->clips.size())?program->clips[drag+1].start:TimeUs(86400000000LL);
        const auto head=toTime(cursor);
        auto snap=[&](TimeUs value,TimeUs lo,TimeUs hi){
            value=std::clamp(value,lo,hi);if(e->modifiers()&Qt::AltModifier)return value;
            TimeUs best=value;double distance=6.;
            for(auto mark:{lo,hi,head})if(mark>=lo&&mark<=hi&&std::abs(x(mark)-x(value))<distance){
                distance=std::abs(x(mark)-x(value));best=mark;
            }
            return best;
        };
        if(edge<0){auto t=snap(c.start+d,left,c.end()-1000);c.offset=std::max<TimeUs>(0,c.offset+t-c.start);c.length+=c.start-t;c.start=t;}
        else if(edge>0)c.length=snap(c.end()+d,c.start+1000,right)-c.start;
        else c.start=snap(c.start+d,left,right-c.length);
        draft=c;update();
    }
    void mouseReleaseEvent(QMouseEvent*)override{
        const int i=drag;drag=-1;if(i<0||i>=int(program->clips.size()))return;
        const auto&c=program->clips[i];if(c.start!=draft.start||c.length!=draft.length)moveClip(draft,i);update();
    }
    std::function<void()> edit;
    void mouseDoubleClickEvent(QMouseEvent*e)override{drag=-1;if(e->position().y()>=23&&selected>=0)edit();}
};
}
struct CameraPanel::Ui {
    CameraPanel*q;StageModel*m;CameraEditor*editor;std::function<StageStats()> stats;
    CameraProgram&p;QWidget*body,*cards,*timeline,*shotControls,*shotDetails,*cardActions;
    QPushButton*fold,*autoSwitch,*pause,*play,*useTempo,*endPreview,*addShot;
    QComboBox*modeChoice;QAction*showClips;
    QLabel*status,*timing,*trackInfo;QComboBox*choice,*trigger,*order;QDoubleSpinBox*seconds,*bpm,*beats;
    QCheckBox*linked;CardList*list;ClipTrack*track;bool syncing=false,resumable=false;uint32_t editing=1;StageStats live{};
    StageModel draft;
    CameraEditor*motion=nullptr;QWidget*inspector=nullptr;QLabel*hint=nullptr;
    QLineEdit*name=nullptr;QDoubleSpinBox*cycle=nullptr,*duration=nullptr;
    QComboBox*transition=nullptr;QCheckBox*included=nullptr;
    QPushButton*apply=nullptr,*close=nullptr;QElapsedTimer motionClock;
    uint32_t loaded=0;bool expanded=false,previewing=false,publishing=false;
    Ui(CameraPanel*owner,StageModel*model,CameraEditor*ed,std::function<StageStats()>get):q(owner),m(model),editor(ed),stats(std::move(get)),p(model->program){
        auto*box=new QVBoxLayout(q);box->setContentsMargins(0,0,0,4);box->setSpacing(4);
        auto*r=line(box);fold=button(r,"摄像机与多机位","spatial.camera-fold390");fold->setCheckable(true);fold->setProperty("sectionTitle",true);
        status=new QLabel;status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);r->addWidget(status,1);
        endPreview=button(r,"结束预览","spatial.end-preview390");endPreview->hide();
        endPreview->setToolTip("主舞台预览中，OBS 输出同步变化。点击返回当前出画。");
        QObject::connect(endPreview,&QPushButton::clicked,q,[this]{stopPreview();tick();});
        modeChoice=new FocusWheel<QComboBox>;modeChoice->setObjectName("spatial.camera-mode390");
        modeChoice->addItems({"时间轴循环","机位卡片"});r->addWidget(modeChoice);
        r->setAlignment(fold,Qt::AlignTop);r->setAlignment(modeChoice,Qt::AlignTop);
        autoSwitch=button(r,"开始自动","spatial.auto390");
        showClips=new QAction("显示镜头片段编排",q);showClips->setObjectName("spatial.show-clips390");showClips->setCheckable(true);
        QObject::connect(showClips,&QAction::toggled,q,[this](bool on){
            if(on)fold->setChecked(true);else if(!p.cards)editing=1;
            refresh();
        });
        body=new QWidget;box->addWidget(body);auto*options=new QVBoxLayout(body);options->setContentsMargins(0,0,0,0);options->setSpacing(4);
        r=line(options);choice=new FocusWheel<QComboBox>;choice->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);choice->setObjectName("spatial.camera-choice390");r->addWidget(choice,1);
        addShot=button(r,"增加机位","spatial.camera-copy390");
        addShot->setToolTip("沿用当前取景和关键帧，新机位可独立调整。");
        timeline=new QWidget;options->addWidget(timeline);auto*tv=new QVBoxLayout(timeline);tv->setContentsMargins(0,0,0,0);tv->setSpacing(4);
        track=new ClipTrack;track->program=&p;tv->addWidget(track);
        trackInfo=new QLabel;trackInfo->setWordWrap(true);trackInfo->setObjectName("spatial.clip-info390");tv->addWidget(trackInfo);r=line(tv);
        play=button(r,"播放","spatial.camera-play390");auto*add=button(r,"＋ 片段","spatial.clip-add390");auto*edit=button(r,"编辑片段","spatial.clip-edit390");
        linked=new QCheckBox("联动舞台");r->addWidget(linked);
        cards=new QWidget;options->addWidget(cards);auto*cv=new QVBoxLayout(cards);cv->setContentsMargins(0,0,0,0);cv->setSpacing(4);
        r=line(cv);trigger=new FocusWheel<QComboBox>;trigger->setObjectName("spatial.trigger390");trigger->addItems({"手动点击","固定秒数","跟随 BPM"});r->addWidget(trigger);
        order=new FocusWheel<QComboBox>;order->addItems({"按排列顺序","随机"});r->addWidget(order);pause=button(r,"暂停镜头","spatial.camera-pause390");
        r=line(cv);seconds=number(.1,3600,5,2);seconds->setSuffix(" 秒");bpm=number(1,1000,120,2);bpm->setSuffix(" BPM");beats=number(1,1024,4,0);beats->setSuffix(" 拍");
        for(auto*f:{seconds,bpm,beats})r->addWidget(f);useTempo=button(r,"使用已识别 BPM","spatial.tempo390");
        timing=new QLabel;timing->setWordWrap(true);cv->addWidget(timing);
        list=new CardList;cv->addWidget(list);
        buildInspector(options);
        cardActions=new QWidget;options->addWidget(cardActions);
        r=new QHBoxLayout(cardActions);r->setContentsMargins(0,0,0,0);r->setSpacing(4);auto*batch=button(r,"统一切入过渡","spatial.batch390");auto*remove=button(r,"移除机位","spatial.camera-remove390");
        QObject::connect(fold,&QPushButton::toggled,q,[this](bool on){if(!on)closeInspector();modeChoice->setVisible(on);body->setVisible(on);fold->setText(on?"▾ 摄像机与多机位":"▸ 摄像机与多机位");});
        QObject::connect(choice,&QComboBox::currentIndexChanged,q,[this](int i){if(syncing||i<0)return;
            closeInspector();editing=choice->itemData(i).toUInt();loadShot();});
        QObject::connect(addShot,&QPushButton::clicked,q,[this]{
            if(p.shots.size()>=128){warn("每个舞台最多 128 个机位。");return;}if(!p.find(editing))return;auto n=p;Shot s=*p.find(editing);
            if(s.id==1)s.rig=*m;do{s.id=QRandomGenerator::global()->generate();}while(!s.id||p.find(s.id));
            closeInspector();s.name=QString("机位 %1").arg(n.shots.size()+1).toStdString();editing=s.id;n.shots.push_back(s);submit(n);
        });
        QObject::connect(remove,&QPushButton::clicked,q,[this]{
            if(editing==1||editing==stats().cameraId||std::any_of(p.clips.begin(),p.clips.end(),[&](auto&c){return c.id==editing;})){
                warn("主机位、出画机位和被片段使用的机位不能直接移除。请先切走或更换片段引用。");return;}
            if(QMessageBox::question(q,"移除机位","移除选中的机位及其动效？",QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
            if(editing==stats().cameraId||!p.find(editing))return;
            auto n=p;n.shots.erase(std::remove_if(n.shots.begin(),n.shots.end(),[&](auto&s){return s.id==editing;}),n.shots.end());if(n.cue==editing)n.cue=live.cameraId;editing=1;submit(n);
        });
        QObject::connect(modeChoice,&QComboBox::currentIndexChanged,q,[this](int i){if(!syncing)mode(i==1);});
        QObject::connect(linked,&QCheckBox::clicked,q,[this](bool b){auto n=p;n.linked=b;n.cursor=toTime(stats().cameraTime);++n.command;
            if(b&&!n.hold)n.playing=m->playing;submit(n);});
        QObject::connect(play,&QPushButton::clicked,q,[this]{
            stopPreview();auto n=p;
            if(n.clips.empty()){auto*s=p.find(editing);if(!s)return;n.place({editing,0,s->cycle?s->cycle:toTime(6)});}
            n.hold=false;n.playing=!n.playing;if(!n.playing)n.cursor=toTime(stats().cameraTime);++n.command;submit(n);
            if(p.linked&&playbackEnd(*m)>0){if(p.playing&&!m->playing)editor->play();else if(!p.playing&&m->playing)editor->pause();}
        });
        QObject::connect(add,&QPushButton::clicked,q,[this]{place({editing,p.clips.empty()?0:p.clips.back().end(),toTime(4)},-1);});
        QObject::connect(edit,&QPushButton::clicked,q,[this]{clipDialog();});
        track->edit=[this]{clipDialog();};track->moveClip=[this](CameraClip c,int idx){place(c,idx);};
        track->select=[this](int i){stopPreview();track->selected=i;if(i>=0){editing=p.clips[i].id;choice->setCurrentIndex(choice->findData(editing));}track->update();};
        track->seek=[this](TimeUs t){stopPreview();if(!p.duration())return;auto n=p;n.hold=false;n.cursor=std::clamp<TimeUs>(t,0,p.duration()-1);n.playing=false;++n.command;submit(n);if(p.linked)editor->seek(n.cursor);};
        QObject::connect(trigger,&QComboBox::currentIndexChanged,q,[this](int i){if(syncing)return;auto n=p;n.trigger=i;resumable=false;n.automatic=false;submit(n);});
        QObject::connect(order,&QComboBox::currentIndexChanged,q,[this](int i){if(syncing)return;auto n=p;n.random=i==1;submit(n);});
        for(auto*f:{seconds,bpm,beats})QObject::connect(f,&QDoubleSpinBox::valueChanged,q,[this,f]{if(syncing)return;auto n=p;n.seconds=seconds->value();n.bpm=bpm->value();n.beats=int(beats->value());if(f==bpm){n.firstBeat=0;n.tempoSource.clear();n.tempoLabel.clear();}submit(n);});
        QObject::connect(useTempo,&QPushButton::clicked,q,[this]{auto n=p;if(!editor->detectedTempo(n.bpm,n.firstBeat,n.tempoSource,n.tempoLabel)){
            if(n.automatic){n.automatic=false;submit(n);}
            if(QMessageBox::question(q,"尚无有效节拍","请分析当前媒体或手填 BPM。现在去「额外功能 · 节拍」？",QMessageBox::Yes|QMessageBox::Cancel)==QMessageBox::Yes){
                if(auto*source=editor->findChild<QComboBox*>("spatial.audio-source32")){
                    if(q->revealLayers)q->revealLayers();
                    for(auto*w=source->parentWidget();w&&w!=editor;w=w->parentWidget())if(auto*t=qobject_cast<QTabWidget*>(w)){t->setCurrentIndex(2);break;}
                    source->setFocus();for(auto*w=editor->parentWidget();w;w=w->parentWidget())if(auto*area=qobject_cast<QScrollArea*>(w)){area->ensureWidgetVisible(source);break;}
                }
            }return;}submit(n);});
        QObject::connect(autoSwitch,&QPushButton::clicked,q,[this]{closeInspector();auto n=p;resumable=n.automatic;n.automatic=!n.automatic;if(n.hold){n.hold=false;++n.command;}n.paused=false;submit(n);});
        QObject::connect(pause,&QPushButton::clicked,q,[this]{auto n=p;n.paused=!n.paused;submit(n);});
        QObject::connect(batch,&QPushButton::clicked,q,[this]{batchEdit();});
        list->reorder=[this](int from,int to){if(from>=int(p.shots.size())||to>=int(p.shots.size()))return;auto n=p;auto s=n.shots[from];n.shots.erase(n.shots.begin()+from);n.shots.insert(n.shots.begin()+to,std::move(s));submit(n);};
        list->click=[this](int i,bool settings){if(i>=int(p.shots.size()))return;const auto id=p.shots[i].id;
            const bool toggleOff=settings&&expanded&&editing==id;
            closeInspector();editing=id;
            {QSignalBlocker guard(choice);choice->setCurrentIndex(choice->findData(editing));}
            if(settings){
                if(!toggleOff){expanded=true;loadShot();
                    QTimer::singleShot(0,q,[this]{if(!expanded)return;
                        for(auto*w=q->parentWidget();w;w=w->parentWidget())if(auto*area=qobject_cast<QScrollArea*>(w)){
                            area->ensureWidgetVisible(name,0,60);break;
                        }
                    });
                }
                tick();return;
            }
            if(!p.hold&&stats().cameraId==editing)return;auto n=p;if(n.automatic)resumable=true;n.hold=false;n.cue=editing;n.automatic=false;n.paused=false;++n.command;submit(n);
        };
        auto*t=new QTimer(q);QObject::connect(t,&QTimer::timeout,q,[this]{if(q->isVisible())tick();});t->start(100);
        fold->setChecked(true);refresh();
    }
    void warn(QString text){QMessageBox::information(q,"镜头与卡片",text);}
    void submit(CameraProgram n,const CameraRig*primary=nullptr){
        if(std::count_if(n.shots.begin(),n.shots.end(),[](auto&s){return s.included;})<2)n.automatic=false;
        editor->applyCameraProgram(n,primary);refresh();
    }
    void mode(bool cardsMode){
        if(cardsMode==p.cards){refresh();return;}if((p.automatic||p.playing)&&QMessageBox::question(q,"切换镜头模式","将停止当前自动切镜，布局会保留。继续吗？",QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes){refresh();return;}
        closeInspector();auto n=p;live=stats();if(!p.cards)n.cursor=toTime(live.cameraTime);
        resumable=false;n.hold=true;n.cards=cardsMode;n.automatic=n.playing=n.paused=false;n.cue=live.cameraId;++n.command;submit(n);
    }
    void place(CameraClip c,int idx){auto n=p;if(!n.place(c,idx)){warn("片段不能重叠，请调整开始时间或时长。");return;}
        track->selected=int(std::find_if(n.clips.begin(),n.clips.end(),[&](auto&v){return v.start==c.start;})-n.clips.begin());submit(n);}
    void tick();void refresh();void batchEdit();void clipDialog();
    void buildInspector(QVBoxLayout*);void loadShot();void saveShot();
    void preview();void stopPreview();void closeInspector();
};
void CameraPanel::Ui::refresh(){
    syncing=true;
    if(p.cards){QSignalBlocker guard(showClips);showClips->setChecked(false);}
    const bool clips=!p.cards&&showClips->isChecked();
    if(!p.find(editing)||(!p.cards&&!clips))editing=1;
    choice->clear();for(const auto&s:p.shots)choice->addItem(str(s.name),s.id);choice->setCurrentIndex(choice->findData(editing));
    modeChoice->setCurrentIndex(p.cards?1:0);
    choice->setVisible(p.cards||clips);addShot->setVisible(p.cards);
    cards->setVisible(p.cards);cardActions->setVisible(p.cards);timeline->setVisible(clips);
    shotControls->setVisible(p.cards);shotDetails->setVisible(p.cards);
    hint->setVisible(p.cards);
    linked->setChecked(p.linked);play->setText(p.playing?"暂停":"播放");
    if(track->selected>=int(p.clips.size()))track->selected=-1;
    trigger->setCurrentIndex(p.trigger);order->setCurrentIndex(int(p.random));seconds->setValue(p.seconds);bpm->setValue(p.bpm);beats->setValue(p.beats);
    seconds->setVisible(p.trigger==1);bpm->setVisible(p.trigger==2);beats->setVisible(p.trigger==2);useTempo->setVisible(p.trigger==2);
    order->setVisible(p.trigger!=0);autoSwitch->setVisible(p.cards&&p.trigger!=0);autoSwitch->setText(p.automatic?"暂停自动":resumable?"恢复自动":"开始自动");
    const auto ready=std::count_if(p.shots.begin(),p.shots.end(),[](const Shot&s){return s.included;})>=2;
    const bool stale=p.trigger==2&&m->mediaLinked&&!p.tempoSource.empty()&&p.tempoSource!=m->mediaUuid;
    autoSwitch->setEnabled(ready&&!stale);pause->setText(p.paused?"继续镜头":"暂停镜头");
    list->setFixedHeight(4+std::min(4,int(p.shots.size()))*56);
    while(list->count()>int(p.shots.size()))delete list->takeItem(list->count()-1);
    while(list->count()<int(p.shots.size())){auto*item=new QListWidgetItem(list);item->setSizeHint({60,56});}
    const bool readyForCamera=!m->layers.empty()||!m->geometries.empty()||!m->cameraAnimation.empty()||p.shots.size()>1;
    modeChoice->setEnabled(readyForCamera);showClips->setEnabled(readyForCamera&&!p.cards);
    fold->setEnabled(readyForCamera);body->setEnabled(readyForCamera);body->setVisible(readyForCamera&&fold->isChecked());
    pause->setEnabled(!p.hold);
    syncing=false;
    if(!readyForCamera||!p.find(loaded)||(expanded&&!p.cards))closeInspector();
    if(!publishing&&readyForCamera&&(!p.cards||!expanded))loadShot();
    if(!readyForCamera)inspector->hide();
    tick();
}
void CameraPanel::Ui::tick(){
    live=stats();auto*current=p.find(live.cameraId);
    QString label=current?"● 出画中  "+str(current->name):"正在切换";
    if(p.hold)label=QString("保持 %1").arg(current?str(current->name):QString());
    if(p.cards&&p.automatic&&!fold->isChecked())label=QString("%1 秒 · %2").arg(live.remaining,0,'f',1).arg(current?str(current->name):QString());
    if(p.cards&&current&&autoSwitch->isVisible()&&fold->isChecked()&&!p.hold)label="● "+str(current->name);
    if(previewing)label="主舞台预览中";
    if(!body->isEnabled())label="请先导入图层";
    status->setText(status->fontMetrics().elidedText(label,Qt::ElideRight,std::max(0,status->width()-2)));status->setToolTip(label);
    if(!p.cards){
        if(!showClips->isChecked())return;
        track->cursor=live.cameraTime;track->update();
        QString text=QString("%1 / %2 秒").arg(live.cameraTime,0,'f',2).arg(toSeconds(p.duration()),0,'f',2);
        const int index=track->selected;
        if(index>=0&&index<int(p.clips.size())){
            const auto&c=p.clips[index];const auto*shot=p.find(c.id);
            text+=QString(" · %1 至 %2 秒").arg(toSeconds(c.start)).arg(toSeconds(c.end()));
            if(shot&&shot->transition&&TimeUs(shot->ms)*1000>p.transitionSpan(index))
                text+=QString(" · 实际过渡 %1 ms").arg(p.transitionSpan(index)/1000.);
        }else if(!p.duration())text="在机位卡片中增加机位，再选择机位添加片段";
        trackInfo->setText(text);return;
    }
    QString info="拖动左侧手柄排序 · 点卡面切镜 · 点设置编辑";
    if(p.trigger==2&&m->mediaLinked&&!p.tempoSource.empty()&&p.tempoSource!=m->mediaUuid)info="媒体已更换，请重新识别或手填 BPM";
    else if(p.trigger&&!autoSwitch->isEnabled())info="再启用一个机位即可自动轮换";
    else if(live.waiting)info="媒体未播放，已暂停按拍切镜";
    else if(p.automatic&&live.nextCamera&&p.find(live.nextCamera))info=QString("%1 秒后 → %2").arg(live.remaining,0,'f',1).arg(str(p.find(live.nextCamera)->name));
    else if(p.trigger==2)info=QString("每 %1 拍切换一次，约 %2 秒").arg(p.beats).arg(p.period(),0,'f',2);
    if(p.trigger==2)info+=p.tempoSource.empty()?" · 手填 BPM":" · 识别："+str(p.tempoLabel);
    timing->setText(info);
    list->expanded=expanded?choice->findData(editing):-1;
    for(int i=0;i<list->count()&&i<int(p.shots.size());++i){
        const auto&s=p.shots[i];auto*item=list->item(i);const bool on=s.id==live.cameraId;
        const auto title=QString("  ⠿   %1   %2   %3").arg(i+1,2,10,QChar('0')).arg(on?"● 出画中":s.id==live.nextCamera?"→ 下一台":s.id==editing?"编辑中":"").arg(str(s.name));
        const auto sub=QString("        %1 · %2%3%4").arg(s.cycle?QString("循环 %1s").arg(toSeconds(s.cycle)):"保持").arg(transitions()[s.transition]).arg(s.transition?QString(" %1ms").arg(s.ms):"").arg(s.included?"":" · 仅手动");
        const auto width=std::max(0,list->viewport()->width()-55);
        auto details=sub;
        if(p.automatic&&s.transition&&s.ms>p.period()*1000)details+=QString(" · 实际 %1ms").arg(qRound(p.period()*1000));
        item->setToolTip(title+"\n"+details);
        item->setText(list->fontMetrics().elidedText(title,Qt::ElideRight,width)+"\n"+list->fontMetrics().elidedText(details,Qt::ElideRight,width));
        item->setBackground(QColor(on?"#215f5d":i%2?"#293343":"#232c39"));item->setForeground(QColor(on?"#e0fff6":"#d3dfed"));
    }
}
namespace {
QDialogButtonBox* dialogActions(QDialog&d,QVBoxLayout*v){
    auto*b=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);v->addWidget(b);
    b->button(QDialogButtonBox::Ok)->setText("应用");b->button(QDialogButtonBox::Cancel)->setText("取消");
    QObject::connect(b,&QDialogButtonBox::accepted,&d,&QDialog::accept);QObject::connect(b,&QDialogButtonBox::rejected,&d,&QDialog::reject);return b;
}
struct TransitionFields {
    QComboBox*method=new FocusWheel<QComboBox>;QDoubleSpinBox*ms=nullptr;
    TransitionFields(QFormLayout*f,const Shot&s){method->addItems(transitions());method->setCurrentIndex(s.transition);ms=number(0,10000,s.ms,0);ms->setSuffix(" ms");
        method->setObjectName("spatial.cut390");ms->setObjectName("spatial.cut-ms390");
        f->addRow("切入过渡",method);f->addRow("过渡时长",ms);
        f->setRowVisible(ms,s.transition!=0);
        QObject::connect(method,&QComboBox::currentIndexChanged,ms,[f,field=ms](int i){f->setRowVisible(field,i!=0);});}
    void save(Shot&s)const{s.transition=method->currentIndex();s.ms=int(ms->value());}
};
}
void CameraPanel::Ui::batchEdit(){
    closeInspector();
    QDialog d(q);d.setWindowTitle("统一切入过渡");auto*v=new QVBoxLayout(&d);v->addWidget(new QLabel(QString("将覆盖全部 %1 个机位，之后仍可单独修改。").arg(p.shots.size())));
    auto*f=new QFormLayout;v->addLayout(f);TransitionFields fields(f,p.shots.front());dialogActions(d,v);
    if(d.exec()!=QDialog::Accepted)return;auto n=p;for(auto&s:n.shots)fields.save(s);submit(n);
}
void CameraPanel::Ui::buildInspector(QVBoxLayout*options){
    inspector=new QWidget;inspector->setObjectName("spatial.shot-inline390");options->addWidget(inspector);
    auto*v=new QVBoxLayout(inspector);v->setContentsMargins(0,3,0,0);v->setSpacing(4);
    shotControls=new QWidget;v->addWidget(shotControls);
    auto*r=new QHBoxLayout(shotControls);r->setContentsMargins(0,0,0,0);r->setSpacing(4);name=new QLineEdit;name->setMaxLength(60);name->setObjectName("spatial.shot-name390");
    name->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);r->addWidget(name,1);
    apply=button(r,"应用","spatial.shot-apply390");close=button(r,"取消","spatial.shot-close390");
    hint=new QLabel;hint->setWordWrap(true);hint->setStyleSheet("color:#acbfd6;");v->addWidget(hint);
    motion=new CameraEditor(&draft,inspector,true);motion->setObjectName("spatial.shot-motion390");v->addWidget(motion);
    motion->timeline->setObjectName("spatial.shot-timeline390");
    if(auto*t=motion->findChild<QTabWidget*>("spatial.inspector-tabs32"))t->setTabVisible(2,false);
    for(const auto*key:{"spatial.reset-all32","spatial.remove-object33","spatial.reset-current32","spatial.editor-object"})
        if(auto*w=motion->findChild<QWidget*>(key))w->hide();
    shotDetails=new QWidget;v->addWidget(shotDetails);auto*f=new QFormLayout(shotDetails);f->setContentsMargins(4,0,4,0);
    cycle=number(0,86400,6,6);cycle->setSuffix(" 秒");cycle->setSpecialValueText("不循环，保持末帧");f->addRow("动效周期",cycle);
    included=new QCheckBox("参与自动轮换");f->addRow(included);
    TransitionFields fields(f,Shot{});transition=fields.method;duration=fields.ms;
    QObject::connect(close,&QPushButton::clicked,q,[this]{closeInspector();tick();});
    QObject::connect(apply,&QPushButton::clicked,q,[this]{saveShot();closeInspector();tick();});
    auto update=[this]{if(!syncing&&!p.cards)saveShot();};
    QObject::connect(name,&QLineEdit::editingFinished,q,update);
    QObject::connect(cycle,&QDoubleSpinBox::valueChanged,q,update);
    QObject::connect(duration,&QDoubleSpinBox::valueChanged,q,update);
    QObject::connect(transition,&QComboBox::currentIndexChanged,q,update);
    QObject::connect(included,&QCheckBox::clicked,q,update);
    motion->message=[this](const QString&msg,bool){hint->setText(msg);hint->show();};
    motion->changed=[this]{if(syncing)return;if(!p.cards)saveShot();preview();};
    motion->clockChanged=[this]{if(syncing)return;motionClock.restart();preview();};
    auto*timer=new QTimer(inspector);timer->setInterval(33);
    QObject::connect(timer,&QTimer::timeout,q,[this]{
        if(!draft.playing||!inspector->isVisible())return;
        const auto dt=motionClock.restart()/1000.;
        motion->tick(timelineTime(dt,draft.timelinePosition,draft.animationSpeed,playbackEnd(draft),draft.loop));
        preview();
    });timer->start();
}
void CameraPanel::Ui::stopPreview(){
    draft.playing=false;
    if(previewing&&q->previewCamera)q->previewCamera(nullptr);
    previewing=false;endPreview->hide();status->show();hint->setVisible(p.cards);
    hint->setText(p.cards?"调整时主舞台同步预览，直播画面也会变化。应用保存，取消还原。":"当前机位的关键帧 · 调整实时保存并预览");
}
void CameraPanel::Ui::closeInspector(){
    stopPreview();if(expanded)loaded=0;expanded=false;list->expanded=-1;list->viewport()->update();
    if(p.cards)inspector->hide();
}
void CameraPanel::Ui::preview(){
    if(!q->previewCamera||!inspector->isVisible()||loaded!=editing||!p.find(loaded))return;
    const auto pose=evaluateRig(*m,draft,toTime(draft.timelinePosition),loaded==1);
    q->previewCamera(&pose);previewing=true;endPreview->setVisible(!p.cards);status->setVisible(p.cards);hint->setVisible(p.cards);
    hint->setText("主舞台预览中 · OBS 输出同步变化");
}
void CameraPanel::Ui::loadShot(){
    inspector->setVisible(!p.cards||expanded);
    auto*s=p.find(editing);if(!s||(p.cards&&!expanded))return;
    syncing=true;stopPreview();
    if(loaded!=editing||p.cards){motion->resetDocument();draft=StageModel{};loaded=editing;}
    static_cast<CameraRig&>(draft)=editing==1?static_cast<const CameraRig&>(*m):s->rig;
    draft.width=m->width;draft.height=m->height;
    name->setText(str(s->name));cycle->setValue(toSeconds(s->cycle));included->setChecked(s->included);
    transition->setCurrentIndex(s->transition);duration->setValue(s->ms);

    motion->refresh();motion->selectTimelineObject(-1);motion->timeline->position=toTime(draft.timelinePosition);
    syncing=false;
}
void CameraPanel::Ui::saveShot(){
    if(syncing||loaded!=editing||!p.find(loaded)||(p.cards&&!expanded))return;
    auto n=p;auto&target=*std::find_if(n.shots.begin(),n.shots.end(),[this](const auto&v){return v.id==loaded;});
    if(!name->text().trimmed().isEmpty())target.name=name->text().trimmed().toStdString();
    if(loaded==1&&target.cycle!=toTime(cycle->value()))n.legacyTrack=false;
    target.cycle=toTime(cycle->value());target.included=included->isChecked();
    target.transition=transition->currentIndex();target.ms=int(duration->value());
    if(loaded!=1)target.rig=draft;
    publishing=true;submit(n,loaded==1?&draft:nullptr);publishing=false;
}
void CameraPanel::Ui::clipDialog(){
    const int i=track->selected;if(i<0||i>=int(p.clips.size())){warn("请先点击一个镜头片段。");return;}
    auto c=p.clips[i];QDialog d(q);d.setWindowTitle("编辑镜头片段");d.setMinimumWidth(340);auto*v=new QVBoxLayout(&d);auto*f=new QFormLayout;v->addLayout(f);
    auto*cam=new FocusWheel<QComboBox>;for(auto&s:p.shots)cam->addItem(str(s.name),s.id);cam->setCurrentIndex(cam->findData(c.id));f->addRow("机位",cam);
    auto*start=number(0,86400,toSeconds(c.start),6);auto*len=number(.001,86400,toSeconds(c.length),6);auto*loop=number(0,86400,toSeconds(p.loopEnd),6);loop->setSpecialValueText("最后一个片段结束时");
    f->addRow("开始（秒）",start);f->addRow("时长（秒）",len);f->addRow("循环终点（秒）",loop);
    auto*r=line(v);auto*split=button(r,"在播放头拆分","spatial.split390");auto*copy=button(r,"复制到尾部","spatial.duplicate390");auto*remove=button(r,"移除片段","spatial.clip-remove390");
    auto t=toTime(stats().cameraTime);split->setEnabled(p.clips.size()<4096&&t>=c.start+1000&&t<=c.end()-1000);
    QObject::connect(split,&QPushButton::clicked,&d,[&]{d.done(2);});QObject::connect(copy,&QPushButton::clicked,&d,[&]{d.done(3);});QObject::connect(remove,&QPushButton::clicked,&d,[&]{d.done(4);});dialogActions(d,v);
    int result=d.exec();if(!result||i>=int(p.clips.size()))return;auto n=p;
    if(result==2){if(!n.split(size_t(i),t)){warn("无法拆分，请检查片段长度和数量。");return;}}
    else if(result==3){c.start=n.clips.back().end();place(c,-1);return;}
    else if(result==4){n.legacyTrack=false;n.clips.erase(n.clips.begin()+i);track->selected=-1;if(n.clips.empty())n.playing=false;}
    else {c.id=cam->currentData().toUInt();c.start=toTime(start->value());c.length=toTime(len->value());n.loopEnd=toTime(loop->value());
        if(!n.place(c,i)||(n.loopEnd&&n.loopEnd<n.clips.back().end())){warn("请检查片段重叠或循环终点过早。");return;}
        track->selected=int(std::find_if(n.clips.begin(),n.clips.end(),[&](auto&v){return v.start==c.start;})-n.clips.begin());}
    submit(n);
}
CameraPanel::CameraPanel(StageModel*m,CameraEditor*ed,std::function<StageStats()>get,QWidget*parent):QWidget(parent),ui(new Ui(this,m,ed,std::move(get))){}
CameraPanel::~CameraPanel(){delete ui->motion;delete ui;}
QAction* CameraPanel::clipAction()const{return ui->showClips;}
void CameraPanel::stopPreview(){ui->stopPreview();}
void CameraPanel::resetDocument(){QSignalBlocker guard(ui->showClips);ui->showClips->setChecked(false);ui->closeInspector();ui->loaded=0;ui->editing=1;ui->track->selected=-1;}
void CameraPanel::hideEvent(QHideEvent*e){ui->closeInspector();QWidget::hideEvent(e);}
void CameraPanel::refresh(){ui->refresh();}
