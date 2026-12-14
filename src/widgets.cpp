#include "widgets.hpp"
#include <QLabel>
#include <QColor>

void setColorValuePreview(QLabel* preview,const QColor& color){
    preview->setAlignment(Qt::AlignCenter);
    preview->setText(color.name(QColor::HexArgb).toUpper());
    preview->setProperty("color",color);
    preview->setStyleSheet(QString("QLabel { background:%1; color:%2; border:1px solid #555b62; border-radius:2px; padding:2px; }").arg(color.name(),color.lightnessF()>.55?"#111111":"#ffffff"));
    preview->setAccessibleName(preview->text());
}
#include "scene_evaluator.hpp"
#include "hover_help.hpp"
#include <QSlider>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QPainter>
#include <QMouseEvent>
#include <QEvent>
#include <QLineEdit>
#include <QDialog>
#include <QCloseEvent>
#include <QPushButton>
#include <QVBoxLayout>
#include <QTabBar>
#include <QTimer>
#include <QComboBox>
#include <QCheckBox>
#include <QFormLayout>
#include <QMessageBox>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <algorithm>
#include <cmath>
ContentTabs::ContentTabs(QWidget*p):QTabWidget(p){
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    connect(this,&QTabWidget::currentChanged,this,[this]{scheduleHeight();});
}
void ContentTabs::watchPages(){for(int i=0;i<count();++i)widget(i)->installEventFilter(this);scheduleHeight();}
bool ContentTabs::eventFilter(QObject*,QEvent*e){if(e->type()==QEvent::LayoutRequest||e->type()==QEvent::Show||e->type()==QEvent::Resize)scheduleHeight();return false;}
void ContentTabs::scheduleHeight(){if(pending)return;pending=true;QTimer::singleShot(0,this,[this]{pending=false;fitHeight();});}
void ContentTabs::fitHeight(){
    auto*p=currentWidget();if(!p||!p->layout())return;p->layout()->activate();
    auto*layout=p->layout();int page=std::max(p->minimumSizeHint().height(),layout->totalSizeHint().height());
    if(layout->hasHeightForWidth())page=std::max(page,layout->totalHeightForWidth(p->width()));
    const int required=page+tabBar()->sizeHint().height()+8;
    if(height()!=required||minimumHeight()!=required){setFixedHeight(required);updateGeometry();}
}
NumericSlider::NumericSlider(QDoubleSpinBox*f,bool d):field(f),discrete(d){
    auto*row=new QHBoxLayout(this);row->setContentsMargins(0,0,0,0);row->setSpacing(8);
    slider=new QSlider(Qt::Horizontal);slider->setObjectName(f->objectName()+".slider");
    slider->setMinimumWidth(70);slider->setSingleStep(1);slider->setPageStep(d?1:100);
    f->setButtonSymbols(QAbstractSpinBox::NoButtons);f->setDecimals(d?0:2);f->setSingleStep(d?1:.01);
    f->setMinimumWidth(92);f->setMaximumWidth(114);f->setToolTip(QString());
    row->addWidget(slider,1);row->addWidget(f);f->installEventFilter(this);
    connect(f,&QDoubleSpinBox::valueChanged,this,[this]{sync();});
    // QSignalBlocker in Dock refreshes only suppresses the spinbox, not its editor.
    // Keep the slider synchronized even during atomic multi-field UI refreshes.
    if(auto*editor=f->findChild<QLineEdit*>())connect(editor,&QLineEdit::textChanged,this,[this]{sync();});
    connect(slider,&QSlider::valueChanged,this,[this](int n){field->setValue(n/(discrete?1.0:100.0));});
    connect(slider,&QSlider::sliderReleased,this,[this]{sync();});sync();
}
void NumericSlider::setSliderRange(double minimum,double maximum){
    fixedRange=true;sliderMinimum=minimum;sliderMaximum=maximum;sync();
}
void NumericSlider::sync(){
    if(slider->isSliderDown())return;QSignalBlocker block(slider);const double factor=discrete?1:100;
    double lo=field->minimum(),hi=field->maximum();
    // Long world-coordinate ranges get a local +/-500 world-unit drag window.
    // Direct numeric entry still has the complete range; arrow keys step exactly .01.
    if(fixedRange){lo=sliderMinimum;hi=sliderMaximum;}
    else if(hi-lo>2000){lo=std::max(lo,field->value()-500);hi=std::min(hi,field->value()+500);}
    slider->setRange(int(std::lround(lo*factor)),int(std::lround(hi*factor)));slider->setValue(int(std::lround(std::clamp(field->value(),lo,hi)*factor)));
}
bool NumericSlider::eventFilter(QObject*o,QEvent*e){if(o==field&&e->type()==QEvent::EnabledChange)slider->setEnabled(field->isEnabled());return QWidget::eventFilter(o,e);}
SpatialTimeline::SpatialTimeline(QWidget*p):QWidget(p){setObjectName("spatial.timeline");setMinimumWidth(360);setMouseTracking(true);setAccessibleName(QString::fromUtf8("运动时间轴：点击移动播放头，拖动菱形调整关键帧时间"));}
void SpatialTimeline::refresh(){setMinimumHeight(48+int(names.size())*34);update();}
double SpatialTimeline::timeAt(double x)const{return std::round(std::clamp((x-132)/std::max(1,width()-148),0.0,1.0)*duration*100)/100;}
double SpatialTimeline::xAt(double t)const{return 132+std::clamp(t/std::max(.01,duration),0.0,1.0)*(width()-148);}
void SpatialTimeline::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),QColor("#19212c"));
    p.setPen(QColor("#a4b4c8"));p.drawText(10,23,QString::fromUtf8("对象 / 秒"));
    for(int i=0;i<=6;++i){double t=duration*i/6;int x=int(xAt(t));p.setPen(QColor("#344256"));p.drawLine(x,30,x,height());p.setPen(QColor("#b4c5dc"));p.drawText(QRect(x-23,4,46,22),Qt::AlignCenter,QString::number(t,'f',duration<10?1:0));}
    for(int i=0;i<names.size();++i){const int y=36+i*34;if(i==selected)p.fillRect(0,y,width(),34,QColor("#293e55"));p.setPen(QColor("#d8e7f4"));p.drawText(QRect(8,y,118,34),Qt::AlignVCenter,p.fontMetrics().elidedText(names[i],Qt::ElideRight,116));
        if(size_t(i)<keys.size())for(size_t j=0;j<keys[size_t(i)].size();++j){const double t=(dragTrack==i&&dragKey==int(j))?pending:keys[size_t(i)][j];const QPointF c(xAt(t),y+17);QPolygonF d;d<<c+QPointF(0,-6)<<c+QPointF(6,0)<<c+QPointF(0,6)<<c+QPointF(-6,0);p.setPen(Qt::NoPen);p.setBrush(QColor("#f2c574"));p.drawPolygon(d);}}
    p.setPen(QPen(QColor("#4ee0d5"),2));p.drawLine(QPointF(xAt(position),29),QPointF(xAt(position),height()));
}
void SpatialTimeline::mousePressEvent(QMouseEvent*e){
    if(e->button()!=Qt::LeftButton)return;const int row=std::clamp(int((e->position().y()-36)/34),0,std::max(0,int(names.size())-1));selected=row;
    if(e->position().x()<132){if(scrub)scrub(row,position);update();return;}
    dragTrack=-1;dragKey=-1;dragging=true;
    if(e->position().y()>=36&&size_t(row)<keys.size())for(size_t j=0;j<keys[size_t(row)].size();++j)if(std::abs(xAt(keys[size_t(row)][j])-e->position().x())<9){dragTrack=row;dragKey=int(j);pending=keys[size_t(row)][j];break;}
    position=timeAt(e->position().x());if(scrub)scrub(row,position);update();
}
void SpatialTimeline::mouseMoveEvent(QMouseEvent*e){if(!dragging)return;position=timeAt(e->position().x());if(dragKey>=0)pending=position;else if(scrub)scrub(selected,position);update();}
void SpatialTimeline::mouseReleaseEvent(QMouseEvent*){if(!dragging)return;dragging=false;const int t=dragTrack,k=dragKey;dragTrack=dragKey=-1;if(k>=0&&moveKey)moveKey(t,k,pending);else if(scrub)scrub(selected,position);update();}
namespace {
QString s8(const char*s){return QString::fromUtf8(s);}
std::vector<spatial::SourceSize> structureSizes(const spatial::StageModel&m){
    std::vector<spatial::SourceSize> out;out.reserve(m.layers.size());
    for(const auto&l:m.layers){auto*s=obs_get_source_by_uuid(l.sourceUuid.c_str());out.push_back(s&&!obs_source_removed(s)?spatial::SourceSize{double(obs_source_get_width(s)),double(obs_source_get_height(s))}:spatial::SourceSize{l.importWidth,l.importHeight});obs_source_release(s);}return out;
}
bool spatialTrack(const std::string&s){return s=="x"||s=="y"||s=="z"||s=="rx"||s=="ry"||s=="rz"||s=="sx"||s=="sy"||s=="tx"||s=="ty"||s=="tz"||s=="radius"||s=="yaw"||s=="pitch";}
}
StructurePreview::StructurePreview(QWidget*p):QWidget(p){setObjectName("spatial.structure");setMinimumHeight(150);setAccessibleName(s8("图层结构：正面、侧面、顶面和斜视，重复点击重叠位置切换图层"));setToolTip(s8("与舞台共用求值后的世界四角。重复点击重叠位置可轮流选择，也可用上方图层列表。观察视图不会改变直播镜头。"));}
void StructurePreview::paintEvent(QPaintEvent*){
    using namespace spatial;QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),QColor("#18212d"));shapes.clear();labels.clear();
    const auto e=evaluateSceneAt(model,toTime(model.timelinePosition),structureSizes(model),model.timelinePreview||model.playing);
    auto project=[this](Vec3 v){return view==0?QPointF(v.x,v.y):view==1?QPointF(v.z,v.y):view==2?QPointF(v.x,v.z):QPointF(v.x+.55*v.z,v.y-.32*v.z);};
    double minX=1e30,minY=1e30,maxX=-1e30,maxY=-1e30;auto bounds=[&](Vec3 v){auto a=project(v);if(!std::isfinite(a.x())||!std::isfinite(a.y()))return;minX=std::min(minX,a.x());maxX=std::max(maxX,a.x());minY=std::min(minY,a.y());maxY=std::max(maxY,a.y());};
    for(const auto&s:e.surfaces)if(s.valid)for(auto v:s.corners)bounds(v);
    if(minX>maxX){minX=minY=-100;maxX=maxY=100;}
    const double scale=std::max(.000001,std::min(std::max(1,width()-48)/std::max(200.0,maxX-minX),std::max(1,height()-60)/std::max(200.0,maxY-minY)));
    auto screen=[&](Vec3 v){auto a=project(v);return QPointF(width()*.5+(a.x()-(minX+maxX)*.5)*scale,30+(height()-40)*.5+(a.y()-(minY+maxY)*.5)*scale);};
    const char*names[]={"正面 · X→ Y↓","侧面 · Z→ Y↓","顶面 · X→ Z↓","斜视 · X→ Y↓ Z↗"};p.setPen(QColor("#9bb3cb"));p.drawText(10,18,s8(names[std::clamp(view,0,3)])+s8(" · 世界几何"));
    shapes.resize(model.layers.size());labels.resize(model.layers.size());
    auto draw=[&](size_t i){if(i>=e.surfaces.size()||!e.surfaces[i].valid)return;const auto&s=e.surfaces[i];QPolygonF polygon;for(int n:{0,1,3,2})polygon<<screen(s.corners[size_t(n)]);shapes[i]=polygon;QColor c=QColor::fromHsv(int(i*67)%360,120,220);p.setPen(QPen(int(i)==selected?QColor("#ffe5a3"):c,int(i)==selected?3:1));c.setAlpha(45);p.setBrush(c);p.drawPolygon(polygon);
        const auto text=QString::number(i+1)+" "+QString::fromStdString(model.layers[i].label).left(18);const auto at=polygon.boundingRect().topLeft()+QPointF(3,2);labels[i]=QRectF(at,QSizeF(std::min(190,p.fontMetrics().horizontalAdvance(text)+6),18));p.fillRect(labels[i],QColor(24,33,45,210));p.setPen(int(i)==selected?QColor("#ffe5a3"):QColor("#e3edf7"));p.drawText(labels[i].adjusted(3,0,-1,0),Qt::AlignVCenter,text);
        if(!model.layers[i].assembly.parentInstanceId.empty()){p.setPen(QPen(QColor("#4ee0d5"),1,Qt::DashLine));p.drawLine(screen(s.anchor),screen(s.contact));p.setBrush(QColor("#4ee0d5"));p.drawEllipse(screen(s.contact),3,3);p.setBrush(QColor("#ffe5a3"));p.drawEllipse(screen(s.anchor),3,3);}
    };
    for(size_t i=0;i<model.layers.size();++i)if(int(i)!=selected)draw(i);if(selected>=0&&size_t(selected)<model.layers.size())draw(size_t(selected));
}
void StructurePreview::mousePressEvent(QMouseEvent*e){
    if(e->button()!=Qt::LeftButton)return;std::vector<int> hits;for(size_t i=0;i<shapes.size();++i){QPainterPath path;path.addPolygon(shapes[i]);QPainterPathStroker stroke;stroke.setWidth(10);if(labels[i].contains(e->position())||path.contains(e->position())||stroke.createStroke(path).contains(e->position()))hits.push_back(int(i));}if(hits.empty())return;auto found=std::find(hits.begin(),hits.end(),selected);const int target=found!=hits.end()?hits[size_t(found-hits.begin()+1)%hits.size()]:hits.back();if(select)select(target);
}
StructurePanel::StructurePanel(StructurePreview*p,QWidget*parent):QWidget(parent),preview(p){
    setObjectName("spatial.structure-panel33");
    auto*layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(3);
    auto*header=new QHBoxLayout;expand=new QPushButton(QString::fromUtf8("▾ 空间装配与插片（进阶）"));expand->setObjectName("spatial.structure-expand33");expand->setCheckable(true);expand->setChecked(true);
    expand->setToolTip(QString::fromUtf8("折叠或展开斜二测结构示意图。位置、旋转、深度、选择和播放头与时间轴同步；只是观察视图，不会改变OBS输出。"));
    popout=new QPushButton(QString::fromUtf8("↗ 独立窗口"));popout->setObjectName("spatial.structure-detach33");popout->setToolTip(QString::fromUtf8("把同一个结构预览移到可调整大小的独立浮动窗口。关闭浮窗或点击收回，预览会返回时间轴下方并展开。"));
    header->addWidget(expand,1);header->addWidget(popout);layout->addLayout(header);
    body=new QWidget;body->setObjectName("spatial.structure-body33");bodyLayout=new QVBoxLayout(body);bodyLayout->setContentsMargins(0,0,0,0);layout->addWidget(body);
    content=new QWidget;auto*column=new QVBoxLayout(content);column->setContentsMargins(0,0,0,0);column->setSpacing(3);bodyLayout->addWidget(content);
    auto*viewRow=new QHBoxLayout;viewRow->setSpacing(4);layerChoice=new QComboBox;layerChoice->setObjectName("spatial.assembly-layer370");layerChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);layerChoice->setMinimumContentsLength(8);viewChoice=new QComboBox;viewChoice->setObjectName("spatial.structure-view370");viewChoice->addItems({s8("正面"),s8("侧面"),s8("顶面"),s8("斜视")});viewChoice->setCurrentIndex(3);viewRow->addWidget(layerChoice,1);viewRow->addWidget(viewChoice);column->addLayout(viewRow);column->addWidget(preview);preview->setMaximumHeight(220);
    auto*settings=new QWidget;form=new QFormLayout(settings);form->setContentsMargins(0,0,0,0);form->setSpacing(3);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);column->addWidget(settings);
    roleChoice=new QComboBox;roleChoice->setObjectName("spatial.assembly-role370");roleChoice->addItems({s8("自由图层"),s8("背景板"),s8("底板"),s8("天花板"),s8("左侧板"),s8("右侧板"),s8("插片")});form->addRow(s8("用途"),roleChoice);
    referenceChoice=new QComboBox;referenceChoice->setObjectName("spatial.assembly-parent370");referenceLabel=new QLabel(s8("参考图层"));form->addRow(referenceLabel,referenceChoice);
    persistent=new QCheckBox(s8("持续保持接边 / 插接"));persistent->setObjectName("spatial.assembly-persistent370");persistent->setChecked(true);persistent->setToolTip(s8("开启后保存本图层自己的参考实例，父层运动时跟随。关闭后只对齐一次，并保留当时的世界姿态。"));form->addRow(persistent);
    auto number=[&](const char*name,double lo,double hi){auto*f=new QDoubleSpinBox;f->setObjectName(name);f->setDecimals(2);f->setSingleStep(.01);f->setRange(lo,hi);f->setButtonSymbols(QAbstractSpinBox::NoButtons);f->setMinimumWidth(65);return f;};
    worldWidth=number("spatial.assembly-width370",0,1000000);worldHeight=number("spatial.assembly-height370",0,1000000);worldWidth->setSpecialValueText(s8("自动"));worldHeight->setSpecialValueText(s8("自动"));auto*dimensions=new QHBoxLayout;dimensions->setSpacing(4);dimensions->addWidget(worldWidth);dimensions->addWidget(new QLabel("×"));dimensions->addWidget(worldHeight);pixelSize=new QPushButton(s8("原像素尺寸"));pixelSize->setObjectName("spatial.assembly-pixels370");dimensions->addWidget(pixelSize);form->addRow(s8("世界宽 × 高"),dimensions);
    depth=number("spatial.assembly-depth370",0,1000000);depth->setSpecialValueText(s8("按素材比例"));form->addRow(s8("箱体进深"),depth);depth->setToolTip(s8("0 按底板素材的有效宽高比例计算进深，默认保持比例。指定进深时按所选纹理适配方式显示，不改变接边点。"));
    fitChoice=new QComboBox;fitChoice->setObjectName("spatial.assembly-fit370");fitChoice->addItems({s8("等比覆盖裁切"),s8("拉伸到表面")});form->addRow(s8("纹理适配"),fitChoice);
    anchorU=number("spatial.assembly-anchor-u370",0,1);anchorV=number("spatial.assembly-anchor-v370",0,1);anchorU->setDecimals(3);anchorV->setDecimals(3);auto*anchors=new QHBoxLayout;anchors->setSpacing(4);anchors->addWidget(new QLabel("U"));anchors->addWidget(anchorU);anchors->addWidget(new QLabel("V"));anchors->addWidget(anchorV);form->addRow(s8("脚底锚点 0–1"),anchors);anchorU->setToolTip(s8("有效裁切矩形内的归一化横向位置：0 左，1 右。透明素材请把锚点改到真正脚底，默认 U=0.5、V=1。锚点随旋转和缩放保持落板。"));anchorV->setToolTip(s8("有效裁切矩形内的归一化纵向位置：0 顶，1 底。可手工指定真实脚底，不对直播素材逐帧扫描 Alpha。"));
    actual=new QLabel;actual->setObjectName("spatial.assembly-world370");actual->setWordWrap(true);actual->setTextInteractionFlags(Qt::TextSelectableByMouse);form->addRow(actual);
    state=new QLabel;state->setObjectName("spatial.assembly-status370");state->setWordWrap(true);column->addWidget(state);
    auto*actions=new QHBoxLayout;actions->setSpacing(4);align=new QPushButton(s8("预览接边 / 落板"));align->setObjectName("spatial.assembly-preview370");applyButton=new QPushButton(s8("应用"));applyButton->setObjectName("spatial.assembly-apply370");cancelButton=new QPushButton(s8("取消"));cancelButton->setObjectName("spatial.assembly-cancel370");unlink=new QPushButton(s8("解除关系"));unlink->setObjectName("spatial.assembly-unlink370");for(auto*b:{align,applyButton,cancelButton,unlink})actions->addWidget(b);column->addLayout(actions);
    roleChoice->setToolTip(s8("先选择用途，再为该图层选择参考背景或所属底板；选择本身只修改草稿，点击预览或应用才求解装配。每个插片可指定不同底板。"));referenceChoice->setToolTip(s8("仅影响当前实例。插片只能选择已设为底板的实例；未指定时保留自由放置。不能引用自己或建立循环关系。"));actual->setToolTip(s8("只读值来自最终求值表面。自由图层编辑世界 XYZ；插片在镜头与卡片中编辑底板局部左右、离板高度和前后距离。底板局部 Y 负值表示离板向上。"));unlink->setToolTip(s8("解除持续关系，保留当前求值的世界位置、旋转和实际尺寸。存在受影响动画时须明确清除或取消，整次操作可撤销。"));pixelSize->setToolTip(s8("把当前有效裁切矩形的像素宽高设为世界宽高；不再按深度补偿尺寸。之后移动 Z 只移动物体。"));
    connect(viewChoice,&QComboBox::currentIndexChanged,this,[this](int i){preview->view=i;preview->update();});connect(layerChoice,&QComboBox::currentIndexChanged,this,[this](int i){if(syncing||i<0)return;if(preview->select)preview->select(layerChoice->itemData(i).toInt());});
    connect(roleChoice,&QComboBox::currentIndexChanged,this,[this]{if(syncing)return;changedDraft();populateReferences();updateAvailability();});connect(referenceChoice,&QComboBox::currentIndexChanged,this,[this]{if(!syncing){changedDraft();updateAvailability();}});connect(fitChoice,&QComboBox::currentIndexChanged,this,[this]{if(!syncing)changedDraft();});connect(persistent,&QCheckBox::toggled,this,[this]{if(!syncing)changedDraft();});for(auto*f:{worldWidth,worldHeight,depth,anchorU,anchorV})connect(f,&QDoubleSpinBox::valueChanged,this,[this]{if(!syncing)changedDraft();});
    connect(align,&QPushButton::clicked,this,[this]{if(prepare()){previewing=true;preview->model=draft;preview->update();showActual(draft);if(previewDocument)previewDocument(draft);state->setText(s8("预览中；应用后保存，取消可恢复。"));}});
    connect(applyButton,&QPushButton::clicked,this,[this]{if(!prepare())return;const auto next=draft;cancelCurrentPreview();dirty=false;pixelSizing=false;clearApproved=false;if(applyDocument)applyDocument(next);});
    connect(cancelButton,&QPushButton::clicked,this,[this]{cancelCurrentPreview();dirty=false;pixelSizing=false;clearApproved=false;loadFields();showActual(baseline);state->clear();});
    connect(unlink,&QPushButton::clicked,this,[this]{if(!prepare(true))return;const auto next=draft;cancelCurrentPreview();dirty=false;if(applyDocument)applyDocument(next);});
    connect(pixelSize,&QPushButton::clicked,this,[this]{if(selected<0)return;worldWidth->setValue(0);worldHeight->setValue(0);pixelSizing=true;changedDraft();});
    connect(expand,&QPushButton::toggled,this,[this](bool on){body->setVisible(on&&!floating);expand->setText(QString::fromUtf8(on?"▾ 空间装配与插片（进阶）":"▸ 空间装配与插片（进阶）"));});
    expand->setChecked(false);
    connect(popout,&QPushButton::clicked,this,[this]{if(floating)reattach();else detach();});
}
StructurePanel::~StructurePanel(){cancelCurrentPreview();if(floating){floating->removeEventFilter(this);delete floating;floating=nullptr;}}
void StructurePanel::cancelCurrentPreview(){if(previewing&&cancelPreview)cancelPreview();previewing=false;preview->model=baseline;preview->selected=selected;preview->update();}
void StructurePanel::changedDraft(){dirty=true;clearApproved=false;cancelCurrentPreview();state->setStyleSheet("color:#a4c8ed;");state->setText(s8("草稿；预览或应用后生效。"));updateAvailability();}
void StructurePanel::refresh(const spatial::StageModel&m,int index){
    const auto id=index>=0&&size_t(index)<m.layers.size()?m.layers[size_t(index)].instanceId:std::string{};
    if(id!=selectedId){cancelCurrentPreview();dirty=false;pixelSizing=false;clearApproved=false;selectedId=id;}baseline=m;selected=index>=0&&size_t(index)<m.layers.size()?index:-1;
    syncing=true;{QSignalBlocker b(layerChoice);layerChoice->clear();for(size_t i=0;i<m.layers.size();++i)layerChoice->addItem(QString::number(i+1)+" "+QString::fromStdString(spatial::layerDisplayName(m.layers[i])),int(i));layerChoice->setCurrentIndex(selected);}syncing=false;
    if(!dirty)loadFields();else updateAvailability();preview->selected=selected;if(!previewing){preview->model=m;showActual(m);}preview->update();
}
void StructurePanel::populateReferences(){
    using namespace spatial;const bool was=syncing;syncing=true;const auto old=referenceChoice->currentData().toString();referenceChoice->clear();referenceChoice->addItem(s8("未指定（自由放置）"),QString());const auto role=SurfaceRole(roleChoice->currentIndex());
    for(size_t i=0;i<baseline.layers.size();++i){if(int(i)==selected)continue;const auto&l=baseline.layers[i];if(role==SurfaceRole::Insert?l.assembly.role!=SurfaceRole::Floor:l.assembly.role!=SurfaceRole::Background)continue;referenceChoice->addItem(QString::fromStdString(layerDisplayName(l)),QString::fromStdString(l.instanceId));}
    referenceChoice->setCurrentIndex(std::max(0,referenceChoice->findData(old)));referenceLabel->setText(s8(role==SurfaceRole::Insert?"所属底板":"参考背景板"));syncing=was;
}
void StructurePanel::loadFields(){
    syncing=true;if(selected>=0){const auto&a=baseline.layers[size_t(selected)].assembly;roleChoice->setCurrentIndex(int(a.role));populateReferences();const auto id=QString::fromStdString(a.parentInstanceId);int row=referenceChoice->findData(id);if(row<0&&!id.isEmpty()){referenceChoice->addItem(s8("[参考无效，请重新选择]"),id);row=referenceChoice->count()-1;}referenceChoice->setCurrentIndex(std::max(0,row));persistent->setChecked(a.maintainConnection);worldWidth->setValue(a.worldWidth);worldHeight->setValue(a.worldHeight);depth->setValue(a.depth);anchorU->setValue(a.anchorU);anchorV->setValue(a.anchorV);fitChoice->setCurrentIndex(a.coverTexture?0:1);}syncing=false;updateAvailability();
}
void StructurePanel::updateAvailability(){
    using namespace spatial;const bool valid=selected>=0&&size_t(selected)<baseline.layers.size();const bool editable=valid&&!baseline.layers[size_t(selected)].locked;const auto role=SurfaceRole(std::max(0,roleChoice->currentIndex()));const bool insert=role==SurfaceRole::Insert;const bool box=role==SurfaceRole::Floor||role==SurfaceRole::Ceiling||role==SurfaceRole::LeftWall||role==SurfaceRole::RightWall;
    for(QWidget*w:std::initializer_list<QWidget*>{roleChoice,referenceChoice,persistent,worldWidth,worldHeight,depth,anchorU,anchorV,fitChoice,pixelSize,align,applyButton})w->setEnabled(editable);
    referenceChoice->setEnabled(editable&&(insert||box));persistent->setEnabled(editable&&(insert||box));depth->setEnabled(editable&&box);anchorU->setEnabled(editable&&insert);anchorV->setEnabled(editable&&insert);unlink->setEnabled(editable&&!baseline.layers[size_t(selected)].assembly.parentInstanceId.empty());cancelButton->setEnabled(dirty||previewing);align->setEnabled(editable);applyButton->setEnabled(editable&&dirty);
    // Both panel dimensions are resolved from the reference edge and depth.
    const bool joined=box&&!referenceChoice->currentData().toString().isEmpty();worldWidth->setEnabled(editable&&!joined);worldHeight->setEnabled(editable&&!joined);pixelSize->setEnabled(editable&&!joined);
    const auto dimensionHelp=joined?s8("接边尺寸由参考面和进深决定，解除关系后可编辑世界宽高"):s8("设置缩放为1时的世界宽高；自动使用素材有效像素尺寸。缩放和动画仍作用于此尺寸。");worldWidth->setToolTip(dimensionHelp);worldHeight->setToolTip(dimensionHelp);
    if(!valid){actual->setText(s8("选择一个导入图层以设置空间装配。"));state->clear();}else if(!editable)state->setText(s8("图层已锁定；先在时间轴解锁。"));
}
void StructurePanel::showActual(const spatial::StageModel&m){
    if(selected<0||size_t(selected)>=m.layers.size())return;const auto e=spatial::evaluateSceneAt(m,spatial::toTime(m.timelinePosition),structureSizes(m),m.timelinePreview||m.playing);if(size_t(selected)>=e.surfaces.size())return;const auto&s=e.surfaces[size_t(selected)];const auto&l=m.layers[size_t(selected)];const bool bound=!l.assembly.parentInstanceId.empty();const auto space=bound?(l.assembly.role==spatial::SurfaceRole::Insert?s8(" · 动画参数为底板局部坐标（Y负值向上）"):s8(" · 接边姿态由参考面求解；解除后可编辑")):s8(" · 动画参数为世界坐标");actual->setText(s8("世界位置（只读） ")+QString("X %1  Y %2  Z %3\n").arg(s.plane.position.x,0,'f',2).arg(s.plane.position.y,0,'f',2).arg(s.plane.position.z,0,'f',2)+s8("实际世界尺寸 ")+QString("%1 × %2").arg(s.worldWidth,0,'f',2).arg(s.worldHeight,0,'f',2)+space);
    if(!s.valid){state->setStyleSheet("color:#ff8989;");state->setText(QString::fromStdString(s.error));}
}
bool StructurePanel::clearAnimationPrompt(const std::vector<size_t>&indices){
    QStringList affected;for(auto i:indices){const auto&l=baseline.layers[i];for(const auto&p:l.animation)if((spatialTrack(p.first)||p.first=="sx"||p.first=="sy")&&!p.second.keys().empty()){if(p.second.locked){state->setText(s8("受影响空间轨已锁定；先解锁。"));return false;}affected<<QString::fromStdString(spatial::layerDisplayName(l))+": "+QString::fromStdString(p.first);}if(l.orbit.enabled)affected<<QString::fromStdString(l.label)+s8("：环绕");for(const auto&b:baseline.motionBlocks)if(b.targetId==l.instanceId)affected<<QString::fromStdString(l.label)+s8("：模板运动");}
    if(affected.isEmpty())return true;QMessageBox box(QMessageBox::Question,s8("装配变更影响动画空间"),s8("位置和旋转将进入新的坐标空间。清除以下受影响的新版空间轨，或取消本次装配：\n")+affected.join("\n"),QMessageBox::NoButton,this);box.setObjectName("spatial.assembly-reset-tracks370");auto*cancel=box.addButton(s8("取消装配"),QMessageBox::RejectRole);auto*clear=box.addButton(s8("清除受影响轨并继续"),QMessageBox::AcceptRole);box.setDefaultButton(cancel);box.exec();return box.clickedButton()==clear;
}
bool StructurePanel::prepare(bool detaching){
    using namespace spatial;if(selected<0||size_t(selected)>=baseline.layers.size()||baseline.layers[size_t(selected)].locked)return false;const auto i=size_t(selected);const auto role=SurfaceRole(roleChoice->currentIndex());const auto parent=referenceChoice->isEnabled()?referenceChoice->currentData().toString().toStdString():std::string{};const auto&old=baseline.layers[i].assembly;const bool changing=detaching||old.parentInstanceId!=parent||old.role!=role||old.maintainConnection!=persistent->isChecked();if(changing&&!clearApproved){if(!clearAnimationPrompt({i}))return false;clearApproved=true;}
    draft=baseline;auto&a=draft.layers[i].assembly;if(!detaching){a.worldWidth=worldWidth->value();a.worldHeight=worldHeight->value();a.depth=depth->value();a.anchorU=anchorU->value();a.anchorV=anchorV->value();a.coverTexture=fitChoice->currentIndex()==0;a.maintainConnection=persistent->isChecked();if(pixelSizing){auto&l=draft.layers[i];l.plane.scaleX=l.plane.scaleY=1;l.followSourceSize=false;l.boundsType=0;}}
    const auto sizes=structureSizes(baseline);const auto error=detaching?detachLayer(draft,i,toTime(baseline.timelinePosition),sizes,changing):attachLayer(draft,i,parent,role,toTime(baseline.timelinePosition),sizes,changing);if(!error.empty()){state->setStyleSheet("color:#ff8989;");state->setText(QString::fromStdString(error));return false;}state->setStyleSheet("color:#a4c8ed;");return true;
}
void StructurePanel::detach(){
    if(floating)return;floating=new QDialog(this,Qt::Window);floating->setObjectName("spatial.structure-float33");floating->setWindowTitle(QString::fromUtf8("Spatial FX · 图层结构"));floating->setAttribute(Qt::WA_DeleteOnClose,false);
    auto*layout=new QVBoxLayout(floating);auto*back=new QPushButton(QString::fromUtf8("↙ 收回时间轴下方"));back->setObjectName("spatial.structure-return33");back->setToolTip(popout->toolTip());layout->addWidget(back);layout->addWidget(content,1);preview->setMaximumHeight(QWIDGETSIZE_MAX);
    connect(back,&QPushButton::clicked,this,[this]{reattach();});floating->installEventFilter(this);installHoverHelp(floating);floating->resize(720,760);body->hide();popout->setText(QString::fromUtf8("↙ 收回"));floating->show();
}
void StructurePanel::reattach(){
    if(!floating)return;auto*window=floating;floating=nullptr;window->removeEventFilter(this);bodyLayout->addWidget(content);preview->setMaximumHeight(220);expand->setChecked(true);body->show();content->show();popout->setText(QString::fromUtf8("↗ 独立窗口"));window->hide();window->deleteLater();
}
bool StructurePanel::eventFilter(QObject*o,QEvent*e){
    if(o==floating&&e->type()==QEvent::Close){static_cast<QCloseEvent*>(e)->ignore();reattach();return true;}return QWidget::eventFilter(o,e);
}
