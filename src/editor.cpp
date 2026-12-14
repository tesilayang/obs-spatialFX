#include "editor.hpp"
#include <QMenu>
#include <QUuid>
#include "widgets.hpp"
#include "audio/beat_analyzer.hpp"
#include "presets/presets.hpp"
#include <obs-frontend-api.h>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QToolButton>
#include <QTabWidget>
#include <QTimer>
#include <QSlider>
#include <QGroupBox>
#include <QPainter>
#include <cmath>
using namespace spatial;
namespace {
bool resetLocked(const StageModel&m,int h){if(objectLocked(m,h))return true;for(const auto&c:objectAnimation(m,h))if(c.second.locked)return true;return false;}
QString u(const char*s){return QString::fromUtf8(s);}void set(QDoubleSpinBox*f,double x){QSignalBlocker b(f);f->setValue(x);if(auto*r=dynamic_cast<NumericSlider*>(f->parentWidget()))r->refresh();}
QDoubleSpinBox*num(const char*name,double lo,double hi,int decimals=6){auto*f=new QDoubleSpinBox;f->setObjectName(name);f->setRange(lo,hi);f->setDecimals(decimals);f->setSingleStep(.01);f->setKeyboardTracking(false);f->setButtonSymbols(QAbstractSpinBox::NoButtons);return f;}
QPushButton*button(QHBoxLayout*l,const char*text,const char*name){
 auto*b=new QPushButton(u(text));b->setObjectName(name);
 b->setStyleSheet("QPushButton { min-width:0; padding:2px 3px; min-height:24px; }");
 b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);l->addWidget(b);return b;
}
class StatusLabel final:public QLabel {
public:StatusLabel(){setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);setMinimumWidth(0);setTextFormat(Qt::PlainText);}
protected:void paintEvent(QPaintEvent*)override{QPainter p(this);p.setPen(palette().color(foregroundRole()));p.drawText(contentsRect(),Qt::AlignLeft|Qt::AlignVCenter,fontMetrics().elidedText(text(),Qt::ElideRight,contentsRect().width()));}
};}
CameraEditor::CameraEditor(StageModel*m,QWidget*parent,bool cameraOnly):QWidget(parent),model(m){
 setObjectName("spatial.camera-editor32");auto*column=new QVBoxLayout(this);column->setContentsMargins(4,6,4,4);column->setSpacing(5);

 importForm=new QFormLayout;importForm->setContentsMargins(0,0,0,0);column->addLayout(importForm);
 objectChoice=new QComboBox;objectChoice->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);objectChoice->setObjectName("spatial.editor-object");column->addWidget(objectChoice);connect(objectChoice,&QComboBox::currentIndexChanged,this,[this](int i){if(!syncing&&i>=0){timeline->selection.clear();selectObject(objectChoice->itemData(i).toInt());}});
 auto*actions=new QHBoxLayout;actions->setSpacing(4);auto*rec=button(actions,"◆ 记录","spatial.record32"),*del=button(actions,"删除帧","spatial.delete32"),*go=button(actions,"▶ 播放","spatial.play32"),*stop=button(actions,"Ⅱ 暂停","spatial.pause32"),*start=button(actions,"|◀ 开头","spatial.start32");
 connect(rec,&QPushButton::clicked,this,[this]{record();});connect(del,&QPushButton::clicked,this,[this]{removeKeys();});connect(go,&QPushButton::clicked,this,[this]{play();});connect(stop,&QPushButton::clicked,this,[this]{pause();});connect(start,&QPushButton::clicked,this,[this]{seek(0);});
 auto*resets=new QHBoxLayout;resets->setSpacing(4);resetCurrent=button(resets,"复位当前图层","spatial.reset-current32");auto*all=button(resets,"复位所有图层","spatial.reset-all32");removeObject=button(resets,"移除对象","spatial.remove-object33");auto*un=button(resets,"撤销","spatial.undo32"),*re=button(resets,"重做","spatial.redo32");if(!cameraOnly)column->addLayout(resets);connect(resetCurrent,&QPushButton::clicked,this,[this]{reset(false);});connect(all,&QPushButton::clicked,this,[this]{reset(true);});connect(removeObject,&QPushButton::clicked,this,[this]{deleteTimelineObject();});connect(un,&QPushButton::clicked,this,[this]{undo();});connect(re,&QPushButton::clicked,this,[this]{redo();});
 auto*top=new QWidget;auto*topLayout=new QVBoxLayout(top);topLayout->setContentsMargins(0,0,0,0);topLayout->setSpacing(4);timeline=new TimelineWidget(model);timeline->cameraOnly=cameraOnly;
auto*tracks=new QGridLayout;tracks->setSpacing(0);tracks->addWidget(timeline,0,0);tracks->addWidget(timeline->vertical,0,1);tracks->addWidget(timeline->horizontal,1,0);tracks->setColumnStretch(0,1);topLayout->addLayout(tracks);previewLayout=new QVBoxLayout;previewLayout->setContentsMargins(0,0,0,0);column->addWidget(top);timeline->reorder=[this](int from,int to){reorderLayer(from,to);};timeline->select=[this](int o,std::string p){selectObject(o,p);keySelection();};timeline->seek=[this](TimeUs t){seek(t);};timeline->move=[this](const auto&refs,TimeUs d){moveKeys(refs,d);};timeline->remove=[this]{if(!timeline->selection.empty())removeKeys();};
 timeline->removeLayer=[this](const std::string&id){
  if(active>=0&&size_t(active)<model->layers.size()&&model->layers[active].instanceId==id)deleteTimelineObject();
 };timeline->record=[this]{record();};timeline->copy=[this]{copyKeys();};timeline->paste=[this]{pasteKeys();};
 column->addLayout(actions);
 if(cameraOnly)column->addLayout(resets);
 auto*lower=new QWidget;auto*lc=new QVBoxLayout(lower);lc->setContentsMargins(0,0,0,0);lc->setSpacing(4);column->addWidget(lower);
 auto*view=new QHBoxLayout;view->setSpacing(3);view->setObjectName("spatial.timeline-tools32");
 auto*times=new QHBoxLayout;times->setSpacing(4);lc->addLayout(times);
 playhead=num("spatial.playhead32",0,double(INT64_MAX/1000000));
 destination=num("spatial.destination381",0,playhead->maximum());
 playhead->setPrefix(u("当前 "));destination->setPrefix(u("目标 "));
 for(auto*box:{playhead,destination}){
  box->setSuffix(u(" 秒"));box->setMinimumWidth(box->fontMetrics().horizontalAdvance(u("当前 0.000000 秒"))+14);box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);times->addWidget(box,1);
 }
 destination->setToolTip(u("输入目标秒数，不移动播放头。"));
 moveTo=button(times,"移动关键帧","spatial.move-key381");
 moveTo->setToolTip(u("移动播放头处的关键帧。对象行移动同一时刻的整组帧，参数行只移动该参数。锁定或目标已有帧时保留原位。"));
 connect(moveTo,&QPushButton::clicked,this,[this]{
  const auto refs=keysAtPointer();if(refs.empty())return;
  moveKeys(refs,toTime(destination->value())-refs.front().time);
 });
 auto tool=[&](const char*icon,const char*name,const char*help){auto*b=button(view,icon,name);b->setMinimumWidth(21);b->setMaximumWidth(28);b->setStyleSheet("QPushButton { padding: 0px; }");b->setToolTip(u(help));b->setAccessibleName(u(help));return b;};
 auto*previous=tool("◀│","spatial.previous-key32","定位到上一关键帧：已选具体参数时只查该参数，否则查当前对象的全部参数。不会修改关键帧。"),*next=tool("│▶","spatial.next-key32","定位到下一关键帧：已选具体参数时只查该参数，否则查当前对象的全部参数。不会修改关键帧。");
 positionLock=tool("🔓","spatial.position-lock32","锁定 / 解锁关键帧位置：开启后，时间轴拖动、曲线左右拖动和关键帧秒数输入均不能改变已有帧的时间。仍可改数值、调整缓动和记录 / 删除关键帧；与锁定整个对象不同。");positionLock->setCheckable(true);
 autoKey=tool("◆+","spatial.auto-key32","自动关键帧：非0秒修改参数时自动记录，并保留0秒初值。关闭后已动画参数只能修改当前已有帧。0秒修改未动画参数会更新初值；已动画参数会更新或新建0秒帧。");autoKey->setCheckable(true);
 auto*minus=tool("−","spatial.zoom-out32","缩小时间轴：扩大可见时间范围，关键帧时间保持不变。Ctrl+滚轮可围绕鼠标缩放。"),*plus=tool("+","spatial.zoom-in32","放大时间轴：缩小可见时间范围，关键帧时间保持不变。"),*fit=tool("⛶","spatial.fit32","显示全部关键帧，最小显示6秒。只改变视口，不拉伸动画。"),*follow=tool("◎","spatial.follow32","让当前播放头回到可见时间范围。"),*left=tool("←","spatial.pan-left32","向左移动半个时间窗口。也可中键拖动或Alt+滚轮平移。"),*right=tool("→","spatial.pan-right32","向右移动半个时间窗口。不会改变任何关键帧时间。");
 auto*snap=tool("⌗","spatial.snap32","帧吸附：时间轴拖动和打点定位到OBS当前帧率的帧边界。关闭可精确定位子帧；音频候选保留原始子帧精度。");snap->setCheckable(true);snap->setChecked(true);lc->addLayout(view);
 connect(previous,&QPushButton::clicked,this,[this]{navigateCurrent(false);});connect(next,&QPushButton::clicked,this,[this]{navigateCurrent(true);});
 connect(positionLock,&QPushButton::toggled,this,[this](bool on){if(syncing)return;model->keyPositionsLocked=on;apply();});connect(autoKey,&QPushButton::toggled,this,[this](bool on){if(syncing)return;model->autoKey=on;apply();});
 connect(playhead,&QDoubleSpinBox::valueChanged,this,[this](double t){if(!syncing){timeline->selection.clear();seek(toTime(t));}});connect(minus,&QPushButton::clicked,this,[this]{timeline->zoom(1.5);});connect(plus,&QPushButton::clicked,this,[this]{timeline->zoom(1/1.5);});connect(fit,&QPushButton::clicked,this,[this]{timeline->fit();});connect(follow,&QPushButton::clicked,this,[this]{timeline->reveal(model->timelinePosition);});connect(left,&QPushButton::clicked,this,[this]{timeline->pan(-timeline->viewSpan*.5);});connect(right,&QPushButton::clicked,this,[this]{timeline->pan(timeline->viewSpan*.5);});connect(snap,&QPushButton::toggled,this,[this](bool b){timeline->snapping=b;});
 state=new StatusLabel;state->setObjectName("spatial.edit-state32");length=new QLabel;length->setObjectName("spatial.length32");
 auto*modes=new QHBoxLayout;modes->setSpacing(5);modes->addWidget(state,1);lock=new QCheckBox(u("锁定对象"));lock->setObjectName("spatial.lock32");modes->addWidget(lock);auto*loop=new QCheckBox(u("循环"));loop->setObjectName("spatial.loop32");loop->setChecked(model->loop);modes->addWidget(loop);auto*speed=num("spatial.speed32",.05,10,2);speed->setPrefix(u("速度×"));speed->setValue(model->animationSpeed);speed->setFixedWidth(88);modes->addWidget(speed);lc->addLayout(modes);connect(loop,&QCheckBox::toggled,this,[this](bool b){if(!syncing){model->loop=b;apply();}});connect(speed,&QDoubleSpinBox::valueChanged,this,[this](double v){if(!syncing){model->animationSpeed=v;apply();}});
 connect(lock,&QCheckBox::toggled,this,[this](bool b){if(syncing)return;remember();setObjectLocked(*model,active,b);apply();});
 auto*tab=new ContentTabs;lc->addWidget(tab);auto*props=new QWidget;auto*form=new QFormLayout(props);form->setContentsMargins(6,4,6,4);form->setVerticalSpacing(3);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);tab->setObjectName("spatial.inspector-tabs32");tab->addTab(props,u("参数"));
 orbitMode=new QCheckBox(u("围绕目标移动中心"));orbitMode->setObjectName("spatial.orbit32");form->addRow(orbitMode);connect(orbitMode,&QCheckBox::toggled,this,[this](bool b){if(syncing||active<=-2||objectLocked(*model,active))return;remember();model->playing=false;auto&o=active==-1?model->cameraOrbit:model->layers[size_t(active)].orbit;auto e=evaluateSceneAt(*model,toTime(model->timelinePosition),{},model->timelinePreview);Vec3 p=active==-1?e.camera.position:e.authoring[size_t(active)].plane.position;if(b){Vec3 target=active==-1?model->target:Vec3{o.x,o.y,o.z};auto d=sub(p,target);o.radius=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);o.pitch=o.radius>1e-8?std::asin(std::clamp(d.y/o.radius,-1.0,1.0))*180/pi:0;o.yaw=std::atan2(-d.x,-d.z)*180/pi;for(const char*id:{"x","y","z","radius","yaw","pitch"})objectAnimation(*model,active)[id].enabled=false;}else{setBaseValue(*model,active,"x",p.x);setBaseValue(*model,active,"y",p.y);setBaseValue(*model,active,"z",p.z);for(const char*id:{"radius","yaw","pitch"})objectAnimation(*model,active)[id].enabled=false;}o.enabled=b;apply();});
 lookAt=new QCheckBox(u("相机看向目标"));lookAt->setObjectName("spatial.look-at32");form->addRow(lookAt);connect(lookAt,&QCheckBox::toggled,this,[this](bool b){if(!syncing){remember();model->lookAtTarget=b;apply();}});
 auto*resetObject=new QPushButton(u("复位相机 / 全画面合成"));resetObject->setObjectName("spatial.reset-object32");form->addRow(resetObject);connect(resetObject,&QPushButton::clicked,this,[this]{if((active!=-1&&active!=-2)||resetLocked(*model,active)){if(message)message(u("对象或参数轨已锁定，先解锁再复位。"),true);return;}QMessageBox b(QMessageBox::Question,u("确认复位"),u("复位当前相机或全画面合成，并清除其动画？可撤销。"),QMessageBox::Ok|QMessageBox::Cancel,this);b.setDefaultButton(QMessageBox::Cancel);if(b.exec()!=QMessageBox::Ok)return;remember();if(active==-1){model->camera={};model->cameraAnimation.clear();model->cameraOrbit={};model->target={};model->lookAtTarget=false;}else{model->compositeAnimation.clear();model->outputScaleX=model->outputScaleY=model->outputOpacity=1;}model->playing=false;apply();});
 scaleLock=new QCheckBox(u("等比缩放"));scaleLock->setObjectName("spatial.scale-lock32");scaleLock->setToolTip(u("同时修改水平和垂直缩放。两条参数轨都遵守对象锁、轨道锁和自动关键帧开关；任一轴在当前位置不能编辑时取消整次修改。"));
 auto*orientation=new QWidget;auto*orientationRow=new QHBoxLayout(orientation);orientationRow->setContentsMargins(0,0,0,0);orientationRow->setSpacing(8);orientationRow->addWidget(scaleLock);facing=new QCheckBox(u("始终朝向摄像机"));facing->setObjectName("spatial.camera-facing371");facing->setToolTip(u("根据摄像机位置到图层最终中心的连线自动转向，镜头平移也会生效。旋转参数叠加额外偏移；插片保留脚底锚点与所属底板的关系。持续接边面须先解除关系。"));orientationRow->addWidget(facing);orientationRow->addStretch();form->addRow(orientation);
 facingAxes=new QWidget;auto*axes=new QHBoxLayout(facingAxes);axes->setContentsMargins(0,0,0,0);axes->setSpacing(8);facingPitch=new QCheckBox(u("跟随俯仰 X"));facingYaw=new QCheckBox(u("跟随偏航 Y"));facingRoll=new QCheckBox(u("跟随翻滚 Z"));facingPitch->setObjectName("spatial.facing-pitch371");facingYaw->setObjectName("spatial.facing-yaw371");facingRoll->setObjectName("spatial.facing-roll371");
 for(auto*w:{facingPitch,facingYaw,facingRoll})axes->addWidget(w);axes->addStretch();form->addRow(facingAxes);
 facingPitch->setToolTip(u("自动计算上下俯仰，原X旋转作为额外偏移。关闭后仅保留手动X旋转与关键帧。"));facingYaw->setToolTip(u("自动计算左右转向，原Y旋转作为额外偏移。仅开启此轴可让人物站直并左右跟随。"));facingRoll->setToolTip(u("参考摄像机上方向计算绕视线的翻滚，原Z旋转作为额外偏移。关闭后不自动跟随镜头翻滚。"));
 for(auto*w:{facing,facingPitch,facingYaw,facingRoll})connect(w,&QCheckBox::toggled,this,[this](bool){if(syncing||active<0||objectLocked(*model,active))return;auto&b=model->layers[size_t(active)].assembly;if(!b.parentInstanceId.empty()&&b.role!=SurfaceRole::Insert)return;remember();b.facing={facing->isChecked(),facingPitch->isChecked(),facingYaw->isChecked(),facingRoll->isChecked()};model->playing=false;apply();});
 auto*gg=new QWidget;geometryGroup=gg;auto*gf=new QFormLayout(gg);gf->setContentsMargins(0,0,0,0);gf->setVerticalSpacing(3);geometryVisible=new QCheckBox(u("显示 / 启用此程序图形"));geometryVisible->setObjectName("spatial.geometry-visible36");geometryVisible->setToolTip(u("关闭时装饰绘制和此图形的裁切遮罩同时停止；重新开启可恢复。"));gf->addRow(geometryVisible);geometryDepth=num("spatial.geometry-depth36",-100000,100000,2);auto*gd=new NumericSlider(geometryDepth,false);gd->setSliderRange(-32,32);gf->addRow(u("同深度顺序"),gd);form->addRow(gg);
 connect(geometryVisible,&QCheckBox::toggled,this,[this](bool on){if(syncing||!geometryObject(active)||objectLocked(*model,active))return;remember();auto&g=model->geometries[size_t(-3-active)];g.visible=g.enabled=on;apply();});
 connect(geometryDepth,&QDoubleSpinBox::valueChanged,this,[this](double v){if(syncing||!geometryObject(active)||objectLocked(*model,active))return;remember("geometry-depth");model->geometries[size_t(-3-active)].depthOrder=int(std::round(v));apply();});
 auto*orbitBox=new QGroupBox(u("摄像机环绕"));orbitBox->setObjectName("spatial.orbit-group32");orbitBox->setToolTip(u("仅勾选“围绕目标移动中心”后生效。环绕半径为到目标的距离，水平角与俯仰角改变摄像机中心绕目标的位置，不是素材自转。"));orbitGroup=orbitBox;auto*orbitForm=new QFormLayout(orbitBox);orbitForm->setContentsMargins(6,4,6,4);orbitForm->setVerticalSpacing(3);
 auto*parameterBox=new QWidget;parametersForm=new QFormLayout(parameterBox);parametersForm->setContentsMargins(0,0,0,0);parametersForm->setVerticalSpacing(3);parametersForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form->addRow(parameterBox);orbitFieldsForm=orbitForm;
 form->addRow(orbitBox);auto*layerProperties=new QWidget;layerProperties->setObjectName("spatial.layer-properties33");layerPropertiesForm=new QFormLayout(layerProperties);layerPropertiesForm->setContentsMargins(0,0,0,0);layerPropertiesForm->setVerticalSpacing(3);layerPropertiesForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form->addRow(layerProperties);
 auto*curvePage=new QWidget;auto*cf=new QFormLayout(curvePage);cf->setContentsMargins(6,4,6,4);cf->setVerticalSpacing(3);cf->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
 curveChoice=new QComboBox;curveChoice->setObjectName("spatial.curve-parameter32");curveChoice->setToolTip(u("选择要编辑的参数曲线。只显示当前对象的可用参数；名称后的◆表示已有关键帧。记录整组关键帧后会自动选择有动画的参数。"));cf->addRow(u("参数"),curveChoice);
 curve=new CurveWidget;cf->addRow(curve);segmentLabel=new QLabel;segmentLabel->setObjectName("spatial.curve-segment32");cf->addRow(u("当前区间"),segmentLabel);
 keyTime=num("spatial.selected-time32",0,double(INT64_MAX/1000000));keyValue=num("spatial.selected-value32",-100000,100000,6);cf->addRow(u("关键帧 / 秒"),keyTime);cf->addRow(u("关键帧 / 数值"),keyValue);
 interpolation=new QComboBox;interpolation->setObjectName("spatial.interpolation32");for(auto pair:{std::pair<const char*,int>{"线性",0},{"缓入",3},{"缓出",4},{"缓入缓出",5},{"保持",6},{"贝塞尔",7},{"三次缓入缓出",2}})interpolation->addItem(u(pair.first),pair.second);cf->addRow(u("区间插值"),interpolation);
 auto*advanced=new QGroupBox(u("手柄数值"));advanced->setCheckable(true);advanced->setChecked(false);auto*advancedLayout=new QVBoxLayout(advanced);auto*handleFields=new QWidget;auto*hf=new QFormLayout(handleFields);hf->setContentsMargins(2,2,2,2);hf->setVerticalSpacing(3);advancedLayout->addWidget(handleFields);handleFields->hide();connect(advanced,&QGroupBox::toggled,handleFields,&QWidget::setVisible);
 outX=num("spatial.out-x32",0,100,2);outY=num("spatial.out-y32",-100000,100000,4);inX=num("spatial.in-x32",0,100,2);inY=num("spatial.in-y32",-100000,100000,4);outX->setSuffix("%");inX->setSuffix("%");hf->addRow(u("出点时间"),outX);hf->addRow(u("出点数值"),outY);hf->addRow(u("入点时间"),inX);hf->addRow(u("入点数值"),inY);cf->addRow(advanced);
 rotationMode=new QComboBox;rotationMode->addItem(u("保留圈数"),false);rotationMode->addItem(u("最短路径"),true);rotationMode->setObjectName("spatial.rotation-mode32");cf->addRow(u("旋转路径"),rotationMode);
 tab->addTab(curvePage,u("关键帧 / 曲线"));
 connect(curveChoice,&QComboBox::currentIndexChanged,this,[this](int i){if(syncing||i<0)return;activeParameter=curveChoice->itemData(i).toString().toStdString();timeline->parameter=activeParameter;timeline->selection.clear();keySelection();timeline->update();});
 for(auto*f:{keyTime,keyValue})connect(f,&QDoubleSpinBox::editingFinished,this,[this]{if(!syncing)changeKey();});for(auto*f:{outX,outY,inX,inY})connect(f,&QDoubleSpinBox::editingFinished,this,[this]{if(!syncing)changeSegment();});connect(interpolation,&QComboBox::currentIndexChanged,this,[this]{if(!syncing)changeSegment();});
 connect(rotationMode,&QComboBox::currentIndexChanged,this,[this](int i){if(syncing||curveParameter.empty()||objectLocked(*model,active))return;auto&c=objectAnimation(*model,active)[curveParameter];if(c.locked)return;remember();c.shortest=i==1;apply();});
 curve->selectKey=[this](TimeUs t){activeParameter=curveParameter;timeline->parameter=activeParameter;timeline->selection={{active,activeParameter,t}};seek(t);};curve->editKey=[this](TimeUs old,AnimKey key){editCurveKey(old,key);};
 curve->handles=[this](AnimKey a,AnimKey b){if(curveParameter.empty()||objectLocked(*model,active))return;auto&c=objectAnimation(*model,active)[curveParameter];if(c.locked)return;remember();c.put(a);c.put(b);apply();};
 auto*extra=new QWidget;auto*af=new QFormLayout(extra);af->setContentsMargins(6,4,6,4);af->setVerticalSpacing(3);initAudio(af);tab->addTab(extra,u("额外功能 · 节拍"));tab->setStyleSheet("QPushButton { padding: 2px 5px; min-height: 22px; } QDoubleSpinBox, QComboBox, QLineEdit { padding-top: 1px; padding-bottom: 1px; min-height: 22px; } QCheckBox { padding-top: 0px; padding-bottom: 0px; min-height: 20px; }");tab->watchPages();column->addLayout(previewLayout);column->addStretch();column->setSizeConstraint(QLayout::SetMinimumSize);
 timeline->context=[this](int o,std::string p,QPoint pos){contextMenu(o,p,pos);};configureHelp();refresh();
}
CameraEditor::~CameraEditor(){cancelBake=true;if(bakeThread.joinable())bakeThread.join();stopCapture();cancelAudio=true;++audioGeneration;if(audioThread.joinable())audioThread.join();}
QString CameraEditor::objectName(int o)const{for(const auto&entry:timelineObjects(*model))if(entry.handle==o)return QString::fromStdString(entry.label);return u("对象已移除");}
QString CameraEditor::objectId(int o)const{for(const auto&entry:timelineObjects(*model))if(entry.handle==o)return QString::number(int(entry.ref.kind))+"/"+QString::fromStdString(entry.ref.owner)+"/"+QString::fromStdString(entry.ref.id);return {};}
bool CameraEditor::validParameter(int o,const std::string&p)const{return timelineParameterVisible(*model,o,p)&&objectParameter(*model,o,p).has_value();}
void CameraEditor::ensureParameterFields(){
 QString sig;for(const auto&p:timelineParameters(*model,active))sig+=QString::fromStdString(p.id)+QString::fromStdString(p.label)+QString::number(p.minimum)+"/"+QString::number(p.maximum)+";";sig+=QString::number(active==-1);if(sig==fieldsSignature)return;fieldsSignature=sig;
 fields.clear();while(parametersForm->rowCount())parametersForm->removeRow(0);while(orbitFieldsForm->rowCount())orbitFieldsForm->removeRow(0);
 for(const auto&p:timelineParameters(*model,active)){
  std::string id=p.id;auto*row=new QWidget;auto*l=new QHBoxLayout(row);l->setContentsMargins(0,0,0,0);l->setSpacing(3);auto*check=new QCheckBox;check->setObjectName("spatial.animate32."+QString::fromStdString(id));auto*val=num(("spatial.param32."+id).c_str(),p.minimum,p.maximum,2);val->setDecimals((p.discrete||p.integer)?0:2);val->setSingleStep((p.discrete||p.integer)?1:.01);auto*slider=new NumericSlider(val,false);slider->setSliderRange(p.sliderMin,p.sliderMax);if(auto*bar=slider->findChild<QSlider*>())bar->setMinimumWidth(32);val->setMinimumWidth(74);val->setMaximumWidth(90);row->setMinimumWidth(0);auto*prev=new QPushButton(u("‹")),*diamond=new QPushButton(u("◇")),*next=new QPushButton(u("›"));for(auto*b:{prev,diamond,next}){b->setFixedWidth(22);b->setStyleSheet("QPushButton { padding: 0px; }");}diamond->setObjectName("spatial.diamond32."+QString::fromStdString(id));l->addWidget(check);l->addWidget(slider,1);l->addWidget(prev);l->addWidget(diamond);l->addWidget(next);(active==-1&&(id=="radius"||id=="yaw"||id=="pitch")?orbitFieldsForm:parametersForm)->addRow(u(p.label.c_str()),row);fields[id]={row,check,val,diamond};row->setToolTip(u("滑条直接映射参数值。勾选左侧动画开关，移动播放头后点◇记录；开启自动关键帧后修改参数可直接打点。"));
  connect(check,&QCheckBox::toggled,this,[this,id](bool b){if(!syncing)enableParameter(id,b);});connect(val,&QDoubleSpinBox::valueChanged,this,[this,id](double v){if(!syncing)editValue(active,id,v);});connect(diamond,&QPushButton::clicked,this,[this,id]{activeParameter=id;record();});connect(prev,&QPushButton::clicked,this,[this,id]{navigate(id,false);});connect(next,&QPushButton::clicked,this,[this,id]{navigate(id,true);});
 }
 }
void CameraEditor::resetDocument(){timeline->selectedLayerId.clear();cancelBake=true;++bakeGeneration;++editRevision;cancelAudio=true;++audioGeneration;stopCapture();undoStates.clear();redoStates.clear();clipboard.clear();copied.clear();timeline->selection.clear();timeline->candidates.clear();timeline->viewStart=0;timeline->viewSpan=6;identity.clear();active=-1;activeParameter.clear();analysis.reset();candidateStamp.clear();lastEdit.clear();bindingSignature.clear();geometrySignature.clear();}
void CameraEditor::refresh(){
 if(syncing)return;auto objects=timelineObjects(*model);QString currentSignature;for(const auto&o:objects)currentSignature+=objectId(o.handle)+";";if(currentSignature!=bindingSignature){timeline->selectedLayerId.clear();timeline->selection.clear();clipboard.clear();copied.clear();bindingSignature=currentSignature;}const int fallback=timeline->layersOnly?(model->layers.empty()?-2:0):-1;
 int resolved=fallback;for(const auto&o:objects)if(objectId(o.handle)==identity)resolved=o.handle;if(!identity.isEmpty()){if(identity!=objectId(resolved))activeParameter.clear();active=resolved;}if(!validObject(*model,active)||(timeline->layersOnly&&active==-1)||(timeline->cameraOnly&&active!=-1))active=fallback;identity=objectId(active);
 syncing=true;{QSignalBlocker b(objectChoice);objectChoice->clear();for(const auto&o:objects)if(!(timeline->layersOnly&&o.handle==-1)&&!(timeline->cameraOnly&&o.handle!=-1))objectChoice->addItem(QString::fromStdString(o.label)+((o.ref.kind==TimelineKind::Fx||o.ref.kind==TimelineKind::Generator||o.ref.kind==TimelineKind::Widescreen)&&!o.enabled?u(" · 已停用"):QString()),o.handle);objectChoice->setCurrentIndex(objectChoice->findData(active));}
 ensureParameterFields();timeline->active=active;timeline->parameter=activeParameter;timeline->rebuild();if(layerSelected)layerSelected(active);syncing=false;refreshValues();refreshMedia();
}
void CameraEditor::refreshValues(){
 if(syncing)return;const auto*fx=timelineFx(*model,active);if(!validObject(*model,active)||(fx&&!fx->enabled)){refresh();return;}syncing=true;ensureParameterFields();TimeUs t=toTime(model->timelinePosition);auto e=evaluateSceneAt(*model,t,{},model->timelinePreview||model->playing);const auto&a=objectAnimation(*model,active);const bool geometry=geometryObject(active);geometryGroup->setVisible(geometry);if(geometry){const auto&g=model->geometries[size_t(-3-active)];geometryVisible->setChecked(g.enabled&&g.visible);set(geometryDepth,g.depthOrder);}bool locked=objectLocked(*model,active);geometryGroup->setEnabled(!locked);bool orbit=active==-1?model->cameraOrbit.enabled:active>=0?model->layers[size_t(active)].orbit.enabled:false;
 const bool isLayer=active>=0;facing->setVisible(isLayer);facingAxes->setVisible(isLayer&&model->layers[size_t(active)].assembly.facing.enabled);
 if(isLayer){const auto&b=model->layers[size_t(active)].assembly;const bool panel=!b.parentInstanceId.empty()&&b.role!=SurfaceRole::Insert;facing->setChecked(b.facing.enabled);facingPitch->setChecked(b.facing.pitch);facingYaw->setChecked(b.facing.yaw);facingRoll->setChecked(b.facing.roll);facing->setEnabled(!locked&&!panel);facingAxes->setEnabled(!locked&&!panel);}

 for(auto&pair:fields){auto&f=pair.second;const auto&id=pair.first;auto c=a.find(id);double v=evaluatedValue(*model,active,id,t,model->timelinePreview||model->playing);
  if(orbit&&(id=="x"||id=="y"||id=="z")){auto pos=active==-1?e.camera.position:e.authoring[size_t(active)].plane.position;v=id=="x"?pos.x:id=="y"?pos.y:pos.z;}
  if(active==-1&&model->lookAtTarget&&(id=="rx"||id=="ry"))v=id=="rx"?e.camera.rotation.x:e.camera.rotation.y;
  set(f.value,v);f.animated->setChecked(c!=a.end()&&c->second.enabled);f.diamond->setText(c!=a.end()&&c->second.contains(t)?u("◆"):u("◇"));bool derived=(orbit&&(id=="x"||id=="y"||id=="z"))||(active==-1&&model->lookAtTarget&&(id=="rx"||id=="ry"));if(active>=0){const auto&binding=model->layers[size_t(active)].assembly;if(!binding.parentInstanceId.empty()&&binding.role!=SurfaceRole::Insert&&id!="opacity")derived=true;}f.row->setEnabled(!locked&&!derived&&(c==a.end()||!c->second.locked));
 }
 {QSignalBlocker b(findChild<QCheckBox*>("spatial.loop32"));findChild<QCheckBox*>("spatial.loop32")->setChecked(model->loop);}set(findChild<QDoubleSpinBox*>("spatial.speed32"),model->animationSpeed);if(model->mediaLinked)set(offset,model->mediaOffset);findChild<QPushButton*>("spatial.reset-object32")->setVisible(active==-1||active==-2);layerPropertiesForm->parentWidget()->setVisible(active>=0);lock->setChecked(locked);orbitMode->setVisible(active==-1);orbitGroup->setVisible(active==-1);orbitGroup->setEnabled(active==-1&&orbit&&!locked);orbitMode->setChecked(orbit);orbitMode->setEnabled(!locked);lookAt->setVisible(active==-1);lookAt->setChecked(model->lookAtTarget);lookAt->setEnabled(!locked);scaleLock->setVisible(active>=0||geometry);resetCurrent->setEnabled(active!=-1&&active!=-2&&!locked);removeObject->setEnabled(active!=-1&&active!=-2&&!locked);set(playhead,model->timelinePosition);timeline->position=t;moveTo->setEnabled(!keysAtPointer().empty());timeline->update();{QSignalBlocker b(mediaLink);mediaLink->setChecked(model->mediaLinked);}state->setText((model->motionMigrationError.empty()?QString():QString::fromStdString(model->motionMigrationError)+" | ")+objectName(active)+u(" · 动画预览 @ ")+QString::number(model->timelinePosition,'f',3)+u(" 秒")+(locked?u(" · 已锁定"):""));length->setText(u("动画长度 ")+QString::number(toSeconds(contentEnd(*model)),'f',3)+u(" 秒"));autoKey->setChecked(model->autoKey);positionLock->setChecked(model->keyPositionsLocked);positionLock->setText(model->keyPositionsLocked?u("🔒"):u("🔓"));if(isLayer&&!e.surfaces[size_t(active)].warning.empty())state->setText(state->text()+" · "+QString::fromStdString(e.surfaces[size_t(active)].warning));state->setToolTip(state->text()+"\n"+length->text());syncing=false;keySelection();
}
void CameraEditor::selectObject(int o,const std::string&p){const auto selectedId=objectId(o);if(selectedId.isEmpty())return;active=o;identity=selectedId;activeParameter=validParameter(o,p)?p:std::string{};syncing=true;ensureParameterFields();if(layerSelected)layerSelected(o);{QSignalBlocker b(objectChoice);objectChoice->setCurrentIndex(objectChoice->findData(o));}syncing=false;timeline->active=o;timeline->parameter=activeParameter;refreshValues();}
void CameraEditor::selectLayer(int i){if(i<0||i>=int(model->layers.size())||active==i)return;selectObject(i,activeParameter);}
void CameraEditor::remember(const std::string&group){++editRevision;if(!group.empty()&&group==lastEdit&&coalesce.isValid()&&coalesce.elapsed()<300){coalesce.restart();return;}undoStates.push_back({*model,false});if(undoStates.size()>100)undoStates.erase(undoStates.begin());redoStates.clear();lastEdit=group;coalesce.restart();}
void CameraEditor::apply(){model->animationDuration=toSeconds(contentEnd(*model));if(changed)changed();refreshValues();timeline->rebuild();}
bool CameraEditor::editExternal(int o,const std::string&p,double v){
 if(syncing)return false;StageModel next=*model;std::string error;if(!writeAnimatedValue(next,o,p,v,error)){if(message)message(QString::fromStdString(error),false);return false;}remember(std::to_string(o)+p);*model=std::move(next);apply();return true;
}
void CameraEditor::editValue(int o,const std::string&p,double v){
 if(syncing||!validParameter(o,p)||objectLocked(*model,o))return;active=o;identity=objectId(o);activeParameter=p;timeline->active=o;timeline->parameter=p;timeline->selection.clear();StageModel next=*model;std::string error;if(!writeAnimatedValue(next,o,p,v,error)){if(message)message(QString::fromStdString(error),false);refreshValues();return;}
 if(scaleLock->isChecked()&&(p=="sx"||p=="sy")&&!writeAnimatedValue(next,o,p=="sx"?"sy":"sx",v,error)){if(message)message(QString::fromStdString(error),false);refreshValues();return;}
 remember(std::to_string(o)+p);*model=std::move(next);apply();
}
std::vector<KeyRef> CameraEditor::keysAtPointer()const{
 if(model->playing||model->keyPositionsLocked||objectLocked(*model,active))return {};
 const auto time=toTime(model->timelinePosition);
 const auto&tracks=objectAnimation(*model,active);
 std::vector<KeyRef> refs;
 for(const auto&[id,track]:tracks){
  if(!track.contains(time)||!validParameter(active,id)||!timelineParameterVisible(*model,active,id))continue;
  if(!activeParameter.empty()&&activeParameter!=id)continue;
  if(track.locked)return {};
  refs.push_back({active,id,time});
 }
 return refs;
}
void CameraEditor::refreshClock(){refreshValues();}
void CameraEditor::enableParameter(const std::string&p,bool on){activeParameter=p;timeline->parameter=p;timeline->selection.clear();if(objectLocked(*model,active))return;remember();auto&c=objectAnimation(*model,active)[p];if(c.locked)return;TimeUs t=toTime(model->timelinePosition);double base=baseValue(*model,active,p);if(on&&c.keys().empty()){c.put({0,base});if(t)c.put({t,base});}c.enabled=on;if(on)model->timelinePreview=true;apply();}
void CameraEditor::setKey(const std::string&p,double value){auto meta=objectParameter(*model,active,p);if(!meta)return;value=std::clamp((meta->discrete||meta->integer)?std::round(value):value,meta->minimum,meta->maximum);auto&c=objectAnimation(*model,active)[p];if(c.locked)return;TimeUs t=toTime(model->timelinePosition);if(!c.enabled&&c.keys().empty()&&t)c.put({0,baseValue(*model,active,p)});AnimKey k{t,value};if(c.contains(t))for(auto&v:c.keys())if(v.time==t){k=v;k.value=value;break;}if(meta->discrete)k.interpolation=Interpolation::Hold;c.enabled=true;c.put(k);}
void CameraEditor::record(){if(objectLocked(*model,active))return;remember();bool selected=!activeParameter.empty()&&validParameter(active,activeParameter);if(selected){double value=fields[activeParameter].value->value();setKey(activeParameter,value);timeline->selection={{active,activeParameter,toTime(model->timelinePosition)}};}else{for(const auto&p:timelineParameters(*model,active))if(fields.count(p.id))setKey(p.id,fields[p.id].value->value());}model->timelinePreview=true;apply();if(message)message(u("已记录关键帧；移动播放头后修改需要运动的参数。"),false);}
void CameraEditor::removeKeys(){std::vector<KeyRef>refs=timeline->selection;if(refs.empty()){auto&a=objectAnimation(*model,active);for(auto&v:a)if(activeParameter.empty()||v.first==activeParameter)refs.push_back({active,v.first,toTime(model->timelinePosition)});}const bool editable=std::any_of(refs.begin(),refs.end(),[&](const auto&r){if(!validParameter(r.object,r.parameter)||objectLocked(*model,r.object))return false;const auto&a=objectAnimation(*model,r.object);auto c=a.find(r.parameter);return c!=a.end()&&!c->second.locked&&c->second.contains(r.time);});if(!editable){timeline->selection.clear();return;}remember();size_t removed=0;for(auto&r:refs)if(validParameter(r.object,r.parameter)&&!objectLocked(*model,r.object)){auto&c=objectAnimation(*model,r.object)[r.parameter];if(!c.locked)removed+=c.erase(r.time)?1:0;}timeline->selection.clear();apply();if(message)message(QString::fromUtf8("已删除 %1 个关键帧。").arg(removed),removed==0);}
void CameraEditor::play(){double end=playbackEnd(*model);if(end<=0){if(message)message(u("先在两个不同时间记录关键帧，再播放。"),true);return;}if(model->timelinePosition>=end)model->timelinePosition=0;model->timelinePreview=model->playing=true;++model->playToken;syncMedia(true);if(clockChanged)clockChanged();refreshValues();}
void CameraEditor::pause(){model->playing=false;model->timelinePreview=true;syncMedia(false);if(clockChanged)clockChanged();refreshValues();}
void CameraEditor::seek(TimeUs t){model->playing=false;model->timelinePreview=true;model->timelinePosition=toSeconds(std::max(TimeUs(0),t));timeline->position=t;timeline->reveal(model->timelinePosition);syncMedia(false);seeking=true;if(clockChanged)clockChanged();seeking=false;refreshValues();}
void CameraEditor::tick(double seconds){if(model->playing&&model->mediaLinked){auto*s=obs_get_source_by_uuid(model->mediaUuid.c_str());auto state=s?obs_source_media_get_state(s):OBS_MEDIA_STATE_NONE;obs_source_release(s);if(state==OBS_MEDIA_STATE_ENDED){if(model->loop){model->timelinePosition=0;++model->playToken;syncMedia(true);if(clockChanged)clockChanged();seconds=0;}else{model->playing=false;syncMedia(false);if(clockChanged)clockChanged();}}}model->timelinePosition=seconds;timeline->position=toTime(seconds);timeline->reveal(seconds);if(seconds>=playbackEnd(*model)&&!model->loop){model->playing=false;syncMedia(false);if(clockChanged)clockChanged();}refreshValues();}
void CameraEditor::navigate(const std::string&p,bool next){activeParameter=p;const auto&a=objectAnimation(*model,active);auto i=a.find(p);if(i==a.end())return;TimeUs now=toTime(model->timelinePosition);auto&v=i->second.keys();if(next){auto it=std::upper_bound(v.begin(),v.end(),now,[](TimeUs t,auto&k){return t<k.time;});if(it!=v.end())seek(it->time);}else{auto it=std::lower_bound(v.begin(),v.end(),now,[](auto&k,TimeUs t){return k.time<t;});if(it!=v.begin())seek((it-1)->time);}timeline->reveal(model->timelinePosition);}
void CameraEditor::moveKeys(const std::vector<KeyRef>&refs,TimeUs delta){if(refs.empty()||!delta||model->keyPositionsLocked)return;StageModel next=*model;for(auto&r:refs){if(!validParameter(r.object,r.parameter)||objectLocked(next,r.object))return;auto&c=objectAnimation(next,r.object)[r.parameter];if(c.locked)return;TimeUs t=r.time+delta;bool occupied=c.contains(t)&&std::none_of(refs.begin(),refs.end(),[&](auto&x){return x.object==r.object&&x.parameter==r.parameter&&x.time==t;});if(t<0||occupied){if(message)message(u("移帧与已有帧冲突，已取消整次移动。"),true);return;}}
 std::vector<AnimKey> values;for(auto&r:refs){auto&c=objectAnimation(next,r.object)[r.parameter];auto it=std::find_if(c.keys().begin(),c.keys().end(),[&](auto&k){return k.time==r.time;});if(it==c.keys().end())return;values.push_back(*it);}for(auto&r:refs)objectAnimation(next,r.object)[r.parameter].erase(r.time);for(size_t i=0;i<refs.size();++i){values[i].time+=delta;objectAnimation(next,refs[i].object)[refs[i].parameter].put(values[i]);}remember();*model=std::move(next);timeline->selection=refs;for(auto&r:timeline->selection)r.time+=delta;seek(timeline->selection.front().time);apply();}
void CameraEditor::reset(bool all){if(!all&&(active==widescreenHandle||lightObject(active)||fxObject(active)||geometryObject(active)||generatorObject(active))){if(resetLocked(*model,active)){if(message)message(u("对象或参数轨已锁定，先解锁再复位。"),true);return;}QMessageBox box(QMessageBox::Question,u("确认复位当前对象"),u("清除当前对象的全部动画关键帧，并恢复其基础参数值？可撤销。"),QMessageBox::Ok|QMessageBox::Cancel,this);box.setDefaultButton(QMessageBox::Cancel);if(box.exec()!=QMessageBox::Ok)return;remember();objectAnimation(*model,active).clear();model->playing=false;timeline->selection.clear();apply();return;}if(!all&&(active<0||resetLocked(*model,active))){if(message)message(u("对象或参数轨已锁定，先解锁再复位。"),true);return;}size_t layers=0,locked=0,keys=0;for(size_t i=0;i<model->layers.size();++i){if(!all&&int(i)!=active)continue;auto&l=model->layers[i];if(resetLocked(*model,int(i))){++locked;continue;}++layers;for(auto&c:l.animation)keys+=c.second.keys().size();}if(!layers)return;QMessageBox box(QMessageBox::Question,u("确认复位图层"),QString::fromUtf8("将复位 %1 个图层的位置、旋转、缩放与透明度，并删除 %2 个运动关键帧。\n%3 个对象或参数轨锁定的图层保留。素材、排序和灯光绑定保留。\n是否继续？").arg(layers).arg(keys).arg(locked),QMessageBox::NoButton,this);box.setObjectName("spatial.reset-confirm32");box.addButton(u("取消"),QMessageBox::RejectRole);auto*confirm=box.addButton(u("确认复位"),QMessageBox::AcceptRole);box.setDefaultButton(qobject_cast<QPushButton*>(box.buttons().front()));box.exec();if(box.clickedButton()!=confirm)return;remember();for(size_t i=0;i<model->layers.size();++i){auto&l=model->layers[i];if((!all&&int(i)!=active)||resetLocked(*model,int(i)))continue;l.plane=l.hasDefault?l.defaultPlane:Plane{};l.opacity=l.defaultOpacity;l.orbit={};l.animation.clear();}model->playing=false;timeline->selection.clear();apply();}
void CameraEditor::undo(){replayHistory(undoStates,redoStates);}
void CameraEditor::redo(){replayHistory(redoStates,undoStates);}
void CameraEditor::replayHistory(std::vector<HistoryEntry>&from,std::vector<HistoryEntry>&to){
 if(from.empty())return;
 ++editRevision;cancelBake=true;lastEdit.clear();
 auto entry=std::move(from.back());from.pop_back();
 to.push_back({*model,entry.fullDocument,entry.cameraOnly});
 if(entry.cameraOnly){
  // A live reorder, or its undo, must not restore a stale layer playhead.
  model->program=std::move(entry.model.program);
  static_cast<CameraRig&>(*model)=std::move(static_cast<CameraRig&>(entry.model));
  model->animationDuration=toSeconds(contentEnd(*model));
 }else{
  if(entry.fullDocument){
   *model=std::move(entry.model);bindingSignature.clear();
   for(size_t i=0;i<model->layers.size();++i)bindingSignature+=objectId(int(i))+";";
  }else restoreMotion(entry.model);
  syncSceneVisibility(to.back().model);model->playing=false;
  timeline->selection.clear();timeline->selectedLayerId.clear();
 }
 if(changed)changed();refresh();
}
void CameraEditor::copyKeys(){clipboard=timeline->selection;copied.clear();for(auto&r:clipboard){if(!validParameter(r.object,r.parameter)){clipboard.clear();copied.clear();return;}auto&c=objectAnimation(*model,r.object)[r.parameter];for(auto&k:c.keys())if(k.time==r.time){copied.push_back(k);break;}}}
void CameraEditor::pasteKeys(){if(copied.size()!=clipboard.size()||copied.empty())return;TimeUs first=INT64_MAX;for(auto&r:clipboard)first=std::min(first,r.time);TimeUs delta=toTime(model->timelinePosition)-first;for(auto&r:clipboard)if(!validParameter(r.object,r.parameter)||objectLocked(*model,r.object)||objectAnimation(*model,r.object)[r.parameter].locked||objectAnimation(*model,r.object)[r.parameter].contains(r.time+delta)){if(message)message(u("粘贴会覆盖现有帧或锁定对象，已取消。"),true);return;}remember();for(size_t i=0;i<copied.size();++i){auto k=copied[i];k.time+=delta;objectAnimation(*model,clipboard[i].object)[clipboard[i].parameter].put(k);}apply();}

void CameraEditor::restoreMotion(const StageModel&s){
 model->light=s.light;model->extraLights=s.extraLights;model->generators=s.generators;model->geometries=s.geometries;model->motionBlocks=s.motionBlocks;model->presetInstances=s.presetInstances;
 model->camera=s.camera;model->cameraAnimation=s.cameraAnimation;model->cameraOrbit=s.cameraOrbit;model->cameraLocked=s.cameraLocked;model->target=s.target;model->lookAtTarget=s.lookAtTarget;model->widescreenAnimation=s.widescreenAnimation;model->widescreenProgress=s.widescreenProgress;model->widescreenLocked=s.widescreenLocked;model->compositeAnimation=s.compositeAnimation;model->compositeLocked=s.compositeLocked;model->outputScaleX=s.outputScaleX;model->outputScaleY=s.outputScaleY;model->outputOpacity=s.outputOpacity;
 auto sameLayer=sameLayerInstance;
 const bool orderChanged=s.layers.size()==model->layers.size()&&!std::equal(s.layers.begin(),s.layers.end(),model->layers.begin(),sameLayer);
 // Static depth-order edits do not belong to a transform undo. Restore those
 // values only when crossing an actual list-reorder operation.
 if(orderChanged){std::vector<Layer> ordered;for(const auto&old:s.layers){auto found=std::find_if(model->layers.begin(),model->layers.end(),[&](const Layer&l){return sameLayer(l,old);});if(found==model->layers.end())break;ordered.push_back(*found);ordered.back().depthOrder=old.depthOrder;}if(ordered.size()==model->layers.size())model->layers=std::move(ordered);}
 bindingSignature.clear();for(size_t i=0;i<model->layers.size();++i)bindingSignature+=objectId(int(i))+";";clipboard.clear();copied.clear();
 for(auto&l:model->layers)for(auto&old:s.layers)if(sameLayerInstance(l,old)){l.fx=old.fx;l.plane=old.plane;l.opacity=old.opacity;l.animation=old.animation;l.orbit=old.orbit;l.locked=old.locked;l.assembly.facing=old.assembly.facing;break;}
 model->animationDuration=toSeconds(contentEnd(*model));
}

void CameraEditor::applyCameraProgram(const CameraProgram&p,const CameraRig*primary){
 remember();undoStates.back().cameraOnly=true;model->program=p;
 if(primary)static_cast<CameraRig&>(*model)=*primary;
 // Camera-only edits must not seek the stage, toggle scene items or stop layer playback.
 model->animationDuration=toSeconds(contentEnd(*model));
 if(changed)changed();refreshValues();
}
void CameraEditor::applyDocument(const StageModel& next){
 cancelBake=true;lastEdit.clear();remember();undoStates.back().fullDocument=true;const auto before=*model;*model=next;if(model->flatImport)model->syncRowPriorities();syncSceneVisibility(before);model->playing=false;model->timelinePreview=true;timeline->selectedLayerId.clear();timeline->selection.clear();clipboard.clear();copied.clear();lastEdit.clear();
 bindingSignature.clear();for(size_t i=0;i<model->layers.size();++i)bindingSignature+=objectId(int(i))+";";
 if(changed)changed();refresh();
}
void CameraEditor::removeGeometry(){
 if(!geometryObject(active)||size_t(-3-active)>=model->geometries.size()||objectLocked(*model,active))return;
 const auto id=model->geometries[size_t(-3-active)].instanceId;const auto revision=editRevision;QMessageBox box(QMessageBox::Question,u("移除程序图形"),u("移除此图形及其遮罩关系？素材和其他装饰保留，可撤销。"),QMessageBox::Ok|QMessageBox::Cancel,this);box.setObjectName("spatial.geometry-remove-confirm36");box.setDefaultButton(QMessageBox::Cancel);if(box.exec()!=QMessageBox::Ok)return;
 if(revision!=editRevision)return;const auto found=std::find_if(model->geometries.begin(),model->geometries.end(),[&](const auto&g){return g.instanceId==id;});if(found==model->geometries.end()||found->locked)return;const auto index=size_t(found-model->geometries.begin());remember();model->motionBlocks.erase(std::remove_if(model->motionBlocks.begin(),model->motionBlocks.end(),[&](const auto&b){return b.targetId==id;}),model->motionBlocks.end());model->geometries.erase(model->geometries.begin()+ptrdiff_t(index));active=-1;identity=objectId(-1);timeline->selection.clear();clipboard.clear();copied.clear();if(changed)changed();refresh();
}

void CameraEditor::reorderLayer(int from,int to){
 if(syncing||from<0||to<0||from>=int(model->layers.size())||to>=int(model->layers.size())||from==to)return;
 remember();lastEdit.clear();auto layer=std::move(model->layers[size_t(from)]);model->layers.erase(model->layers.begin()+from);model->layers.insert(model->layers.begin()+to,std::move(layer));
 auto remap=[&](int i){return remapTimelineLayer(i,from,to);};
 active=remap(active);for(auto&r:timeline->selection)r.object=remap(r.object);for(auto&r:clipboard)r.object=remap(r.object);timeline->remapLayers(from,to);
 bindingSignature.clear();for(size_t i=0;i<model->layers.size();++i){model->layers[i].depthOrder=model->rowPriority(i);bindingSignature+=objectId(int(i))+";";}identity=objectId(active);cancelBake=true;
 if(changed)changed();refresh();
}
