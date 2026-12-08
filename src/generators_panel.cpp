#include "generators_panel.hpp"
#include "fx_layout.hpp"
#include "scene_evaluator.hpp"
#include "widgets.hpp"
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

using namespace spatial;
namespace {
QString q(const std::string& text) { return QString::fromStdString(text); }
QString node(const std::string& id,const std::string& key) { return "spatial.generator380."+q(id)+"."+q(key); }
bool protectedTracks(const Generator& g) {
 return std::any_of(g.animation.begin(),g.animation.end(),[](const auto& track){return track.second.locked;});
}
}

GeneratorsPanel::GeneratorsPanel(StageModel* stage,const std::string& owner,QWidget* parent)
 : QWidget(parent),model(stage),ownerId(owner),column(new QVBoxLayout(this)) {
 setObjectName(owner.empty() ? QStringLiteral("spatial.generators380") : node(owner,"layerPanel"));
 setProperty("fxParameters",true);
 column->setContentsMargins(0,0,0,0);
 column->setSpacing(1);
}
GeneratorsPanel::~GeneratorsPanel(){cancelColorEdit();}
void GeneratorsPanel::showEvent(QShowEvent* event){QWidget::showEvent(event);refresh();}
void GeneratorsPanel::setFilter(const QString& text,bool onlyActive){search=text;enabledOnly=onlyActive;refresh();}
Generator* GeneratorsPanel::find(const std::string& id) {
 for(auto& g:model->generators)if(g.id==id && g.ownerInstanceId==ownerId)return &g;
 return nullptr;
}
void GeneratorsPanel::apply(StageModel next) {
 if(applyDocument)applyDocument(next);
 else {*model=std::move(next);if(changed)changed();}
 refresh();
}
void GeneratorsPanel::create(GeneratorType type) {
 if(model->generators.size()>=16)return;
 auto generator=makeGenerator(type);
 if(!ownerId.empty()){
  auto layer=std::find_if(model->layers.begin(),model->layers.end(),[this](const Layer& l){return l.instanceId==ownerId;});
  if(layer==model->layers.end()||layer->locked||!layer->fx.attached||!layer->fx.groups[7])return;
  if(type!=GeneratorType::Fire && layer->importWidth>0 && layer->importHeight>0){
   const auto evaluated=evaluateSceneAt(*model,toTime(model->timelinePosition),{},model->playing||model->timelinePreview);
   const auto& surface=evaluated.surfaces[size_t(layer-model->layers.begin())];
   if(surface.valid){
    setGeneratorValue(generator,"width",surface.width);
    setGeneratorValue(generator,"height",surface.height);
   }
  }
 }
 StageModel next=*model;
 generator.ownerInstanceId=ownerId;
 generator.enabled=true;
 next.generators.push_back(std::move(generator));
 apply(std::move(next));
}
void GeneratorsPanel::remove(const std::string& id) {
 const auto* g=find(id);
 if(!g||g->locked||protectedTracks(*g))return;
 if(QMessageBox::question(this,QStringLiteral("移除生成器"),QStringLiteral("移除此生成器及其全部关键帧？"),
                          QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
 StageModel next=*model;
 next.generators.erase(std::remove_if(next.generators.begin(),next.generators.end(),
                                     [&](const auto& item){return item.id==id&&item.ownerInstanceId==ownerId;}),next.generators.end());
 apply(std::move(next));
}
void GeneratorsPanel::cancelColorEdit(){if(colorDialog)colorDialog->reject();}
void GeneratorsPanel::syncEvaluatedValues(){
 if(!isVisible()||colorDialog)return;
 const auto time=toTime(model->timelinePosition);
 for(auto& row:rows)if(row.widget&&!row.widget->isHidden()){
  for(const auto& [id,updates]:row.updates)if(const auto* g=find(id)){
   const auto state=generatorAt(*g,time,model->playing||model->timelinePreview);
   for(const auto& update:updates)update(state);
  }
 }
}
void GeneratorsPanel::numeric(const std::string&id,const std::string&key,double value){if(auto*g=find(id)){if(g->locked)return;auto it=g->animation.find(key);if(it!=g->animation.end()&&it->second.locked)return;
 if(editParameter){editParameter(id,key,value);syncEvaluatedValues();return;}StageModel next=*model;for(auto&item:next.generators)if(item.id==id){auto track=item.animation.find(key);if(track!=item.animation.end()&&track->second.enabled&&!track->second.keys().empty())track->second.put({toTime(model->timelinePosition),value});else setGeneratorValue(item,key,value);}if(applyDocument)applyDocument(next);else{*model=std::move(next);if(changed)changed();}syncEvaluatedValues();}}
void GeneratorsPanel::editColor(const std::string&id,bool secondary){auto*g=find(id);if(!g||g->locked)return;cancelColorEdit();const std::string prefix=secondary?"color2":"color";for(const auto*channel:{"R","G","B"}){auto it=g->animation.find(prefix+channel);if(it!=g->animation.end()&&it->second.locked)return;}
 const StageModel baseline=*model;const auto state=generatorAt(*g,toTime(model->timelinePosition),model->playing||model->timelinePreview);const auto color=secondary?state.color2:state.color;
 auto*dialog=new QColorDialog(QColor::fromRgbF(color.x,color.y,color.z),this);colorDialog=dialog;dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setOption(QColorDialog::DontUseNativeDialog);dialog->setWindowTitle(QString::fromUtf8(secondary?"辅色":"主色"));
 auto draft=std::make_shared<StageModel>(baseline);connect(dialog,&QColorDialog::currentColorChanged,this,[this,id,prefix,baseline,draft](const QColor&c){*draft=baseline;for(auto&item:draft->generators)if(item.id==id){const double channels[]={c.redF(),c.greenF(),c.blueF()};int index=0;for(const auto*channel:{"R","G","B"}){const auto key=prefix+channel;auto it=item.animation.find(key);if(it!=item.animation.end()&&it->second.enabled&&!it->second.keys().empty())it->second.put({toTime(baseline.timelinePosition),channels[index]});else setGeneratorValue(item,key,channels[index]);++index;}}if(previewDocument)previewDocument(*draft);else{*model=*draft;if(changed)changed();}});
 connect(dialog,&QColorDialog::accepted,this,[this,draft,baseline]{colorDialog.clear();if(cancelPreview)cancelPreview(baseline);apply(*draft);});connect(dialog,&QColorDialog::rejected,this,[this,baseline]{colorDialog.clear();if(cancelPreview)cancelPreview(baseline);else if(previewDocument)previewDocument(baseline);else{*model=baseline;if(changed)changed();}syncEvaluatedValues();});dialog->open();
}

void GeneratorsPanel::refresh() {
 if(!isVisible()||colorDialog)return;
 const bool capacity=model->generators.size()<16;
 bool ownerLocked=false;
 QString targets;
 for(const auto& layer:model->layers){
  if(layer.instanceId==ownerId)ownerLocked=layer.locked;
  if(ownerId.empty())targets+=q(layer.instanceId)+"|"+q(layerDisplayName(layer))+";";
 }
 // Menu order is independent of the persisted type and shader dispatch index.
 constexpr GeneratorType displayOrder[]={GeneratorType::Rain,GeneratorType::Snow,GeneratorType::Sakura,
  GeneratorType::Confetti,GeneratorType::Dust,GeneratorType::CrossSparkle,GeneratorType::Bokeh,
  GeneratorType::NeonHeart,GeneratorType::Ember,GeneratorType::Fireworks,GeneratorType::Fire,
  GeneratorType::Cloud,GeneratorType::Sea};
 static_assert(std::size(displayOrder)==kGeneratorTypeCount);
 for(int index=0;index<kGeneratorTypeCount;++index){
  const auto type=displayOrder[index];
  const QString typeLabel=QString::fromUtf8(generatorTypeLabel(type));
  auto& slot=rows[size_t(index)];
  std::vector<const Generator*> instances;
  bool anyEnabled=false;
  QString shape;
  for(const auto& g:model->generators){
   if(g.type!=type||g.ownerInstanceId!=ownerId)continue;
   instances.push_back(&g);
   anyEnabled|=g.enabled;
   shape+=q(g.id)+"|"+q(g.label)+"|"+QString::number(g.enabled)+QString::number(g.locked)+";";
   for(const auto& [key,track]:g.animation)if(track.locked)shape+=q(key)+";";
  }
  const bool matches=(!enabledOnly||anyEnabled)&&(search.isEmpty()||typeLabel.contains(search,Qt::CaseInsensitive));
  shape+=QString::number(capacity)+QString::number(ownerLocked)+QString::number(enabledOnly)+QString::number(matches);
  if(anyEnabled)shape+=targets;
  if(slot.widget&&slot.signature==shape)continue;
  slot.signature=shape;
  slot.updates.clear();
  if(slot.widget){column->removeWidget(slot.widget);slot.widget->hide();slot.widget->deleteLater();}
  auto* group=new QWidget(this);
  slot.widget=group;
  column->insertWidget(index,group);
  group->setVisible(matches);
  if(!matches)continue;
  auto* stack=new QVBoxLayout(group);
  stack->setContentsMargins(0,0,0,0);
  stack->setSpacing(1);
  const auto scope=ownerId.empty()?std::string("global"):"layer."+ownerId;
  const auto key=std::string(generatorTypeId(type));
  if(instances.empty()){
   auto* check=new QCheckBox(typeLabel,group);
   check->setObjectName(node(scope,key+".create"));
   check->setEnabled(capacity&&!ownerLocked);
   check->setToolTip(capacity?(ownerId.empty()?QStringLiteral("添加到当前舞台，勾选后展开参数。"):QStringLiteral("添加到此素材实例，跟随它的位置和朝向。")):QStringLiteral("舞台已达到 16 个生成器上限。"));
   stack->addWidget(check);
   connect(check,&QCheckBox::clicked,this,[this,type](bool on){if(on)create(type);});
   continue;
  }
  for(size_t instance=0;instance<instances.size();++instance){
   const auto& g=*instances[instance];
   if(enabledOnly&&!g.enabled)continue;
   const auto id=g.id;
   auto* header=new QHBoxLayout;
   header->setSpacing(3);
   stack->addLayout(header);
   auto text=q(g.label);
   if(instance)text+=QStringLiteral(" · %1").arg(qulonglong(instance+1));
   auto* check=new QCheckBox(text,group);
   check->setMinimumWidth(32);
   check->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
   check->setObjectName(node(id,"enabled"));
   check->setToolTip(text+QStringLiteral("\n勾选后绘制并展开参数；取消会暂停绘制并保留设置。"));
   check->setChecked(g.enabled);
   check->setEnabled(!g.locked&&!ownerLocked);
   header->addWidget(check,1);
   connect(check,&QCheckBox::toggled,this,[this,id](bool on){
    StageModel next=*model;
    for(auto& entry:next.generators)if(entry.id==id&&!entry.locked)entry.enabled=on;
    apply(std::move(next));
   });
   if(ownerId.empty()&&instance==0){
    auto* add=new QToolButton(group);
    add->setText(QStringLiteral("＋"));
    add->setToolTip(QStringLiteral("再添加一个独立的同类对象。"));
    add->setObjectName(node(scope,key+".add"));
    add->setEnabled(capacity);
    header->addWidget(add);
    connect(add,&QToolButton::clicked,this,[this,type]{create(type);});
   }
   auto* keys=new QToolButton(group);
   keys->setText(QStringLiteral("◆"));
   keys->setToolTip(QStringLiteral("在时间轴中编辑此对象的关键帧。"));
   keys->setObjectName(node(id,"animation"));
   header->addWidget(keys);
   connect(keys,&QToolButton::clicked,this,[this,id]{if(selectAnimation)selectAnimation(id);});
   auto* lock=new QCheckBox(QStringLiteral("锁定"),group);
   lock->setObjectName(node(id,"locked"));
   lock->setChecked(g.locked);
   lock->setEnabled(!ownerLocked);
   lock->setToolTip(QStringLiteral("保护此生成器的参数和关键帧。"));
   header->addWidget(lock);
   connect(lock,&QCheckBox::toggled,this,[this,id](bool on){
    StageModel next=*model;
    for(auto& entry:next.generators)if(entry.id==id)entry.locked=on;
    apply(std::move(next));
   });
   auto* removeButton=new QToolButton(group);
   removeButton->setText(QStringLiteral("×"));
   removeButton->setObjectName(node(id,"remove"));
   removeButton->setEnabled(!ownerLocked&&!g.locked&&!protectedTracks(g));
   removeButton->setToolTip(QStringLiteral("移除此生成器及其关键帧。"));
   header->addWidget(removeButton);
   connect(removeButton,&QToolButton::clicked,this,[this,id]{remove(id);});
   if(g.enabled){
    auto* parameters=new QWidget(group);
    parameters->setObjectName(node(id,"parameters"));
    parameters->setEnabled(!g.locked&&!ownerLocked);
    stack->addWidget(parameters);
    buildParameters(parameters,g,slot.updates[id]);
   }
  }
 }
 syncEvaluatedValues();
}

void GeneratorsPanel::buildParameters(QWidget* parent,const Generator& g,std::vector<Update>& updates){
 const auto id=g.id;
 auto* form=new QFormLayout(parent);
 form->setContentsMargins(4,0,0,2);
 form->setVerticalSpacing(1);
 form->setHorizontalSpacing(5);
 configureFxForm(form);
 if(ownerId.empty()){
  auto* target=new QComboBox(parent);
  target->setObjectName(node(id,"target"));
  target->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  target->setMinimumContentsLength(4);
  target->addItem(QStringLiteral("世界坐标 / 不绑定"),QString());
  for(const auto& layer:model->layers)target->addItem(q(layerDisplayName(layer)),q(layer.instanceId));
  if(target->findData(q(g.targetInstanceId))<0)target->addItem(QStringLiteral("绑定素材已失效"),q(g.targetInstanceId));
  target->setCurrentIndex(target->findData(q(g.targetInstanceId)));
  target->setToolTip(QStringLiteral("跟随指定素材实例，可在素材轮廓外绘制；未绑定时使用世界坐标。"));
  form->addRow(QStringLiteral("跟随素材"),target);
  connect(target,&QComboBox::currentIndexChanged,this,[this,id,target](int){
   StageModel next=*model;
   for(auto& entry:next.generators)if(entry.id==id)entry.targetInstanceId=target->currentData().toString().toStdString();
   apply(std::move(next));
  });
  updates.push_back([target](const Generator& state){
   QSignalBlocker block(target);
   const int i=target->findData(q(state.targetInstanceId));
   if(target->currentIndex()!=i)target->setCurrentIndex(i);
  });
 }
 auto* side=new QComboBox(parent);
 side->setObjectName(node(id,"side"));
 side->addItems({QStringLiteral("目标前"),QStringLiteral("目标后"),QStringLiteral("前后都有")});
 side->setCurrentIndex(int(g.side));
 side->setToolTip(QStringLiteral("在目标平面的前方、后方或两侧生成。两侧共同使用数量预算。"));
 form->addRow(QStringLiteral("前后位置"),side);
 connect(side,&QComboBox::currentIndexChanged,this,[this,id](int index){
  StageModel next=*model;
  for(auto& entry:next.generators)if(entry.id==id)entry.side=GeneratorSide(index);
  apply(std::move(next));
 });
 updates.push_back([side](const Generator& state){QSignalBlocker block(side);side->setCurrentIndex(int(state.side));});
 for(const auto& p:generatorParameters(g.type)){
  const std::string key=p.id;
  if(key.rfind("color",0)==0)continue;
  auto* number=new QDoubleSpinBox(parent);
  number->setObjectName(node(id,key));
  number->setRange(p.minimum,p.maximum);
  const bool integer=key=="count"||key=="seed";
  number->setDecimals(integer?0:2);
  number->setSingleStep(integer?1:.01);
  number->setValue(generatorValue(g,key));
  number->setKeyboardTracking(false);
  auto* slider=new NumericSlider(number,integer);
  slider->setSliderRange(p.sliderMin,p.sliderMax);
  slider->setToolTip(QStringLiteral("可记录关键帧。需要超出滑条范围时，直接输入数值。"));
  const auto track=g.animation.find(key);
  slider->setEnabled(track==g.animation.end()||!track->second.locked);
  form->addRow(QString::fromUtf8(p.label),slider);
  compactFxNumber(slider,number);
  connect(number,&QDoubleSpinBox::valueChanged,this,[this,id,key](double value){numeric(id,key,value);});
  updates.push_back([number,slider,key](const Generator& state){
   const double value=generatorValue(state,key);
   if(std::abs(number->value()-value)>1.e-7){
    QSignalBlocker block(number);number->setValue(value);slider->refresh();
   }
  });
 }
 for(bool secondary:{false,true}){
  auto* row=new QWidget(parent);
  auto* layout=new QHBoxLayout(row);
  layout->setContentsMargins(0,0,0,0);layout->setSpacing(4);
  auto* preview=new QLabel(row);
  preview->setObjectName(node(id,secondary?"color2.preview":"color.preview"));
  auto* choose=new QPushButton(QStringLiteral("选择颜色"),row);
  choose->setObjectName(node(id,secondary?"color2":"color"));
  layout->addWidget(preview,1);layout->addWidget(choose);
  form->addRow(secondary?QStringLiteral("辅助色"):QStringLiteral("主色"),row);
  connect(choose,&QPushButton::clicked,this,[this,id,secondary]{editColor(id,secondary);});
  updates.push_back([preview,secondary](const Generator& state){
   const auto c=secondary?state.color2:state.color;
   const auto color=QColor::fromRgbF(c.x,c.y,c.z);
   if(preview->property("color").value<QColor>()!=color)setColorValuePreview(preview,color);
  });
 }
}
