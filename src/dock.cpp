#if SPATIAL_PHASE < 2
#include "dock_phase1.inc"
#else
#include "dock.hpp"
#include "stage.hpp"
#include "editor.hpp"
#include "camera_panel.hpp"
#include "fx_panel.hpp"
#include "hover_help.hpp"
#include "project/project_panel.hpp"
#include "presets/panel.hpp"
#include <QSaveFile>
#include <QUuid>
#include <QFile>
#include <QSlider>
#include <obs-frontend-api.h>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QMenu>
#include <QMessageBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTabWidget>
#include <QTabBar>
#include <QDockWidget>
#include <QLayout>
namespace {
class EditorViewport final : public QScrollArea {
 QWidget *panel;
 QTabWidget *pages;
public:
 EditorViewport(QWidget *owner,QTabWidget *tabs):panel(owner),pages(tabs){setWidgetResizable(true);}
 QSize minimumSizeHint()const override{
  auto result=QScrollArea::minimumSizeHint();
  if(widget())result.setWidth(widget()->minimumSizeHint().width()+verticalScrollBar()->sizeHint().width()+2*frameWidth());
  return result;
 }
 void syncWidth(){
  if(!widget()||!panel->layout())return;
  const int content=minimumSizeHint().width();
  const auto margins=panel->layout()->contentsMargins();
  const int frame=pages->style()->pixelMetric(QStyle::PM_DefaultFrameWidth,nullptr,pages);
  const int required=content+margins.left()+margins.right()+2*frame;
  if(minimumWidth()!=content)setMinimumWidth(content);
  if(panel->minimumWidth()!=required)panel->setMinimumWidth(required);
  // OBS wraps the content in a native dock. A child-only limit lets the dock clip it.
  if(auto*dock=qobject_cast<QDockWidget*>(panel->parentWidget())){
   const int outer=required+dock->contentsMargins().left()+dock->contentsMargins().right();
   if(dock->minimumWidth()!=outer)dock->setMinimumWidth(outer);
  }
 }
protected:
 bool eventFilter(QObject*o,QEvent*e)override{
  const bool handled=QScrollArea::eventFilter(o,e);
  if(o==widget()&&(e->type()==QEvent::LayoutRequest||e->type()==QEvent::Show||e->type()==QEvent::StyleChange)){
   syncWidth();
  }
  return handled;
 }
};
}
#include <QSlider>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
using namespace spatial;
namespace {
QString text(const char *s){return QString::fromUtf8(s);}
QPushButton *button(QHBoxLayout *row,const char *label,const char *name){auto*b=new QPushButton(text(label));b->setObjectName(name);row->addWidget(b);return b;}
QFormLayout *page(QTabWidget *tabs,const char *label){auto*scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);auto*widget=new QWidget;auto*form=new QFormLayout(widget);form->setContentsMargins(8,12,8,8);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);scroll->setWidget(widget);tabs->addTab(scroll,text(label));return form;}
void value(QDoubleSpinBox *field,double v){const QSignalBlocker blocked(field);field->setValue(v);if(auto*row=dynamic_cast<NumericSlider*>(field->parentWidget()))row->refresh();}
}
QDoubleSpinBox *SpatialDock::number(QFormLayout *form,const char *label,const char *name,double low,double high,double){auto*f=new QDoubleSpinBox;f->setObjectName(name);f->setRange(low,high);f->setKeyboardTracking(false);auto*row=new NumericSlider(f,false);
    const std::string id(name);if(id=="spatial.layer-x"||id=="spatial.layer-y"||id=="spatial.layer-z")row->setSliderRange(-2000,2000);if(id=="spatial.layer-rx"||id=="spatial.layer-ry"||id=="spatial.layer-rz")row->setSliderRange(-360,360);
    form->addRow(text(label),row);return f;}
SpatialDock::SpatialDock(QWidget *parent):QWidget(parent){
    setObjectName("spatial.dock");
    auto*column=new QVBoxLayout(this);column->setContentsMargins(12,10,12,10);column->setSpacing(8);
    auto*title=new QLabel("SPATIAL FX  <span style='color:#8c9aad;font-size:10px'>3.9.0 · OBS NATIVE</span>");title->setObjectName("spatial.version");title->setStyleSheet("font-weight:700;font-size:16px;letter-spacing:2px;");column->addWidget(title);
    sceneLabel=new QLabel;sceneLabel->setObjectName("spatial.scene");sceneLabel->setWordWrap(true);column->addWidget(sceneLabel);
    auto*stageRow=new QHBoxLayout;stageChoice=new QComboBox;stageChoice->setObjectName("spatial.stage-choice");stageRow->addWidget(stageChoice,1);
    auto*create=button(stageRow,"新建舞台","spatial.create-stage");column->addLayout(stageRow);
    auto*actionRow=new QHBoxLayout;auto*refresh=button(actionRow,"刷新场景","spatial.refresh");auto*demo=button(actionRow,"创建演示","spatial.create-demo");column->addLayout(actionRow);
    fxEnabled=new QCheckBox(text("启用舞台灯光"));fxEnabled->setObjectName("spatial.fx-enabled");fxEnabled->setToolTip(text("默认关闭。开启舞台灯光、空间投影和轮廓光。FX 特效页各素材的独立开关不受此按钮影响；摄像机和图层几何动画持续有效。"));connect(fxEnabled,&QCheckBox::toggled,this,[this](bool enabled){if(!loading){model.fx.enabled=enabled;commit();syncV380Lighting();}});
    tabs=new QTabWidget;tabs->setObjectName("spatial.tabs");column->addWidget(tabs,1);
    tabs->tabBar()->setStyleSheet("QTabBar::tab { min-width: 0; padding-left: 5px; padding-right: 5px; }");
    tabs->setUsesScrollButtons(false);
    auto*pageBody=new QWidget;
    auto*sections=new QVBoxLayout(pageBody);sections->setContentsMargins(3,5,3,5);sections->setSpacing(10);
    auto card=[sections](const char*id){
        auto*frame=new QWidget;frame->setObjectName(id);frame->setAttribute(Qt::WA_StyledBackground);
        frame->setProperty("shotSection",true);
        frame->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);
        frame->setStyleSheet("QWidget[shotSection=true]{border:1px solid #555e70;border-radius:5px;background:#222732;}"
                             "QPushButton[sectionTitle=true]{text-align:left;font-weight:600;padding:4px 7px;border:none;border-radius:3px;background:#333f52;color:#e1edff;}"
                             "QPushButton[sectionTitle=true]:hover{background:#40526b;}");
        auto*body=new QVBoxLayout(frame);body->setContentsMargins(6,6,6,6);body->setSpacing(5);sections->addWidget(frame);return body;
    };
    auto*layersCard=card("spatial.layers-section390");
    auto*imports=new QHBoxLayout;imports->setSpacing(4);layersCard->addLayout(imports);
    auto*layerFold=button(imports,"▾ 图层与动画","spatial.layers-fold390");layerFold->setCheckable(true);layerFold->setChecked(true);
    layerFold->setProperty("sectionTitle",true);imports->setStretch(0,1);
    auto*addLayers=button(imports,"＋ 导入图层","spatial.import-layers390");
    editor=new CameraEditor(&model);layersCard->addWidget(editor);
    connect(layerFold,&QPushButton::toggled,editor,[this,layerFold](bool on){
        layerFold->setText(on?"▾ 图层与动画":"▸ 图层与动画");editor->setVisible(on);
    });
    connect(addLayers,&QPushButton::clicked,layerFold,[layerFold]{layerFold->setChecked(true);});
    auto*editorScroll=new EditorViewport(this,tabs);editorScroll->setObjectName("spatial.editor-scroll33");editorScroll->setFrameShape(QFrame::NoFrame);editorScroll->setWidget(pageBody);tabs->addTab(editorScroll,text("镜头与卡片"));
    QTimer::singleShot(0,editorScroll,[editorScroll]{editorScroll->syncWidth();});
    editor->timeline->layersOnly=true;
    cameraPanel=new CameraPanel(&model,editor,[this]{
        auto*s=stageUuid.isEmpty()?nullptr:obs_get_source_by_uuid(stageUuid.toUtf8().constData());
        const auto stats=stageStats(s);obs_source_release(s);return stats;
    },pageBody);
    card("spatial.camera-section390")->addWidget(cameraPanel);
    cameraPanel->revealLayers=[layerFold]{layerFold->setChecked(true);};
    auto target=std::make_shared<QString>();
    cameraPanel->previewCamera=[this,target](const Camera*pose){
        if(pose&&target->isEmpty())*target=stageUuid;
        if(target->isEmpty())return;
        auto*s=obs_get_source_by_uuid(target->toUtf8().constData());
        if(s){stagePreviewCamera(s,pose);obs_source_release(s);}
        if(!pose)target->clear();
    };
    auto*layerForm=editor->importForm;
    addLayers->setToolTip(text("勾选当前 OBS 场景中的素材。平面图层从上到下排列，最上层优先显示。"));
    auto*more=button(stageRow,"更多","spatial.stage-more390");auto*menu=new QMenu(more);more->setMenu(menu);
    menu->addAction(cameraPanel->clipAction());
    auto*help=menu->addAction(text("重新查看上手引导"));
    connect(help,&QAction::triggered,this,[this]{
        QMessageBox::information(this,text("从一个全景开始"),text(
            "① 在 OBS 里摆好素材，新建舞台，点「＋ 导入图层」。最上面的图层挡住下面的图层。\n\n"
            "② 在「时间轴循环」里直接调整摄像机视角、记录关键帧。需要近景时，从标题右侧切换到「机位卡片」，点「增加机位」。\n\n"
            "③ 点卡面切镜，拖左侧手柄排顺序。按脚本切镜时，可在时间轴模式下从「更多」打开片段编排。\n\n"
            "平面画面不用开灯。要补光，请到「灯光与舞台」；要折叠背景或放置插片，展开页面底部的「空间装配与插片」。"));
    });
    menu->addAction(refresh->text(),refresh,&QPushButton::click);
    menu->addAction(demo->text(),demo,&QPushButton::click);
    menu->addSeparator();
    auto*restore=menu->addAction(text("还原全部图层…"));
    connect(restore,&QAction::triggered,this,[this]{
        const auto stage=stageUuid;
        if(!model.layers.empty()&&QMessageBox::question(this,text("还原全部图层"),text("移出所有图层及其动画，恢复原 OBS 场景项的可见状态？"),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes&&stage==stageUuid)restoreAll();
    });
    connect(addLayers,&QPushButton::clicked,this,[this]{importLayers();});
    layerVisible=new QCheckBox(text("显示此图层 · 所有机位可见"));layerVisible->setObjectName("spatial.layer-visible");editor->layerPropertiesForm->addRow(layerVisible);
    auto*lightForm=page(tabs,"灯光与舞台");lightForm->setVerticalSpacing(2);lightForm->addRow(fxEnabled);
    lightForm->parentWidget()->setObjectName("spatial-light-page");
    lightForm->parentWidget()->setStyleSheet("QWidget#spatial-light-page QDoubleSpinBox, QWidget#spatial-light-page QComboBox { min-height: 22px; max-height: 22px; padding-top: 0px; padding-bottom: 0px; } QWidget#spatial-light-page QCheckBox { min-height: 22px; padding-top: 0px; padding-bottom: 0px; }");
    lightEnabled=new QCheckBox(text("启用所选灯光"));lightEnabled->setObjectName("spatial.light-enabled");lightForm->addRow(lightEnabled);
    const char*lightLabels[]={"光源 X","光源 Y","光源 Z","强度","范围","环境光","阴影不透明度","接收平面 Z"};const char*lightNames[]={"spatial.light-x","spatial.light-y","spatial.light-z","spatial.light-intensity","spatial.light-range","spatial.light-ambient","spatial.shadow-opacity","spatial.receiver-z"};
    for(size_t i=0;i<8;++i){lightFields[i]=number(lightForm,lightLabels[i],lightNames[i],i<3||i==7?-100000:(i==4?10:0),i<3||i==7||i==4?100000:(i==3?10:(i==5?2:1)),i<3||i==7||i==4?50:.05);connect(lightFields[i],&QDoubleSpinBox::valueChanged,this,[this,i](double v){if(loading)return;static const char*keys[]={"x","y","z","intensity","range","ambient","shadowOpacity","receiverZ"};editor->editExternal(lightHandleBase-std::max(0,lightChoice?lightChoice->currentIndex():0),keys[i],v);syncLight(false);});}
    shadows=new QCheckBox(text("素材间 Alpha 软阴影"));shadows->setObjectName("spatial.shadows");lightForm->addRow(shadows);auto*color=new QPushButton(text("选择颜色"));color->setObjectName("spatial.light-color");auto*colorRow=new QHBoxLayout;colorRow->setSpacing(4);lightColorPreview=new QLabel;lightColorPreview->setObjectName("spatial.light-color-preview33");colorRow->addWidget(lightColorPreview,1);colorRow->addWidget(color,1);lightForm->addRow(text("灯光颜色"),colorRow);connect(color,&QPushButton::clicked,this,[this]{pickLightColor(false);});
    shadows->setToolTip(text("点光 / 面光漫反射 · 素材 Alpha 投影 · 无 CUDA 依赖。\n选择真实受光层；使用灯光尺寸与软阴影调节半影。"));
    auto*shadowColor=new QPushButton(text("选择颜色"));shadowColor->setObjectName("spatial.shadow-color34");auto*shadowRow=new QHBoxLayout;shadowRow->setSpacing(4);shadowColorPreview=new QLabel;shadowColorPreview->setObjectName("spatial.shadow-color-preview34");shadowRow->addWidget(shadowColorPreview,1);shadowRow->addWidget(shadowColor,1);lightForm->addRow(text("阴影颜色"),shadowRow);
    shadowColor->setToolTip(text("改变所选灯光被遮挡区域的透射颜色。黑色为普通遮光，彩色产生有色阴影；阴影不透明度控制强弱，软阴影控制边缘模糊。每盏灯独立计算投向其他图层的阴影。"));
    connect(shadowColor,&QPushButton::clicked,this,[this]{pickLightColor(true);});
    // Legacy v1 receiver-Z data remains readable; v2 receives on actual selectable materials.
    lightFields[7]->parentWidget()->hide();if(auto*label=lightForm->labelForField(lightFields[7]->parentWidget()))label->hide();
    initV2(layerForm,editor->layerPropertiesForm,lightForm);initV3(layerForm,nullptr,lightForm);initV380Lighting(editor->layerPropertiesForm,lightForm);
    card("spatial.assembly-section390")->addWidget(structurePanel);
    structurePanel->findChild<QPushButton*>("spatial.structure-expand33")->setProperty("sectionTitle",true);
    sections->addStretch();sections->setSizeConstraint(QLayout::SetMinimumSize);
    // Commit the card heights before Qt restores the scroll position after a fold.
    for(const auto*key:{"spatial.layers-fold390","spatial.camera-fold390","spatial.structure-expand33"}){
        auto*toggle=pageBody->findChild<QPushButton*>(key);
        connect(toggle,&QPushButton::toggled,pageBody,[sections,pageBody]{
            sections->activate();pageBody->updateGeometry();
        });
    }
    assemblyLink=new QPushButton;assemblyLink->setObjectName("spatial.assembly-link390");
    editor->layerPropertiesForm->insertRow(0,assemblyLink);assemblyLink->hide();
    connect(assemblyLink,&QPushButton::clicked,this,[this,editorScroll]{
        auto*fold=structurePanel->findChild<QPushButton*>("spatial.structure-expand33");
        if(fold)fold->setChecked(true);
        QTimer::singleShot(0,this,[this,editorScroll]{editorScroll->ensureWidgetVisible(structurePanel);});
    });
    // Move existing fields, not their state: bindings, keyframes and undo stay intact.
    auto*lightPage=lightForm->parentWidget();
    auto moveField=[lightForm](QWidget*field,QFormLayout*to,int index=-1){
        auto row=lightForm->takeRow(field);
        if(!row.fieldItem)return;
        if(index<0)index=to->rowCount();
        if(row.labelItem)to->insertRow(index,row.labelItem->widget(),field);
        else to->insertRow(index,field);
        delete row.labelItem;delete row.fieldItem;
    };
    moveField(fxEnabled,lightForm,0);fxEnabled->setText(text("① 开启舞台灯光"));
    auto*guide=new QLabel;guide->setObjectName("spatial.light-guide390");guide->setWordWrap(true);
    guide->setStyleSheet("color:#a4c8ed;padding:3px 0;");lightForm->insertRow(1,guide);
    lightEnabled->setText(text("② 用这盏灯照亮图层"));lightVisible->setText(text("画面中显示灯具本身"));
    moveField(lightEnabled,lightForm,3);
    moveField(lightVisible,lightForm,4);
    auto*advanced=new QPushButton;advanced->setObjectName("spatial.light-advanced390");advanced->setCheckable(true);
    auto*detail=new QWidget;auto*detailForm=new QFormLayout(detail);detailForm->setContentsMargins(4,2,0,4);
    detailForm->setVerticalSpacing(3);detailForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    for(int i:{0,1,2})moveField(lightFields[i]->parentWidget(),detailForm);
    moveField(lightBind,detailForm);
    for(auto*field:lightExtra)moveField(field->parentWidget(),detailForm);
    for(auto*field:rimFields)moveField(field->parentWidget(),detailForm);
    moveField(shadows,detailForm);moveField(lightFields[6]->parentWidget(),detailForm);
    auto shadowRowItems=lightForm->takeRow(shadowRow);
    detailForm->addRow(shadowRowItems.labelItem->widget(),shadowRow);delete shadowRowItems.labelItem;
    moveField(allReceivers,detailForm);moveField(receiverList,detailForm);
    lightForm->addRow(advanced);lightForm->addRow(detail);
    auto*framing=new QPushButton(text("舞台画幅 · 前往 FX 特效 →"));framing->setObjectName("spatial.framing390");lightForm->addRow(framing);
    connect(framing,&QPushButton::clicked,this,[this]{
        tabs->setCurrentWidget(fxPanel);
        if(!model.hasWidescreen())message(text("点击「添加效果对象」，选择「舞台 · 转场与画幅」。"));
        else fxPanel->revealFraming();
    });
    shadowOptions=[this,detailForm,shadowRow,visible=-1](bool show)mutable{
        if(visible==int(show))return;visible=int(show);
        for(auto*w:{lightExtra[2]->parentWidget(),lightFields[6]->parentWidget(),static_cast<QWidget*>(allReceivers),static_cast<QWidget*>(receiverList)})
            detailForm->setRowVisible(w,show);
        detailForm->setRowVisible(shadowRow,show);
    };
    shadowOptions(shadows->isChecked());
    moveField(lightPage->findChild<QPushButton*>("spatial.remove-light"),lightForm);
    auto showDetail=[advanced,detail](bool on){detail->setVisible(on);advanced->setText(text(on?"▾ 收起位置、绑定与阴影":"▸ 位置、绑定与阴影"));};
    connect(advanced,&QPushButton::toggled,detail,showDetail);showDetail(false);
    lightForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    for(auto*form:lightPage->findChildren<QFormLayout*>())
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    for(auto*combo:lightPage->findChildren<QComboBox*>()){
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(4);
        combo->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    }
    for(auto*slider:lightPage->findChildren<QSlider*>())slider->setMinimumWidth(28);
    for(auto*field:lightPage->findChildren<QDoubleSpinBox*>())field->setMinimumWidth(66);
    if(auto*row=lightPage->findChild<QHBoxLayout*>("spatial.add-light-row380"))
        for(int i=0;i<row->count();++i)row->itemAt(i)->widget()->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    stageChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    stageChoice->setMinimumContentsLength(4);
    fxPanel=new FxPanel(&model);tabs->addTab(fxPanel,text("FX 特效"));fxPanel->changed=[this]{commit();};
    fxPanel->editParameter=[this](const std::string&owner,const std::string&effect,const std::string&key,double v){if(auto handle=timelineFxHandle(model,owner,effect))return editor->editExternal(*handle,key,v);return false;};
    fxPanel->editStageParameter=[this](const std::string&key,double value){return editor->editExternal(widescreenHandle,key,value);};
    fxPanel->editGeneratorParameter=[this](const std::string&id,const std::string&key,double value){if(auto handle=resolveTimelineObject(model,{TimelineKind::Generator,id,{}}))return editor->editExternal(*handle,key,value);return false;};
    fxPanel->selectAnimation=[this,editorScroll,layerFold](const TimelineRef&ref){
        if(auto handle=resolveTimelineObject(model,ref)){
            tabs->setCurrentIndex(0);layerFold->setChecked(true);editor->selectTimelineObject(*handle);
            editor->timeline->revealObject(*handle);
            editorScroll->ensureWidgetVisible(editor->timeline,0,4);
        }
    };
    const auto fxPreviewTarget=std::make_shared<QString>();
    fxPanel->previewDocument=[this,fxPreviewTarget](const StageModel&preview){if(stageUuid.isEmpty())return;if(fxPreviewTarget->isEmpty())*fxPreviewTarget=stageUuid;auto*s=obs_get_source_by_uuid(fxPreviewTarget->toUtf8().constData());if(s){auto*d=modelData(preview);stagePreviewSettings(s,d);obs_data_release(d);obs_source_release(s);}};
    fxPanel->cancelPreview=[fxPreviewTarget](const StageModel&baseline){if(fxPreviewTarget->isEmpty())return;auto*s=obs_get_source_by_uuid(fxPreviewTarget->toUtf8().constData());if(s){auto*d=modelData(baseline);stagePreviewSettings(s,d);obs_data_release(d);obs_source_release(s);}fxPreviewTarget->clear();};
    fxPanel->applyDocument=[this](const StageModel&next){editor->applyDocument(next);};
    // Depth-of-field remains available with the shared layer inspector.
    focusField=number(editor->layerPropertiesForm,"焦平面距离","spatial.focus-distance",10,100000,50);apertureField=number(editor->layerPropertiesForm,"景深强度 / 像素","spatial.aperture",0,20,.5);
    connect(focusField,&QDoubleSpinBox::valueChanged,this,[this](double v){if(!loading){model.focusDistance=v;commit();}});
    connect(apertureField,&QDoubleSpinBox::valueChanged,this,[this](double v){if(!loading){model.aperture=v;commit();}});
    presetPanel=new spatial::presets::PresetPanel(&model);tabs->addTab(presetPanel,text("预设"));
    presetPanel->message=[this](QString s,bool error){message(s,error);};
    presetPanel->previewDocument=[this,previewToken=uint64_t{0}](const StageModel& next)mutable{if(stageUuid.isEmpty()){message(text("请先创建舞台并导入素材。"),true);return;}presetPreviewStage=stageUuid;auto*s=obs_get_source_by_uuid(stageUuid.toUtf8().constData());if(s){auto preview=next;preview.timelinePreview=true;preview.playing=true;auto*published=stageGetSettings(s);const auto token=uint64_t(obs_data_get_int(published,"play_token"));obs_data_release(published);const auto advance=[](uint64_t value){return value<9007199254740991ULL?value+1:0;};previewToken=advance(previewToken);if(previewToken==token)previewToken=advance(previewToken);preview.playToken=previewToken;auto*d=modelData(preview);stagePreviewSettings(s,d);obs_data_release(d);obs_source_release(s);}};
    presetPanel->cancelPreview=[this]{auto*s=presetPreviewStage.isEmpty()?nullptr:obs_get_source_by_uuid(presetPreviewStage.toUtf8().constData());if(s){auto*d=modelData(model);stagePreviewSettings(s,d);obs_data_release(d);obs_source_release(s);}presetPreviewStage.clear();};
    presetPanel->applyDocument=[this](const StageModel& next){if(stageUuid.isEmpty()){message(text("请先创建舞台。"),true);return;}presetPanel->cancelCurrentPreview();editor->applyDocument(next);};
    auto*projectPanel=new spatial::projects::ProjectPanel;tabs->addTab(projectPanel,text("工程管理"));projectPanel->changed=[this]{refreshScene(true);};
    status=new QLabel(text("新建舞台，或创建演示开始体验。"));status->setObjectName("spatial.status");status->setWordWrap(true);column->addWidget(status);performance=new QLabel;performance->setObjectName("spatial.performance");performance->setWordWrap(true);performance->setStyleSheet("color:#92a0b5;font-size:10px;");column->addWidget(performance);
    saveTimer=new QTimer(this);saveTimer->setSingleShot(true);saveTimer->setInterval(400);connect(saveTimer,&QTimer::timeout,this,[]{obs_frontend_save();});
    connect(create,&QPushButton::clicked,this,[this]{createStage();});connect(refresh,&QPushButton::clicked,this,[this]{refreshScene(true);});connect(demo,&QPushButton::clicked,this,[this]{createDemo();});connect(stageChoice,&QComboBox::currentIndexChanged,this,[this]{if(!loading){stageUuid=stageChoice->currentData().toString();loadStage();}});
    connect(layerVisible,&QCheckBox::toggled,this,[this](bool v){int row=selectedLayer();if(!loading&&row>=0&&size_t(row)<model.layers.size()){model.layers[size_t(row)].visible=v;commit();}});
    connect(lightEnabled,&QCheckBox::toggled,this,[this](bool v){if(!loading){selectedLight().enabled=v;if(v){selectedLight().present=true;if(selectedLight().instanceId.empty())selectedLight().instanceId=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();}commit();syncV380Lighting();}});connect(shadows,&QCheckBox::toggled,this,[this](bool v){if(!loading){selectedLight().shadows=v;commit();syncV380Lighting();}});
    editor->clockChanged=[this]{cameraPanel->stopPreview();if(presetPanel)presetPanel->cancelCurrentPreview();
        auto&p=model.program;
        if(!p.cards&&p.linked&&!p.clips.empty()&&!p.hold){
            if(editor->seeking)p.cursor=toTime(model.timelinePosition)%p.duration();
            else if(!model.playing){
                auto*source=obs_get_source_by_uuid(stageUuid.toUtf8().constData());
                if(source)p.cursor=toTime(stageStats(source).cameraTime)%p.duration();
                obs_source_release(source);
            }
            p.playing=model.playing;++p.command;commit();syncEvaluatedFields();return;
        }
        auto*s=obs_get_source_by_uuid(stageUuid.toUtf8().constData());if(s){stageApplyClock(s,model.timelinePosition,model.playing,model.timelinePreview,model.playToken);obs_source_release(s);saveTimer->start();}syncEvaluatedFields();};editor->changed=[this]{syncEvaluatedFields();commit();};editor->layerSelected=[this](int){syncLayerFields();};editor->removeObjectRequested=[this]{confirmRemoveLayer();};editor->message=[this](QString s,bool error){message(s,error);};
    connect(tabs,&QTabWidget::currentChanged,this,[this](int i){if(i!=3&&presetPanel)presetPanel->cancelCurrentPreview();else if(presetPanel&&i==3){const int row=selectedLayer();presetPanel->openForLayer(row>=0&&size_t(row)<model.layers.size()?model.layers[size_t(row)].instanceId:std::string{});}});refresh->hide();demo->hide();installHoverHelp(this);auto*timer=new QTimer(this);timer->setInterval(750);connect(timer,&QTimer::timeout,this,[this]{refreshScene();updateStats();});timer->start();refreshScene(true);
}
void SpatialDock::message(const QString&s,bool error){status->setText(s);status->setToolTip(s);status->setStyleSheet(error?"color:#ff8989;":"color:#a4c8ed;");}
void SpatialDock::pickLightColor(bool shadow){
    if(stageUuid.isEmpty())return;
    if(lightColorDialog){lightColorDialog->raise();lightColorDialog->activateWindow();return;}
    if(presetPanel)presetPanel->cancelCurrentPreview();
    const auto document=stageUuid;const int index=lightChoice->currentIndex();const auto baseline=model;
    const auto evaluated=evaluateLight(model,lightHandleBase-index,toTime(model.timelinePosition),model.playing||model.timelinePreview);const auto original=shadow?evaluated.shadowColor:evaluated.color;
    auto*dialog=new QColorDialog(QColor::fromRgbF(float(original.x),float(original.y),float(original.z)),this);
    lightColorDialog=dialog;dialog->setObjectName(shadow?"spatial.shadow-color-dialog361":"spatial.light-color-dialog361");
    dialog->setWindowTitle(text(shadow?"阴影颜色 · 实时预览":"灯光颜色 · 实时预览"));
    dialog->setOption(QColorDialog::DontUseNativeDialog);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowModality(Qt::WindowModal);
    connect(dialog,&QColorDialog::currentColorChanged,this,[this,document,index,baseline,shadow](const QColor& c){
        if(!c.isValid()||document!=stageUuid)return;
        auto preview=baseline;std::string error;const auto key=std::string(shadow?"shadowColor.":"color.");if(!writeAnimatedValue(preview,lightHandleBase-index,key+"r",c.redF(),error)||!writeAnimatedValue(preview,lightHandleBase-index,key+"g",c.greenF(),error)||!writeAnimatedValue(preview,lightHandleBase-index,key+"b",c.blueF(),error)){message(QString::fromStdString(error),true);return;}
        auto*s=obs_get_source_by_uuid(document.toUtf8().constData());if(s){auto*d=modelData(preview);stagePreviewSettings(s,d);obs_data_release(d);obs_source_release(s);}
        setColorValuePreview(shadow?shadowColorPreview:lightColorPreview,c);
    });
    connect(dialog,&QDialog::finished,this,[this,dialog,document,index,baseline,shadow](int result){
        auto*s=obs_get_source_by_uuid(document.toUtf8().constData());if(s){auto*d=modelData(baseline);stagePreviewSettings(s,d);obs_data_release(d);obs_source_release(s);}
        if(lightColorDialog==dialog)lightColorDialog.clear();
        if(result==QDialog::Accepted&&document==stageUuid&&index==lightChoice->currentIndex()&&index>=0&&size_t(index)<=model.extraLights.size()){
            const auto c=dialog->currentColor();auto next=baseline;std::string error;const auto key=std::string(shadow?"shadowColor.":"color.");if(writeAnimatedValue(next,lightHandleBase-index,key+"r",c.redF(),error)&&writeAnimatedValue(next,lightHandleBase-index,key+"g",c.greenF(),error)&&writeAnimatedValue(next,lightHandleBase-index,key+"b",c.blueF(),error))editor->applyDocument(next);else message(QString::fromStdString(error),true);
        }
        syncLight();
    });dialog->open();
}
SpatialDock::~SpatialDock(){if(cameraPanel){cameraPanel->stopPreview();cameraPanel->previewCamera={};}if(structurePanel){structurePanel->cancelCurrentPreview();structurePanel->cancelPreview={};structurePanel->previewDocument={};structurePanel->applyDocument={};}if(fxPanel){fxPanel->cancelColorEdit();fxPanel->previewDocument={};fxPanel->cancelPreview={};fxPanel->applyDocument={};fxPanel->changed={};fxPanel->editParameter={};}if(lightColorDialog)lightColorDialog->reject();if(presetPanel){presetPanel->cancelCurrentPreview();presetPanel->cancelPreview={};presetPanel->previewDocument={};presetPanel->applyDocument={};presetPanel->message={};}}
void SpatialDock::commit(){
    if(presetPanel){presetPanel->cancelCurrentPreview();presetPanel->refresh();}
    if(fxPanel)fxPanel->refresh();if(loading||stageUuid.isEmpty())return;auto*source=obs_get_source_by_uuid(stageUuid.toUtf8().constData());if(!source)return;
    auto*settingsData=modelData(model);stageApplySettings(source,settingsData);obs_data_release(settingsData);obs_source_release(source);syncTimeline();if(structurePanel)structurePanel->refresh(model,selectedLayer());saveTimer->start();message(text("更改已应用；OBS 配置将自动保存。"));
}
void SpatialDock::loadStage(){
    if(cameraPanel)cameraPanel->resetDocument();
    if(structurePanel)structurePanel->cancelCurrentPreview();
    if(fxPanel)fxPanel->cancelColorEdit();
    if(lightColorDialog)lightColorDialog->reject();
    if(presetPanel)presetPanel->cancelCurrentPreview();
    if(editor&&editorStageUuid!=stageUuid){for(auto*d:cameraPanel->findChildren<QDialog*>())if(d->isVisible())d->reject();
        editor->resetDocument();editorStageUuid=stageUuid;}
    auto*source=stageUuid.isEmpty()?nullptr:obs_get_source_by_uuid(stageUuid.toUtf8().constData());
    if(source){std::string notice;auto*settingsData=stageGetSettings(source,&notice);
        model=readModel(settingsData);
        if(!notice.empty())model.migrationNotice=notice;
        obs_data_release(settingsData);obs_source_release(source);}else model={};for(auto&layer:model.layers)if(!layer.hasDefault){layer.defaultPlane=layer.plane;layer.defaultOpacity=layer.opacity;layer.hasDefault=true;}syncControls();
    if(auto*add=findChild<QPushButton*>("spatial.import-layers390"))add->setEnabled(!stageUuid.isEmpty());
    message(stageUuid.isEmpty()?text("先新建舞台，再从当前场景导入图层。"):
        model.layers.empty()?text("点击「＋ 导入图层」，勾选要放进画面的素材。"):model.flatImport?text("画面已就绪。拖动图层调整遮挡，修改素材会影响所有机位。"):text("空间工程保留原纵深。移动机位只改变取景，不移动素材。"));
    if(!model.documentError.empty())message(QString::fromUtf8(model.documentError.c_str()),true);else if(!model.migrationNotice.empty())message(QString::fromStdString(model.migrationNotice),true);
}
void SpatialDock::syncControls(){
    if(presetPanel){presetPanel->setDocument(stageUuid);presetPanel->refresh();}
    if(fxPanel){fxPanel->setDocument(stageUuid);fxPanel->refresh(true);}
    loading=true;

    const double light[]={selectedLight().position.x,selectedLight().position.y,selectedLight().position.z,selectedLight().intensity,selectedLight().range,selectedLight().ambient,selectedLight().shadowOpacity,selectedLight().receiverZ};for(size_t i=0;i<8;++i)value(lightFields[i],light[i]);
    fxEnabled->setChecked(model.fx.enabled);lightEnabled->setChecked(selectedLight().enabled);shadows->setChecked(selectedLight().shadows);loading=false;syncLayers();syncKeys();syncV2();syncEvaluatedFields();
}
int SpatialDock::selectedLayer() const{return editor?editor->active:-1;}
void SpatialDock::syncLayers(){
    const bool was=loading;loading=true;
    for(auto&layer:model.layers){auto*source=obs_get_source_by_uuid(layer.sourceUuid.c_str());if(source&&!obs_source_removed(source))layer.label=obs_source_get_name(source);obs_source_release(source);}
    loading=was;syncTimeline();syncLayerFields();
}
void SpatialDock::syncLayerFields(){
    const int row=selectedLayer();const bool valid=row>=0&&size_t(row)<model.layers.size();const bool was=loading;loading=true;
    if(assemblyLink){
        const bool bound=valid&&!model.layers[row].assembly.parentInstanceId.empty();assemblyLink->setVisible(bound);
        if(bound){const auto&binding=model.layers[row].assembly;
            const auto parent=std::find_if(model.layers.begin(),model.layers.end(),[&](const auto&l){return l.instanceId==binding.parentInstanceId;});
            const auto name=parent==model.layers.end()?text("参考层不可用"):QString::fromStdString(layerDisplayName(*parent));
            assemblyLink->setText(parent==model.layers.end()?text("参考层不可用 · 检查装配"):(binding.role==SurfaceRole::Insert?text("插片 → "):text("接边 → "))+name+text(" · 查看装配"));
        }
    }
    layerVisible->setEnabled(valid);if(valid){QSignalBlocker b(layerVisible);layerVisible->setChecked(model.layers[size_t(row)].visible);}
    loading=was;syncLayerV2();if(structurePanel)structurePanel->refresh(model,valid?row:-1);
}
void SpatialDock::syncKeys(){syncTimeline();}
void SpatialDock::updateStats(){auto*source=stageUuid.isEmpty()?nullptr:obs_get_source_by_uuid(stageUuid.toUtf8().constData());if(!source){performance->setText(text("无空间舞台 · 原生 Qt6 Dock"));return;}const auto stats=stageStats(source);obs_source_release(source);performance->setText(QString::fromUtf8("%1 图层 · %2 个复用表面 · 提交均值 %3ms\nOBS 渲染均值 %4ms · 动画 %5s · 丢失源 %6").arg(model.layers.size()).arg(stats.textureAllocations).arg(stats.renders?double(stats.renderNanoseconds)/double(stats.renders)/1e6:0,0,'f',3).arg(double(obs_get_average_frame_time_ns())/1e6,0,'f',3).arg(stats.timeline,0,'f',1).arg(stats.missing));}
#endif




#include "dock_v380_lighting.inc"
