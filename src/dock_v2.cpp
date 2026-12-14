#include "dock.hpp"
#include "editor.hpp"
#include "scene_evaluator.hpp"
#include "stage.hpp"
#if SPATIAL_PHASE >= 2
#include <obs-frontend-api.h>
#include <QCheckBox>
#include <QComboBox>
#include <QColor>
#include <QColorDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QUuid>
#include <algorithm>
#include <cmath>
using namespace spatial;
namespace {
QString u(const char*s){return QString::fromUtf8(s);}
void set(QDoubleSpinBox*f,double v){if(f){QSignalBlocker b(f);f->setValue(v);if(auto*row=dynamic_cast<NumericSlider*>(f->parentWidget()))row->refresh();}}
void set(QCheckBox*f,bool v){if(f){QSignalBlocker b(f);f->setChecked(v);}}
}
Light& SpatialDock::selectedLight(){int i=lightChoice?lightChoice->currentIndex():0;return i>0&&size_t(i)<=model.extraLights.size()?model.extraLights[size_t(i-1)]:model.light;}
void SpatialDock::initV2(QFormLayout*,QFormLayout*layers,QFormLayout*lights){
    layerName=new QLineEdit;layerName->setObjectName("spatial.layer-name");layers->addRow(u("素材名称"),layerName);
    connect(layerName,&QLineEdit::editingFinished,this,[this]{int r=selectedLayer();if(loading||r<0||size_t(r)>=model.layers.size())return;auto&l=model.layers[size_t(r)];auto*s=obs_get_source_by_uuid(l.sourceUuid.c_str());if(s&&!layerName->text().trimmed().isEmpty()){obs_source_set_name(s,layerName->text().trimmed().toUtf8().constData());l.label=obs_source_get_name(s);}obs_source_release(s);syncLayers();commit();});
    const char*labels[]={"启用此素材","受光","投影","接收阴影","轮廓光","保留默认状态"};
    const char*names[]={"spatial.layer-enabled","spatial.receive-light","spatial.cast-shadow","spatial.receive-shadow","spatial.rim-light","spatial.layer-default-marker"};
    // Five editable processing flags; default state is restored by an action, not a fake toggle.
    for(size_t i=0;i<5;++i){layerFlags[i]=new QCheckBox(u(labels[i]));layerFlags[i]->setObjectName(names[i]);layers->addRow(layerFlags[i]);connect(layerFlags[i],&QCheckBox::toggled,this,[this,i](bool v){int r=selectedLayer();if(loading||r<0||size_t(r)>=model.layers.size())return;auto&l=model.layers[size_t(r)];bool*p[]={&l.enabled,&l.receiveLight,&l.castShadow,&l.receiveShadow,&l.rimLight};*p[i]=v;commit();});}
    focusBlur=number(layers,"景深模糊倍率","spatial.focus-blur",0,4,.1);
    focusBlur->setToolTip(u("0：本层不模糊；1：正常；更大：离焦时更模糊。需先启用景深。"));
    connect(focusBlur,&QDoubleSpinBox::valueChanged,this,[this](double v){
        int r=selectedLayer();if(loading||r<0||size_t(r)>=model.layers.size())return;
        model.layers[r].focusBlur=v;commit();
    });
    auto*reset=new QPushButton(u("一键恢复选中素材默认状态"));reset->setObjectName("spatial.reset-layer");layers->addRow(reset);
    connect(reset,&QPushButton::clicked,this,[this]{if(editor){editor->selectLayer(selectedLayer());editor->reset(false);}});
    lightChoice=new QComboBox;lightChoice->setObjectName("spatial.light-choice");lights->insertRow(0,u("灯光列表"),lightChoice);connect(lightChoice,&QComboBox::currentIndexChanged,this,[this]{if(lightColorDialog)lightColorDialog->reject();if(!loading)syncLight();});
    auto*addRow=new QHBoxLayout;addRow->setObjectName("spatial.add-light-row380");for(int i=0;i<2;++i){auto*b=new QPushButton(u(i?"添加面光源":"添加点光源"));b->setObjectName(i?"spatial.add-area-light":"spatial.add-point-light");addRow->addWidget(b);connect(b,&QPushButton::clicked,this,[this,i]{addLight(i);});}lights->insertRow(1,addRow);
    auto*removeLight=new QPushButton(u("删除选中灯光"));removeLight->setObjectName("spatial.remove-light");lights->insertRow(2,removeLight);removeLight->setStyleSheet("QPushButton { padding: 2px 4px; min-height: 24px; }");addRow->setSpacing(4);for(int i=0;i<addRow->count();++i)addRow->itemAt(i)->widget()->setStyleSheet("QPushButton { padding: 2px 4px; min-height: 24px; }");
    connect(removeLight,&QPushButton::clicked,this,[this]{if(QMessageBox::question(this,u("删除灯光"),u("删除选中灯光及其动画？"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;int i=lightChoice->currentIndex();const int handle=lightHandleBase-std::max(0,i);if(objectLocked(model,handle))return;for(const auto&track:objectAnimation(model,handle))if(track.second.locked)return;auto next=model;if(i>0&&size_t(i)<=next.extraLights.size())next.extraLights.erase(next.extraLights.begin()+i-1);else if(!next.extraLights.empty()){next.light=next.extraLights.front();next.extraLights.erase(next.extraLights.begin());}else next.light={};editor->applyDocument(next);syncV2();});
    lightVisible=new QCheckBox(u("显示灯光实体"));lightVisible->setObjectName("spatial.light-visible");lightVisible->setToolTip(u("在画面中显示光源的发光实体，独立于照明启用开关。灯光启用决定是否照亮素材；此项只改变灯具本身是否可见。"));lights->addRow(lightVisible);connect(lightVisible,&QCheckBox::toggled,this,[this](bool v){if(!loading){selectedLight().visible=v;commit();}});
    const char*extraLabels[]={"灯光尺寸 / 世界单位","距离衰减指数","软阴影半径","轮廓光强度"};const char*extraNames[]={"spatial.light-size","spatial.light-falloff","spatial.light-softness","spatial.light-rim"};
    for(size_t i=0;i<4;++i){lightExtra[i]=number(lights,extraLabels[i],extraNames[i],i==1?.1:0,i==0?2000:(i==1?8:(i==2?300:5)),i==0||i==2?5:.1);connect(lightExtra[i],&QDoubleSpinBox::valueChanged,this,[this,i](double v){if(loading)return;static const char*keys[]={"size","falloff","softness","rim"};editor->editExternal(lightHandleBase-std::max(0,lightChoice->currentIndex()),keys[i],v);syncLight(false);});}
    lightBind=new QComboBox;lightBind->setObjectName("spatial.light-bind");lightBind->setToolTip(u("绑定后位置XYZ表示相对于所选图层的局部偏移。图层平移、旋转、缩放和动画都会带动光源；不绑定时使用世界坐标。"));lights->addRow(u("灯光绑定素材"),lightBind);
    allReceivers=new QCheckBox(u("全部开启接收阴影的图层（自动）"));allReceivers->setObjectName("spatial.receivers-all370");lights->addRow(u("此灯阴影接收面"),allReceivers);
    receiverList=new QListWidget;receiverList->setObjectName("spatial.receivers370");receiverList->setMinimumHeight(70);receiverList->setMaximumHeight(120);receiverList->setToolTip(u("取消“全部”后，可同时勾选背景、底板及其他接收面；每盏灯独立保存实例列表。素材本身的接收阴影开关仍须开启。"));lights->addRow(receiverList);
    connect(lightBind,&QComboBox::currentIndexChanged,this,[this]{if(!loading){auto&l=selectedLight();l.bindUuid=lightBind->currentData().toString().toStdString();l.bindSceneUuid=lightBind->currentData(Qt::UserRole+2).toString().toStdString();l.bindItemId=lightBind->currentData(Qt::UserRole+1).toLongLong();l.bindInstanceId=lightBind->currentData(Qt::UserRole+3).toString().toStdString();commit();}});
    connect(allReceivers,&QCheckBox::toggled,this,[this](bool all){if(loading)return;auto&l=selectedLight();if(l.locked){syncLight();return;}l.receiverInstances.clear();if(!all)for(const auto&layer:model.layers)l.receiverInstances.push_back(layer.instanceId);l.receiverUuid.clear();l.receiverSceneUuid.clear();l.receiverInstanceId.clear();l.receiverItemId=0;commit();syncLight();});
    connect(receiverList,&QListWidget::itemChanged,this,[this](QListWidgetItem*item){if(loading||allReceivers->isChecked())return;auto&l=selectedLight();if(l.locked){syncLight();return;}std::vector<std::string>ids;for(int i=0;i<receiverList->count();++i)if(receiverList->item(i)->checkState()==Qt::Checked)ids.push_back(receiverList->item(i)->data(Qt::UserRole).toString().toStdString());if(ids.empty()){QSignalBlocker b(receiverList);item->setCheckState(Qt::Checked);message(u("至少保留一个接收面；关闭投影请取消阴影开关。"),true);return;}l.receiverInstances=std::move(ids);l.receiverUuid.clear();l.receiverSceneUuid.clear();l.receiverInstanceId.clear();l.receiverItemId=0;commit();});
}
void SpatialDock::syncLayerV2(){
    if(!layerName)return;const bool was=loading;loading=true;int r=selectedLayer();bool ok=r>=0&&size_t(r)<model.layers.size();
    layerName->setEnabled(ok);for(size_t i=0;i<5;++i)layerFlags[i]->setEnabled(ok);focusBlur->setEnabled(ok);
    if(ok){const auto&l=model.layers[size_t(r)];QSignalBlocker b(layerName);layerName->setText(QString::fromUtf8(l.label.c_str()));const bool flags[]={l.enabled,l.receiveLight,l.castShadow,l.receiveShadow,l.rimLight};for(size_t i=0;i<5;++i)set(layerFlags[i],flags[i]);set(focusBlur,l.focusBlur);}loading=was;syncV380Lighting();
}
void SpatialDock::syncLight(bool bindings){
    if(!lightChoice)return;const bool was=loading;loading=true;const auto l=evaluateLight(model,lightHandleBase-std::max(0,lightChoice->currentIndex()),toTime(model.timelinePosition),model.playing||model.timelinePreview);
    if(lightColorPreview&&!lightColorDialog){const auto color=QColor::fromRgbF(float(l.color.x),float(l.color.y),float(l.color.z));setColorValuePreview(lightColorPreview,color);lightColorPreview->setToolTip(u("所选灯光颜色：")+color.name().toUpper());}
    if(shadowColorPreview&&!lightColorDialog){const auto color=QColor::fromRgbF(float(l.shadowColor.x),float(l.shadowColor.y),float(l.shadowColor.z));setColorValuePreview(shadowColorPreview,color);shadowColorPreview->setToolTip(u("所选阴影颜色：")+color.name().toUpper());}
    const double values[]={l.position.x,l.position.y,l.position.z,l.intensity,l.range,l.ambient,l.shadowOpacity,l.receiverZ};for(size_t i=0;i<8;++i)set(lightFields[i],values[i]);
    set(lightEnabled,l.enabled);set(shadows,l.shadows);set(lightVisible,l.visible);set(lightExtra[0],l.size);set(lightExtra[1],l.falloff);set(lightExtra[2],l.softness);set(lightExtra[3],l.rim);if(rimFields[0]){set(rimFields[0],l.rimWidth);set(rimFields[1],l.rimSoftness);}
    if(bindings){auto*combo=lightBind;QSignalBlocker b(combo);combo->clear();combo->addItem(u("不绑定（世界坐标）"),"");for(const auto&layer:model.layers){combo->addItem(QString::fromStdString(layerDisplayName(layer))+QString(" [#%1]").arg(layer.itemId),QString::fromStdString(layer.sourceUuid));combo->setItemData(combo->count()-1,qlonglong(layer.itemId),Qt::UserRole+1);combo->setItemData(combo->count()-1,QString::fromStdString(layer.sceneUuid),Qt::UserRole+2);combo->setItemData(combo->count()-1,QString::fromStdString(layer.instanceId),Qt::UserRole+3);}int selected=0;bool found=l.bindUuid.empty()&&l.bindInstanceId.empty();for(size_t i=0;i<model.layers.size();++i)if(lightMatchesLayer(l,model.layers[i])){selected=int(i)+1;found=true;break;}if(!found){combo->addItem(u("[关联图层已移除，重新选择]"),QString::fromStdString(l.bindUuid));selected=combo->count()-1;combo->setItemData(selected,qlonglong(l.bindItemId),Qt::UserRole+1);combo->setItemData(selected,QString::fromStdString(l.bindSceneUuid),Qt::UserRole+2);combo->setItemData(selected,QString::fromStdString(l.bindInstanceId),Qt::UserRole+3);}combo->setCurrentIndex(selected);
        QSignalBlocker receivers(receiverList),all(allReceivers);allReceivers->setChecked(l.receiverInstances.empty());allReceivers->setEnabled(!l.locked);receiverList->setEnabled(!l.locked&&!l.receiverInstances.empty());receiverList->clear();for(const auto&layer:model.layers){auto*item=new QListWidgetItem(QString::fromStdString(layerDisplayName(layer))+(layer.receiveShadow?QString():u(" [接收已关闭]")),receiverList);item->setData(Qt::UserRole,QString::fromStdString(layer.instanceId));item->setFlags(item->flags()|Qt::ItemIsUserCheckable);item->setCheckState(l.receiverInstances.empty()||std::find(l.receiverInstances.begin(),l.receiverInstances.end(),layer.instanceId)!=l.receiverInstances.end()?Qt::Checked:Qt::Unchecked);}
    }
    loading=was;syncV380Lighting();
}
void SpatialDock::syncV2(){
    if(!lightChoice)return;const bool was=loading;loading=true;set(focusField,model.focusDistance);set(apertureField,model.aperture);
    const int previous=lightChoice->currentIndex();const auto selectedId=lightChoice->currentData().toString();{QSignalBlocker b(lightChoice);lightChoice->clear();lightChoice->addItem(QString::fromUtf8(model.light.label.c_str())+u(model.light.type==2?" / 聚光":model.light.type==1?" / 面光":" / 点光"),QString::fromStdString(model.light.instanceId));for(const auto&l:model.extraLights)lightChoice->addItem(QString::fromUtf8(l.label.c_str())+u(l.type==2?" / 聚光":l.type==1?" / 面光":" / 点光"),QString::fromStdString(l.instanceId));const int same=selectedId.isEmpty()?-1:lightChoice->findData(selectedId);lightChoice->setCurrentIndex(same>=0?same:std::clamp(previous,0,lightChoice->count()-1));}
    loading=was;syncLight();syncLayerV2();
}
void SpatialDock::addLight(int type){
    if(model.extraLights.size()>=3){message(u("最多支持 4 个灯光。"),true);return;}
    std::vector<SourceSize> sizes;sizes.reserve(model.layers.size());
    for(const auto&layer:model.layers){auto*s=obs_get_source_by_uuid(layer.sourceUuid.c_str());sizes.push_back(s&&!obs_source_removed(s)?SourceSize{double(obs_source_get_width(s)),double(obs_source_get_height(s))}:SourceSize{});obs_source_release(s);}
    double time=model.timelinePosition,fxSeconds=-1;
    auto*stage=obs_get_source_by_uuid(stageUuid.toUtf8().constData());if(stage){const auto stats=stageStats(stage);if(model.playing)time=stats.timeline;fxSeconds=stats.fxSeconds;obs_source_release(stage);}
    Light light;light.present=true;light.instanceId=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();light.enabled=true;light.type=type;light.ambient=0;
    light.position=newLightPosition(model,toTime(time),sizes,model.playing||model.timelinePreview,fxSeconds);
    light.label=std::string(type==2?"聚光灯 ":type==1?"面光源 ":"点光源 ")+std::to_string(model.extraLights.size()+2);
    auto next=model;next.extraLights.push_back(light);editor->applyDocument(next);syncV2();lightChoice->setCurrentIndex(int(model.extraLights.size()));syncLight();
}
#endif
