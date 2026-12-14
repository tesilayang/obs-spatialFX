#include "fx_panel.hpp"
#include "fx_layout.hpp"
#include "generators_panel.hpp"
#include "gradient_editor.hpp"
#include <QLineEdit>
#include "widgets.hpp"
#include "timeline_object.hpp"
#include "hover_help.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QToolButton>
#include <QPushButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QFileDialog>
#include <QColorDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QSignalBlocker>
#include <QPointer>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <algorithm>
#include <vector>
#include <map>
using namespace spatial;
namespace {
QString q(const std::string&s){return QString::fromStdString(s);}
QString node(const std::string&instance,const std::string&key){return "spatial.fx34."+q(instance)+"."+q(key);}
QString parameterHelp(const std::string&help){auto text=q(help);text.remove(QRegularExpression(QStringLiteral("\\[shape=[^\\]]*\\]\\s*")));return text.trimmed();}
std::vector<int> parameterShapes(const std::string&help){std::vector<int> result;const auto match=QRegularExpression(QStringLiteral("\\[shape=([0-9,]+)\\]")).match(q(help));if(match.hasMatch())for(const auto&value:match.captured(1).split(','))result.push_back(value.toInt());return result;}
struct ConditionalFxRow {QPointer<QWidget> field,label;std::vector<int> modes;};
QIcon icon(int group){
 QPixmap px(28,28);px.fill(Qt::transparent);QPainter p(&px);p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(QColor("#c1c7ce"),1.4));p.setBrush(Qt::NoBrush);
 switch(group){
 case 1:for(int r:{4,7,10})p.drawEllipse(QPoint(14,14),r,r);break;
 case 2:p.drawLine(6,22,14,4);p.drawLine(14,4,23,22);p.drawLine(9,17,20,17);break;
 case 3:for(int x:{9,14,19})p.drawEllipse(QPoint(x,x==14?10:17),5,5);break;
 case 4:for(int i=0;i<8;++i){p.save();p.translate(14,14);p.rotate(i*45);p.drawLine(0,4,0,11);p.restore();}break;
 case 5:p.drawEllipse(6,5,16,16);p.drawLine(14,21,14,25);p.drawLine(10,24,18,24);break;
 case 6:p.drawRoundedRect(5,5,18,18,4,4);p.drawRoundedRect(8,8,12,12,2,2);break;
 case 7:p.drawArc(4,5,20,12,0,180*16);for(int x:{8,14,20})p.drawLine(x,16,x-2,23);break;
 case 8:for(int y:{6,10,14,18,22}){int x=y%8;p.drawLine(4+x,y,24-x,y);}break;
 case 9:p.drawLine(5,23,21,5);p.drawLine(21,5,24,8);p.drawLine(24,8,8,25);p.drawLine(5,23,8,25);break;
 case 10:for(int y:{7,14,21}){QPainterPath path;path.moveTo(3,y);path.cubicTo(10,y-9,18,y+9,25,y);p.drawPath(path);}break;
 case 11:p.drawPolygon(QPolygonF{QPointF(14,3),QPointF(24,9),QPointF(24,20),QPointF(14,26),QPointF(4,20),QPointF(4,9)});p.drawLine(4,9,14,15);p.drawLine(24,9,14,15);p.drawLine(14,15,14,26);break;
 case 12:p.drawRect(4,4,15,15);p.drawEllipse(10,10,14,14);break;
 default:p.drawRect(4,7,20,15);p.drawLine(4,7,14,2);p.drawLine(24,7,14,2);for(int x:{9,14,19})p.drawPoint(x,14);break;
 }return QIcon(px);
}
QToolButton* cardHeader(QVBoxLayout*body,const QString&caption,const QString&name){
 auto*head=new QHBoxLayout;auto*label=new QLabel(caption);label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);head->addWidget(label,1);auto*remove=new QToolButton;remove->setText("×");remove->setObjectName(name);head->addWidget(remove);body->addLayout(head);return remove;
}
QToolButton* groupButton(int group,const QString&name,bool active){
 const auto&metadata=fxGroups()[size_t(group-1)];
 auto*b=new QToolButton;b->setObjectName(name);b->setIcon(icon(group));b->setIconSize(QSize(24,24));b->setCheckable(true);b->setChecked(active);b->setMinimumWidth(20);b->setMaximumWidth(34);b->setMinimumHeight(30);b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);b->setToolTip(QString::fromUtf8(metadata.name)+"\n"+QString::fromUtf8(metadata.help)+QString::fromUtf8("\n点击启用并保持展开；子功能分别勾选。"));b->setStyleSheet("QToolButton { border:0; border-radius:3px; padding:0; } QToolButton:hover { background:#50565c; } QToolButton:checked { background:#426c32; border:1px solid #a6d873; }");return b;
}
QVBoxLayout* effectSection(const QString&name,const QString&caption){
 auto*panel=new QWidget;panel->setObjectName(name);panel->setProperty("fxSection",true);
   panel->setStyleSheet("QWidget[fxSection=\"true\"] { border:1px solid #555b62; border-radius:3px; }");auto*options=new QVBoxLayout(panel);options->setContentsMargins(5,3,5,4);options->setSpacing(1);auto*title=new QLabel(caption);title->setStyleSheet("font-weight:600;");options->addWidget(title);return options;
}
QToolButton* effectSwitch(QHBoxLayout*row,QCheckBox*check,const QString&name){
 check->setStyleSheet("QCheckBox { min-height:0; padding-top:0; padding-bottom:0; }");check->ensurePolished();check->setFixedHeight(std::max(17,check->fontMetrics().height()+2));row->addWidget(check,1);
     auto*keys=new QToolButton;keys->setText(QString::fromUtf8("◆"));keys->setObjectName(name);keys->setToolTip(QString::fromUtf8("在时间轴中编辑此效果的关键帧。"));keys->setEnabled(check->isChecked());row->addWidget(keys);
     return keys;
}
QFormLayout* parameterForm(QWidget*parameters){
 auto*form=new QFormLayout(parameters);configureFxForm(form);form->setContentsMargins(5,0,0,2);form->setVerticalSpacing(1);form->setHorizontalSpacing(6);form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);form->setLabelAlignment(Qt::AlignVCenter|Qt::AlignLeft);
     return form;
}
}
FxPanel::FxPanel(StageModel*m,QWidget*p):QWidget(p),model(m){setObjectName("spatial.fx-panel34");
 auto*page=new QVBoxLayout(this);page->setContentsMargins(6,6,6,6);page->setSpacing(4);
 setStyleSheet("QWidget[fxParameters=\"true\"] QDoubleSpinBox, QWidget[fxParameters=\"true\"] QComboBox, QWidget[fxParameters=\"true\"] QPushButton { min-height:0; padding-top:0; padding-bottom:0; }");
 auto*help=new QLabel(QString::fromUtf8("\"受光与光效\"中的局部受光使用独立附加灯，与灯光页舞台灯分开控制。"));help->setObjectName("spatial.fx-help34");help->setWordWrap(true);help->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Minimum);page->addWidget(help);
 auto*row=new QHBoxLayout;
 auto*add=new QPushButton(QString::fromUtf8("添加效果对象"));add->setObjectName("spatial.fx-add34");
 QPixmap plus(20,20);plus.fill(Qt::transparent);
 {QPainter painter(&plus);painter.setPen(QPen(add->palette().buttonText().color(),2));painter.drawLine(4,10,16,10);painter.drawLine(10,4,10,16);}
 add->setIcon(QIcon(plus));add->setIconSize(QSize(16,16));add->setToolTip(QString::fromUtf8("选择时间轴中的图层，为这个实例添加 FX。"));
 row->addWidget(add);
 auto*search=new QLineEdit;search->setObjectName("spatial.fx380.search");search->setPlaceholderText(QString::fromUtf8("搜索特效"));search->setMinimumWidth(28);search->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);row->addWidget(search,1);
 auto*active=new QCheckBox(QString::fromUtf8("仅看已启用"));active->setObjectName("spatial.fx380.enabled-only");active->setToolTip(QString::fromUtf8("只列出已勾选的图层特效。此筛选不改变画面。"));row->addWidget(active);page->addLayout(row);
 connect(add,&QPushButton::clicked,this,[this]{addObject();});
 connect(search,&QLineEdit::textChanged,this,[this](const QString&text){searchText=text;refresh(true);});
 connect(active,&QCheckBox::toggled,this,[this](bool on){enabledOnly=on;refresh(true);});
 generatorFold=new QToolButton;generatorFold->setObjectName("spatial.fx380.generator.fold");
 generatorFold->setText(QString::fromUtf8("粒子与生成 · 独立对象"));generatorFold->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
 generatorFold->setArrowType(Qt::RightArrow);generatorFold->setCheckable(true);page->addWidget(generatorFold,0,Qt::AlignLeft);
 scroll=new QScrollArea;scroll->setObjectName("spatial.fx-scroll34");scroll->setFrameShape(QFrame::NoFrame);
 scroll->setWidgetResizable(true);page->addWidget(scroll,1);
 auto*contents=new QWidget;column=new QVBoxLayout(contents);column->setContentsMargins(0,0,0,0);column->setSpacing(4);scroll->setWidget(contents);
 generators=makeGeneratorPanel({},contents);column->addWidget(generators);generators->hide();
 connect(generatorFold,&QToolButton::toggled,this,[this](bool open){
  generatorFold->setArrowType(open?Qt::DownArrow:Qt::RightArrow);generators->setVisible(open);
  if(open)scroll->verticalScrollBar()->setValue(0);
 });

 column->addStretch();refresh(true);installHoverHelp(this);
}
GeneratorsPanel* FxPanel::makeGeneratorPanel(const std::string& owner,QWidget* parent){
 auto* panel=new GeneratorsPanel(model,owner,parent);
 panel->changed=[this]{signature=layoutSignature();if(changed)changed();};panel->editParameter=[this](const std::string&id,const std::string&key,double value){if(editGeneratorParameter)return editGeneratorParameter(id,key,value);const auto handle=resolveTimelineObject(*model,{TimelineKind::Generator,id,{}});if(!handle)return false;std::string error;const bool ok=writeAnimatedValue(*model,*handle,key,value,error);if(ok&&changed)changed();return ok;};panel->applyDocument=[this](const StageModel&next){apply(next);};panel->previewDocument=[this](const StageModel&next){if(previewDocument)previewDocument(next);else{*model=next;if(changed)changed();}};panel->cancelPreview=[this](const StageModel&next){if(cancelPreview)cancelPreview(next);else{*model=next;if(changed)changed();}};panel->selectAnimation=[this](const std::string&id){if(selectAnimation)selectAnimation({TimelineKind::Generator,id,{}});};
 panel->setFilter(searchText,enabledOnly);
 return panel;
}
FxPanel::~FxPanel(){cancelColorEdit();}
void FxPanel::cancelColorEdit(){if(colorDialog)colorDialog->reject();if(generators)generators->cancelColorEdit();for(auto& panel:layerGenerators)if(panel)panel->cancelColorEdit();if(cards)for(auto*dialog:cards->findChildren<QColorDialog*>())dialog->reject();}
Layer*FxPanel::layer(const std::string&id){for(auto&l:model->layers)if(l.instanceId==id)return &l;return nullptr;}
void FxPanel::setDocument(const QString&id){if(document!=id){++colorDocument;cancelColorEdit();document=id;generatorFold->setChecked(false);signature.clear();refresh(true);}}
QString FxPanel::layoutSignature(const StageModel*source)const{const auto&state=source?*source:*model;QString next=document+"|";for(const auto&l:state.layers){next+=q(l.instanceId)+":"+q(l.label)+":"+QString::number(l.instanceNumber)+":"+QString::number(l.fx.attached)+":"+QString::number(l.locked)+"|";for(bool on:l.fx.groups)next+=QString::number(on);for(const auto&f:l.fx.effects)next+=q(f.instanceId)+":"+q(f.id)+":"+QString::number(f.enabled)+":"+QString::number(f.locked)+";";}next+="|stage:"+QString::number(state.hasWidescreen())+QString::number(state.widescreenGroup)+QString::number(state.widescreenEnabled)+QString::number(state.widescreenLocked);return next;}
void FxPanel::refresh(bool force){const auto next=layoutSignature();if(force||next!=signature){signature=next;rebuild();}if(generators){generators->setFilter(searchText,enabledOnly);}for(auto& panel:layerGenerators)if(panel)panel->refresh();if(!colorDialog)for(const auto& update:valueRefreshers)update();}
void FxPanel::apply(StageModel next){if(applyDocument)applyDocument(next);else{*model=std::move(next);if(changed)changed();}QPointer<FxPanel>self=this;QTimer::singleShot(0,this,[self]{if(self)self->refresh();});}
void FxPanel::syncEvaluatedValues(){if(colorDialog)return;for(const auto&refresh:valueRefreshers)refresh();if(generators)generators->syncEvaluatedValues();for(auto& panel:layerGenerators)if(panel)panel->syncEvaluatedValues();}
void FxPanel::revealFraming(){
 if(auto*search=findChild<QLineEdit*>("spatial.fx380.search"))search->clear();
 if(auto*active=findChild<QCheckBox*>("spatial.fx380.enabled-only"))active->setChecked(false);
 QTimer::singleShot(0,this,[this]{
  if(!cards)return;
  if(auto*group=cards->findChild<QToolButton*>("spatial.fx381.stage.group10")){
   if(group->isEnabled())group->setChecked(true);
   scroll->ensureWidgetVisible(group);group->setFocus();
  }
 });
}
void FxPanel::addObject(){QMenu menu(this);for(const auto&l:model->layers)if(!l.fx.attached){auto*action=menu.addAction(q(layerDisplayName(l)));const auto id=l.instanceId;connect(action,&QAction::triggered,this,[this,id]{StageModel next=*model;for(auto&item:next.layers)if(item.instanceId==id)item.fx.attached=true;apply(std::move(next));});}menu.addSeparator();auto*stage=menu.addAction(QString::fromUtf8("舞台 · 转场与画幅"));connect(stage,&QAction::triggered,this,[this]{if(model->hasWidescreen())return;StageModel next=*model;next.widescreenAttached=true;apply(std::move(next));});auto*button=findChild<QPushButton*>("spatial.fx-add34");stage->setEnabled(!model->hasWidescreen());menu.exec(button->mapToGlobal(QPoint(0,button->height())));}
void FxPanel::rebuild(){
 const int position=scroll->verticalScrollBar()->value();
 std::map<QString,bool>folds;if(cards)for(auto*b:cards->findChildren<QToolButton*>())if(b->objectName().endsWith(".fold"))folds[b->objectName()]=b->isChecked();layerGenerators.clear();valueRefreshers.clear();if(cards){column->removeWidget(cards);cards->hide();cards->deleteLater();}cards=new QWidget;auto*list=new QVBoxLayout(cards);list->setContentsMargins(0,0,0,0);list->setSpacing(4);column->insertWidget(1,cards);
 auto styleCard=[](QWidget*item){item->setProperty("fxCard",true);item->setStyleSheet("QWidget[fxCard=\"true\"] { border:1px solid #555b62; border-radius:3px; }");};
 for(const auto&entry:model->layers){if(!entry.fx.attached)continue;const auto id=entry.instanceId;auto*card=new QWidget;card->setObjectName(node(id,"card"));styleCard(card);auto*body=new QVBoxLayout(card);body->setContentsMargins(7,5,7,6);body->setSpacing(4);list->addWidget(card);auto*remove=cardHeader(body,q(layerDisplayName(entry)),node(id,"remove"));connect(remove,&QToolButton::clicked,this,[this,id]{auto*l=layer(id);if(!l||l->locked)return;for(const auto&f:l->fx.effects){if(f.locked)return;for(const auto&track:f.animation)if(track.second.locked)return;}if(hasLockedLayerGenerators(*model,id))return;if(QMessageBox::question(this,QString::fromUtf8("移除素材 FX"),QString::fromUtf8("移除此素材的所有 FX 及其关键帧？"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;StageModel next=*model;for(auto&item:next.layers)if(item.instanceId==id)item.fx={};removeLayerGenerators(next,id);apply(std::move(next));});
  auto*icons=new QHBoxLayout;icons->setSpacing(0);body->addLayout(icons);auto*details=new QWidget;auto*detailLayout=new QVBoxLayout(details);detailLayout->setContentsMargins(0,2,0,0);detailLayout->setSpacing(3);body->addWidget(details);auto panels=std::make_shared<std::array<QWidget*,10>>();
  for(int group=1;group<=10;++group){const size_t index=size_t(group-1);const auto&metadata=fxGroups()[index];auto*b=groupButton(group,node(id,"group"+std::to_string(group)),entry.fx.groups[index]);icons->addWidget(b);
   auto*options=effectSection(node(id,"section"+std::to_string(group)),QString::fromUtf8(metadata.name));auto*panel=options->parentWidget();detailLayout->addWidget(panel);panel->setVisible(entry.fx.groups[index]);(*panels)[index]=panel;
   if(group==8){auto* local=makeGeneratorPanel(id,panel);layerGenerators.push_back(local);options->addWidget(local);}
   // Keep the familiar direct checkbox + inline parameters. The family catalog
   // remains processing metadata; it no longer adds a UI navigation layer.
   for(const auto&definition:fxCatalog()){
    if(definition.displayGroup!=group||group==8||definition.id=="FX13.1")continue;
    const auto effectId=definition.id;std::vector<std::string>identities;
    for(const auto&f:entry.fx.effects)if(f.id==effectId)identities.push_back(f.instanceId);
    if(identities.empty()){
     std::string identity=effectId;int suffix=1;
     const auto taken=[&](const std::string&key){return std::any_of(entry.fx.effects.begin(),entry.fx.effects.end(),[&](const auto&f){return f.instanceId==key;});};
     while(taken(identity))identity=effectId+".direct"+std::to_string(suffix++);
     identities.push_back(identity);
    }
    for(size_t instance=0;instance<identities.size();++instance){
     const auto instanceId=identities[instance];const FxInstance*existing=nullptr;
     for(const auto&f:entry.fx.effects)if(f.instanceId==instanceId&&f.id==effectId){existing=&f;break;}
     auto*effectBody=new QWidget;effectBody->setObjectName(node(id,instanceId+".entry"));
     auto*effectLayout=new QVBoxLayout(effectBody);effectLayout->setContentsMargins(0,0,0,0);effectLayout->setSpacing(1);options->addWidget(effectBody);
     const QString keywords=q(definition.name)+" "+q(definition.help);
     effectBody->setVisible((!enabledOnly||(existing&&existing->enabled))&&(searchText.isEmpty()||keywords.contains(searchText,Qt::CaseInsensitive)));
     auto*row=new QHBoxLayout;row->setContentsMargins(0,0,0,0);row->setSpacing(3);
     auto*check=new QCheckBox(q(definition.name)+(instance?QString::fromUtf8(" · 实例 %1").arg(instance+1):QString()));
     check->setObjectName(node(id,instanceId+".enabled"));check->setProperty("fxProcessorId",q(effectId));check->setProperty("fxInstanceId",q(instanceId));check->setToolTip(q(definition.help));
     check->setChecked(existing&&existing->enabled);check->setEnabled(!entry.locked&&(!existing||!existing->locked));
     auto*keys=effectSwitch(row,check,node(id,instanceId+".animation"));
     connect(keys,&QToolButton::clicked,this,[this,id,instanceId]{if(selectAnimation)selectAnimation({TimelineKind::Fx,instanceId,id});});effectLayout->addLayout(row);
     auto*parameters=new QWidget(effectBody);parameters->setProperty("fxParameters",true);parameters->setObjectName(node(id,instanceId+".parameters"));
     parameterForm(parameters);
     parameters->setVisible(check->isChecked());parameters->setEnabled(!entry.locked&&(!existing||!existing->locked));effectLayout->addWidget(parameters);
     if(check->isChecked())buildParameters(id,instanceId,parameters);
     connect(check,&QCheckBox::toggled,this,[this,id,instanceId,effectId,parameters,keys,check](bool on){
      StageModel next=*model;Layer*l=nullptr;for(auto&item:next.layers)if(item.instanceId==id)l=&item;if(!l||l->locked)return;
      FxInstance*f=nullptr;for(auto&candidate:l->fx.effects)if(candidate.instanceId==instanceId&&candidate.id==effectId){f=&candidate;break;}
      if(f&&f->locked)return;
      if(!f){
       if(!on||l->fx.effects.size()>=256){QSignalBlocker block(check);check->setChecked(false);return;}
       auto added=makeFx(*fxDefinition(effectId));
       // Earlier v3.8 mode switches saved inactive settings. Restore these only
       // on explicit enable; opening the page never activates cached effects.
       for(const auto&other:l->fx.effects)for(const auto&cached:other.modeStates)if(cached.id==effectId)added=cached;
       added.instanceId=instanceId;added.locked=false;l->fx.effects.push_back(std::move(added));f=&l->fx.effects.back();
      }
      if(on&&fxFamilyId(effectId)=="quality.antialias")for(auto&other:l->fx.effects)if(other.instanceId!=instanceId&&fxFamilyId(other.id)=="quality.antialias")other.enabled=false;
      f->enabled=on;signature=layoutSignature(&next);
      if(applyDocument)applyDocument(next);else{*model=std::move(next);if(changed)changed();}
      if(on&&fxFamilyId(effectId)=="quality.antialias")for(auto*other:cards->findChildren<QCheckBox*>()){
       const auto processor=other->property("fxProcessorId").toString().toStdString();
       if(other!=check&&other->objectName().startsWith(node(id,""))&&fxFamilyId(processor)=="quality.antialias"){
        QSignalBlocker block(other);other->setChecked(false);if(auto*shortcut=cards->findChild<QToolButton*>(node(id,other->property("fxInstanceId").toString().toStdString()+".animation")))shortcut->setEnabled(false);if(auto*child=cards->findChild<QWidget*>(node(id,other->property("fxInstanceId").toString().toStdString()+".parameters")))child->hide();
       }
      }
      if(on)buildParameters(id,instanceId,parameters);parameters->setVisible(on);keys->setEnabled(on);
      if(enabledOnly){QPointer<FxPanel>self=this;QTimer::singleShot(0,this,[self]{if(self)self->refresh(true);});}
     });
    }
   }
   connect(b,&QToolButton::toggled,this,[this,id,index,panel,detailLayout](bool on){StageModel next=*model;for(auto&item:next.layers)if(item.instanceId==id){if(item.locked)return;item.fx.groups[index]=on;auto&order=item.fx.groupOrder;const int group=int(index)+1;order.erase(std::remove(order.begin(),order.end(),group),order.end());if(on)order.push_back(group);}signature=layoutSignature(&next);if(applyDocument)applyDocument(next);else{*model=std::move(next);if(changed)changed();}if(on){detailLayout->removeWidget(panel);detailLayout->addWidget(panel);}panel->setVisible(on);});
  }
  for(int group:entry.fx.groupOrder)if(group>=1&&group<=10&&entry.fx.groups[size_t(group-1)]){auto*w=(*panels)[size_t(group-1)];detailLayout->removeWidget(w);detailLayout->addWidget(w);}
 }
 if(model->hasWidescreen()){auto*global=new QWidget;global->setObjectName("spatial.fx380.global");styleCard(global);auto*layout=new QVBoxLayout(global);layout->setContentsMargins(7,5,7,6);layout->setSpacing(4);list->addWidget(global);
  auto*remove=cardHeader(layout,QString::fromUtf8("舞台"),"spatial.fx381.stage.remove");
  remove->setToolTip(QString::fromUtf8("移除舞台黑边和对应的关键帧"));
  remove->setEnabled(!model->widescreenLocked);
  connect(remove,&QToolButton::clicked,this,[this]{
   const auto scene=document;
   if(QMessageBox::question(this,QString::fromUtf8("移除舞台黑边"),QString::fromUtf8("移除 21:9 黑边及其关键帧？"),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes||document!=scene)return;
   StageModel next=*model;
   if(!removeWidescreen(next)){QMessageBox::information(this,QString::fromUtf8("无法移除"),QString::fromUtf8("请先解锁黑边对象和参数轨。"));return;}
   apply(std::move(next));
  });
  auto*group=groupButton(10,"spatial.fx381.stage.group10",model->widescreenGroup);
  group->setEnabled(!model->widescreenLocked);layout->addWidget(group,0,Qt::AlignLeft);
  auto*options=effectSection("spatial.fx381.stage.section10",QString::fromUtf8(fxGroups()[9].name));
  auto*section=options->parentWidget();layout->addWidget(section);section->setVisible(group->isChecked());
  auto*entry=new QWidget;auto*effectLayout=new QVBoxLayout(entry);effectLayout->setContentsMargins(0,0,0,0);effectLayout->setSpacing(1);options->addWidget(entry);
  const auto keywords=QString::fromUtf8("舞台 转场与画幅 21:9 黑边 切入");
  entry->setVisible((!enabledOnly||model->widescreenEnabled)&&keywords.contains(searchText,Qt::CaseInsensitive));
  auto*row=new QHBoxLayout;row->setSpacing(3);effectLayout->addLayout(row);
  auto*enabled=new QCheckBox(QString::fromUtf8("21:9 黑边"));enabled->setObjectName("spatial.fx380.widescreen.enabled");
  enabled->setChecked(model->widescreenEnabled);enabled->setEnabled(!model->widescreenLocked);
  auto*keys=effectSwitch(row,enabled,"spatial.fx381.widescreen.animation");
  connect(keys,&QToolButton::clicked,this,[this]{if(selectAnimation)selectAnimation({TimelineKind::Widescreen,"widescreen",{}});});
  auto*body=new QWidget;body->setProperty("fxParameters",true);body->setVisible(enabled->isChecked());
  auto*form=parameterForm(body);effectLayout->addWidget(body);
  connect(group,&QToolButton::toggled,this,[this,section](bool on){
   if(model->widescreenLocked)return;
   StageModel next=*model;next.widescreenGroup=on;signature=layoutSignature(&next);
   section->setVisible(on);apply(std::move(next));
  });
  connect(enabled,&QCheckBox::toggled,this,[this,body,keys,entry](bool on){
   if(model->widescreenLocked)return;
   StageModel next=*model;next.widescreenAttached=true;next.widescreenEnabled=on;signature=layoutSignature(&next);
   keys->setEnabled(on);body->setVisible(on);entry->setVisible(on||!enabledOnly);apply(std::move(next));
  });
  auto*n=new QDoubleSpinBox;n->setObjectName("spatial.fx380.widescreen.progress");n->setRange(0,1);n->setDecimals(2);n->setSingleStep(.01);n->setFixedHeight(22);n->setValue(model->widescreenProgress);auto*slider=new NumericSlider(n,false);slider->setFixedHeight(22);slider->setEnabled(!model->widescreenLocked);form->addRow(QString::fromUtf8("黑边切入"),slider);compactFxNumber(slider,n);connect(n,&QDoubleSpinBox::valueChanged,this,[this](double value){if(editStageParameter)editStageParameter("widescreenProgress",value);else{std::string error;if(writeAnimatedValue(*model,widescreenHandle,"widescreenProgress",value,error)&&changed)changed();}syncEvaluatedValues();});valueRefreshers.push_back([this,n=QPointer<QDoubleSpinBox>(n),slider=QPointer<NumericSlider>(slider)]{if(n){QSignalBlocker block(n);n->setValue(evaluatedValue(*model,widescreenHandle,"widescreenProgress",toTime(model->timelinePosition),model->playing||model->timelinePreview));if(slider)slider->refresh();}});
 }
 for(auto*b:cards->findChildren<QToolButton*>())if(auto it=folds.find(b->objectName());it!=folds.end())b->setChecked(it->second);QPointer<QWidget>currentCards=cards;QTimer::singleShot(0,this,[this,position,currentCards]{if(scroll&&currentCards==cards){column->activate();scroll->verticalScrollBar()->setValue(position);}});installHoverHelp(cards);
}

void FxPanel::buildParameters(const std::string&id,const std::string&instanceId,QWidget*parameters){if(parameters->property("built").toBool())return;auto*l=layer(id);auto*f=l?findFx(l->fx,instanceId):nullptr;if(!f)return;const auto effectId=f->id;auto*definition=fxDefinition(effectId);if(!definition)return;parameters->setProperty("built",true);auto*form=static_cast<QFormLayout*>(parameters->layout());
     // Keep UI initialization independent of model storage: changed() may replace the model.
     const FxInstance initial=*f;
     auto edit=[this,id,instanceId,effectId](std::function<void(FxInstance&)>fn){if(auto*l=layer(id))if(auto*f=findFx(l->fx,instanceId)){fn(*f);if(changed)changed();}};
     auto numeric=[this,id,instanceId](const std::string&key,double value){if(editParameter){editParameter(id,instanceId,key,value);syncEvaluatedValues();return;}const auto handle=timelineFxHandle(*model,id,instanceId);if(!handle)return;std::string error;if(writeAnimatedValue(*model,*handle,key,value,error)&&changed)changed();syncEvaluatedValues();};
     auto evaluated=[this,id,instanceId](const std::string&key){const auto handle=timelineFxHandle(*model,id,instanceId);return handle?evaluatedValue(*model,*handle,key,toTime(model->timelinePosition),model->playing||model->timelinePreview):0.;};
     auto conditionalRows=std::make_shared<std::vector<ConditionalFxRow>>();
     auto updateVisibility=[conditionalRows](int selected){for(const auto&row:*conditionalRows){const bool visible=std::find(row.modes.begin(),row.modes.end(),selected)!=row.modes.end();if(row.field)row.field->setVisible(visible);if(row.label)row.label->setVisible(visible);}};
     auto registerRow=[form,effectId,conditionalRows](const FxParameter&meta,QWidget*field){auto*label=form->labelForField(field);const auto help=parameterHelp(meta.help);field->setToolTip(help);if(label)label->setToolTip(help);std::vector<int> modes;if(effectId=="FX12.0"||effectId=="FX12.9")modes=parameterShapes(meta.help);else if(effectId=="FX11.0"&&meta.key=="radius")modes={0};if(!modes.empty())conditionalRows->push_back({field,label,std::move(modes)});};
     for(size_t j=0;j<definition->parameters.size();++j){const auto&meta=definition->parameters[j];if((effectId=="FX07.2"||effectId=="FX08.9"||effectId=="FX08.90")&&meta.key=="mode")continue;if(effectId=="FX12.9"&&meta.key=="reverse"){auto*reverse=new QCheckBox;reverse->setObjectName(node(id,instanceId+"."+meta.key));reverse->setChecked(initial.values[j]>0.5);form->addRow(q(meta.label),reverse);registerRow(meta,reverse);valueRefreshers.push_back([reverse=QPointer<QCheckBox>(reverse),evaluated,key=meta.key]{if(reverse){QSignalBlocker block(reverse);reverse->setChecked(evaluated(key)>.5);}});connect(reverse,&QCheckBox::toggled,this,[numeric,key=meta.key](bool on){numeric(key,on?1.0:0.0);});}
      else if(!meta.choices.empty()){auto*mode=new QComboBox;compactFxCombo(mode);mode->setFixedHeight(22);mode->setObjectName(node(id,instanceId+"."+meta.key));for(auto&choice:meta.choices)mode->addItem(q(choice));mode->setCurrentIndex(int(initial.values[j]));form->addRow(q(meta.label),mode);registerRow(meta,mode);const bool selector=(effectId=="FX12.0"&&meta.key=="shape")||((effectId=="FX11.0"||effectId=="FX12.9")&&meta.key=="mode");valueRefreshers.push_back([mode=QPointer<QComboBox>(mode),evaluated,key=meta.key,updateVisibility,selector]{if(mode){QSignalBlocker block(mode);const int value=int(evaluated(key));mode->setCurrentIndex(value);if(selector)updateVisibility(value);}});connect(mode,&QComboBox::currentIndexChanged,this,[numeric,key=meta.key,selector,updateVisibility](int v){if(selector)updateVisibility(v);numeric(key,v);});}
      else {auto*n=new QDoubleSpinBox;n->setObjectName(node(id,instanceId+"."+meta.key));n->setRange(meta.minimum,meta.maximum);const bool integer=meta.key=="count"||meta.key=="seed"||meta.key=="segments";n->setDecimals(integer?0:2);n->setSingleStep(integer?1:.01);n->setValue(initial.values[j]);n->setKeyboardTracking(false);n->setFixedHeight(22);auto*slider=new NumericSlider(n,integer);slider->setFixedHeight(22);if(meta.maximum-meta.minimum<=2000)slider->setSliderRange(meta.minimum,meta.maximum);form->addRow(q(meta.label),slider);compactFxNumber(slider,n);registerRow(meta,slider);valueRefreshers.push_back([n=QPointer<QDoubleSpinBox>(n),slider=QPointer<NumericSlider>(slider),evaluated,key=meta.key]{if(n){QSignalBlocker block(n);n->setValue(evaluated(key));if(slider)slider->refresh();}});connect(n,&QDoubleSpinBox::valueChanged,this,[numeric,key=meta.key](double v){numeric(key,v);});}}
     auto*n=new QDoubleSpinBox;n->setObjectName(node(id,instanceId+".strength"));n->setRange(0,1);n->setValue(initial.strength);n->setKeyboardTracking(false);n->setFixedHeight(22);auto*slider=new NumericSlider(n,false);slider->setFixedHeight(22);slider->setToolTip(QString::fromUtf8("与原画面的混合比例：0 保留原画面，1 完整使用此效果。不会修改素材的基础坐标。"));form->addRow(QString::fromUtf8("混合强度"),slider);compactFxNumber(slider,n);valueRefreshers.push_back([n=QPointer<QDoubleSpinBox>(n),slider=QPointer<NumericSlider>(slider),evaluated]{if(n){QSignalBlocker block(n);n->setValue(evaluated("strength"));if(slider)slider->refresh();}});connect(n,&QDoubleSpinBox::valueChanged,this,[numeric](double v){numeric("strength",v);});
     for(int c=0;c<2;++c)if(c?definition->color2:definition->color){
      const auto key=instanceId+(c?".color2":".color");auto*row=new QWidget;row->setObjectName(node(id,key+".row"));auto*layout=new QHBoxLayout(row);layout->setContentsMargins(0,0,0,0);layout->setSpacing(4);
      auto*preview=new QLabel;preview->setObjectName(node(id,key+".preview"));preview->setAlignment(Qt::AlignCenter);preview->setMinimumWidth(80);preview->setFixedHeight(22);preview->setTextInteractionFlags(Qt::TextSelectableByMouse);layout->addWidget(preview,1);
      auto*b=new QPushButton(QString::fromUtf8("选择颜色"));b->setFixedHeight(22);b->setObjectName(node(id,key));b->setMinimumWidth(0);layout->addWidget(b,1);
      auto update=[preview=QPointer<QLabel>(preview)](Vec3 col){if(!preview)return;auto qcol=QColor::fromRgbF(float(col.x),float(col.y),float(col.z));preview->setText(qcol.name(QColor::HexArgb).toUpper());const auto ink=qcol.lightnessF()>.55?"#111111":"#ffffff";preview->setStyleSheet(QString("QLabel { background:%1; color:%2; border:1px solid #555b62; border-radius:2px; padding:2px; }").arg(qcol.name(),ink));};update(c?initial.color2:initial.color);valueRefreshers.push_back([update,evaluated,c]{const auto prefix=std::string(c?"color2.":"color.");update({evaluated(prefix+"r"),evaluated(prefix+"g"),evaluated(prefix+"b")});});
      row->setToolTip(QString::fromUtf8("左侧显示当前颜色及 ARGB 色值；点击选择颜色，调整时舞台实时预览，确定保留，取消或关闭恢复原颜色。不改变素材透明度。"));
      form->addRow(QString::fromUtf8(effectId=="FX12.9"?(c?"结束颜色":"起始颜色"):(effectId=="FX04.1"?(c?"目标颜色":"光效颜色"):(effectId=="FX05.5"?"阴影颜色":(c?"辅助颜色":"效果颜色")))),row);if(effectId=="FX12.9"&&c)conditionalRows->push_back({row,form->labelForField(row),{1,2}});
      connect(b,&QPushButton::clicked,this,[this,id,instanceId,effectId,c,update,evaluated]{
       if(colorDialog){colorDialog->raise();colorDialog->activateWindow();return;}auto*l=layer(id);auto*f=l?findFx(l->fx,instanceId):nullptr;if(!f)return;const auto baseline=*model;const auto epoch=colorDocument;const auto prefix=std::string(c?"color2.":"color.");const Vec3 original{evaluated(prefix+"r"),evaluated(prefix+"g"),evaluated(prefix+"b")};
       auto candidate=[baseline,id,instanceId,prefix](const QColor&color,StageModel&next){next=baseline;auto handle=timelineFxHandle(next,id,instanceId);if(!handle)return false;std::string error;return writeAnimatedValue(next,*handle,prefix+"r",color.redF(),error)&&writeAnimatedValue(next,*handle,prefix+"g",color.greenF(),error)&&writeAnimatedValue(next,*handle,prefix+"b",color.blueF(),error);};
       auto*dialog=new QColorDialog(QColor::fromRgbF(float(original.x),float(original.y),float(original.z)),this);colorDialog=dialog;dialog->setObjectName("spatial.fx-color-dialog34");dialog->setWindowTitle(QString::fromUtf8("FX 颜色 · 实时预览"));dialog->setOption(QColorDialog::DontUseNativeDialog);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowModality(Qt::WindowModal);
       connect(dialog,&QColorDialog::currentColorChanged,this,[this,epoch,candidate,update](const QColor&color){if(epoch!=colorDocument||!color.isValid())return;StageModel next;if(!candidate(color,next))return;if(previewDocument)previewDocument(next);else{*model=next;if(changed)changed();}update({color.redF(),color.greenF(),color.blueF()});});
       connect(dialog,&QDialog::finished,this,[this,dialog,epoch,baseline,candidate,update,original](int result){if(cancelPreview)cancelPreview(baseline);if(epoch==colorDocument){if(result==QDialog::Accepted){StageModel next;if(candidate(dialog->currentColor(),next)){if(applyDocument)applyDocument(next);else{*model=next;if(changed)changed();}}}else{if(!previewDocument){*model=baseline;if(changed)changed();}update(original);}}if(colorDialog==dialog)colorDialog.clear();syncEvaluatedValues();});dialog->open();
      });
     }
     updateVisibility(int(initial.values[0]));
     if(effectId=="FX06.0"||effectId=="FX12.9"||effectId=="FX01.7"){
      auto*gradient=new GradientEditor;gradient->setObjectName(node(id,instanceId+".gradient"));gradient->setGradient(initial.gradient);gradient->setToolTip(QString::fromUtf8("点击色带添加色标，拖动位置；每个色标的颜色、位置和透明度可以记录关键帧。颜色选择支持实时预览和取消恢复。"));form->addRow(QString::fromUtf8("多色色带"),gradient);
      const auto baseline=std::make_shared<std::optional<StageModel>>();
      auto candidate=[id,instanceId](const StageModel&source,const Gradient&value,StageModel&next){next=source;const auto handle=timelineFxHandle(next,id,instanceId);if(!handle||objectLocked(next,*handle))return false;auto*f=timelineFx(next,*handle);if(!f)return false;for(const auto&track:f->animation)if(track.first.rfind("stop.",0)==0&&track.second.locked)return false;
       const auto original=f->gradient;f->gradient=value;normalizeGradient(f->gradient);for(auto&stop:f->gradient.stops)for(const auto&prior:original.stops)if(prior.id==stop.id){stop=prior;break;}
       std::string error;for(const auto&stop:value.stops){const std::string prefix="stop."+stop.id;const std::array<std::pair<std::string,double>,5>channels={{{prefix+".position",stop.position},{prefix+".r",stop.color.x},{prefix+".g",stop.color.y},{prefix+".b",stop.color.z},{prefix+".alpha",stop.alpha}}};for(const auto&channel:channels){const double before=evaluatedValue(source,*handle,channel.first,toTime(source.timelinePosition),source.playing||source.timelinePreview);if(std::abs(before-channel.second)>1e-8&&!writeAnimatedValue(next,*handle,channel.first,channel.second,error))return false;}}
       for(auto it=f->animation.begin();it!=f->animation.end();)if(it->first.rfind("stop.",0)==0&&!gradientValue(f->gradient,it->first))it=f->animation.erase(it);else++it;normalizeGradient(f->gradient);return true;};
      gradient->previewChanged=[this,baseline,candidate](const Gradient&value){if(!*baseline)*baseline=*model;StageModel next;if(candidate(**baseline,value,next)){if(previewDocument)previewDocument(next);else{*model=next;if(changed)changed();}}};
      gradient->committed=[this,baseline,candidate](const Gradient&value){const StageModel source=*baseline?**baseline:*model;StageModel next;if(!candidate(source,value,next))return;if(*baseline&&cancelPreview)cancelPreview(**baseline);baseline->reset();if(applyDocument)applyDocument(next);else{*model=next;if(changed)changed();}syncEvaluatedValues();};
      gradient->cancelled=[this,baseline](const Gradient&){if(*baseline){const auto source=**baseline;baseline->reset();if(cancelPreview)cancelPreview(source);else if(previewDocument)previewDocument(source);else{*model=source;if(changed)changed();}}syncEvaluatedValues();};
      valueRefreshers.push_back([this,id,instanceId,gradient=QPointer<GradientEditor>(gradient),baseline]{if(!gradient||*baseline||gradient->isEditing())return;const auto handle=timelineFxHandle(*model,id,instanceId);if(!handle)return;const auto*f=timelineFx(*model,*handle);if(!f)return;auto value=f->gradient;for(auto&stop:value.stops){const std::string prefix="stop."+stop.id;const auto time=toTime(model->timelinePosition);const bool animated=model->playing||model->timelinePreview;stop.position=evaluatedValue(*model,*handle,prefix+".position",time,animated);stop.color={evaluatedValue(*model,*handle,prefix+".r",time,animated),evaluatedValue(*model,*handle,prefix+".g",time,animated),evaluatedValue(*model,*handle,prefix+".b",time,animated)};stop.alpha=evaluatedValue(*model,*handle,prefix+".alpha",time,animated);}gradient->setGradient(value);gradient->setReadOnly(objectLocked(*model,*handle));});
     }
     if(definition->asset==FxAsset::Source||definition->asset==FxAsset::Image){auto*source=new QComboBox;compactFxCombo(source);source->setObjectName(node(id,instanceId+".reference"));source->addItem(QString::fromUtf8("当前素材 / 无辅助源"),QString());for(auto&other:model->layers)source->addItem(q(layerDisplayName(other)),q(other.instanceId));source->setCurrentIndex(std::max(0,source->findData(q(initial.reference))));source->setToolTip(QString::fromUtf8("选择当前时间轴中的素材作为辅助画面。此引用读取原始素材，不会递归叠加其 FX。绑定到实例 ID，重排和改名不改变关联。"));form->addRow(QString::fromUtf8("辅助素材"),source);connect(source,&QComboBox::currentIndexChanged,this,[edit,source]{const auto ref=source->currentData().toString().toStdString();edit([ref](FxInstance&f){f.reference=ref;f.path.clear();f.pixels.reset();f.assetError.clear();});});}
     if(definition->asset==FxAsset::Image||definition->asset==FxAsset::Lut){auto*row=new QWidget;auto*buttons=new QHBoxLayout(row);buttons->setContentsMargins(0,0,0,0);buttons->setSpacing(3);auto*pick=new QPushButton(QString::fromUtf8(definition->asset==FxAsset::Lut?"加载 LUT":"加载纹理"));pick->setObjectName(node(id,instanceId+".file"));auto*clear=new QToolButton;clear->setText("×");clear->setToolTip(QString::fromUtf8("清除本地文件，保留当前效果参数。"));buttons->addWidget(pick,1);buttons->addWidget(clear);form->addRow(QString::fromUtf8("本地文件"),row);auto*state=new QLabel;state->setWordWrap(true);state->setObjectName(node(id,instanceId+".file-status"));form->addRow(state);auto update=[this,id,instanceId,effectId,pick,state]{auto*l=layer(id);auto*f=l?findFx(l->fx,instanceId):nullptr;if(!f)return;pick->setToolTip(q(f->path));state->setText(f->assetError.empty()?QString():q(f->assetError));};update();connect(pick,&QPushButton::clicked,this,[this,id,instanceId,effectId,edit,update]{const auto*d=fxDefinition(effectId);auto path=QFileDialog::getOpenFileName(this,QString::fromUtf8("选择效果文件"),QString(),d->asset==FxAsset::Lut?"3D LUT (*.cube *.png)":"Images (*.png *.jpg *.jpeg *.bmp *.webp)");if(path.isEmpty())return;edit([path,d](FxInstance&f){f.path=path.toStdString();f.reference.clear();loadFxAsset(f,d->asset);});update();});connect(clear,&QToolButton::clicked,this,[edit,update]{edit([](FxInstance&f){f.path.clear();f.pixels.reset();f.assetError.clear();});update();});}
     auto*reset=new QPushButton(QString::fromUtf8("恢复此效果默认值"));reset->setFixedHeight(22);reset->setObjectName(node(id,instanceId+".reset"));reset->setToolTip(QString::fromUtf8("恢复本效果的参数、强度、颜色和辅助素材默认值，保留启用状态。"));form->addRow(reset);connect(reset,&QPushButton::clicked,this,[this,id,instanceId,effectId]{StageModel next=*model;bool found=false;for(size_t i=0;i<next.layers.size();++i)if(next.layers[i].instanceId==id){const auto*d=fxDefinition(effectId);auto*f=findFx(next.layers[i].fx,instanceId);if(!d||!f||objectLocked(next,timelineFxHandle(next,id,instanceId).value_or(invalidTimelineObject)))return;for(const auto&track:f->animation)if(track.second.locked)return;const bool enabled=f->enabled;const auto identity=f->instanceId;*f=makeFx(*d);f->instanceId=identity;f->enabled=enabled;found=true;}if(!found)return;if(applyDocument)applyDocument(next);else *model=std::move(next);QPointer<FxPanel> panel(this);if(changed)changed();if(panel)QTimer::singleShot(0,panel.data(),[panel]{if(panel)panel->refresh(true);});});
     // OBS themes apply fonts and size constraints during polish. Compact only
     // after inheriting the final theme, so larger theme fonts are not clipped.
     for(auto*w:parameters->findChildren<QWidget*>())if(qobject_cast<QDoubleSpinBox*>(w)||qobject_cast<QComboBox*>(w)||qobject_cast<QPushButton*>(w)||dynamic_cast<NumericSlider*>(w)||w->objectName().endsWith(".preview")){w->ensurePolished();const bool numeric=qobject_cast<QDoubleSpinBox*>(w)||dynamic_cast<NumericSlider*>(w);w->setFixedHeight(numeric?std::max(26,w->fontMetrics().height()+8):std::max(22,w->fontMetrics().height()+4));}
     installHoverHelp(parameters);

}
