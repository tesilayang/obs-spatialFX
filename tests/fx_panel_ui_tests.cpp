#include "fx_panel.hpp"
#include "gradient_editor.hpp"
#include "generators_panel.hpp"
#include "hover_help.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QColorDialog>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QEventLoop>
#include <QWindow>
#include <cstdio>
#include <stdexcept>
#include <windows.h>
#include <dbghelp.h>

namespace {
QString q(const std::string&s){return QString::fromStdString(s);}
void pump(int ms=120){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();}
void check(bool ok,const char*name){std::fprintf(stderr,"%s: %s\n",ok?"PASS":"FAIL",name);if(!ok)throw std::runtime_error(name);}
spatial::StageModel fixture(){spatial::StageModel m;spatial::Layer l;l.instanceId="ui-owner";l.label="FX UI fixture";l.fx.attached=true;l.fx.groups.fill(true);for(const auto&d:spatial::fxCatalog()){auto f=spatial::makeFx(d);f.enabled=true;l.fx.effects.push_back(f);}m.layers.push_back(l);return m;}
void scrollTest(){
 auto model=fixture();FxPanel panel(&model);auto*p=&panel;panel.resize(780,600);auto*scroll=p->findChild<QScrollArea*>("spatial.fx-scroll34");check(scroll,"FX toolbar sits outside the scrolling cards");p->changed=[p]{p->refresh();};p->applyDocument=[&model,p](const spatial::StageModel&next){model=next;p->refresh();};panel.show();pump();
 auto*bar=scroll->verticalScrollBar();check(bar->maximum()>1000,"fixture has a long FX page");
 const QString prefix="spatial.fx34.ui-owner.";
 QPointer<QCheckBox> selected=p->findChild<QCheckBox*>(prefix+"FX12.9.enabled");check(bool(selected),"lower effect exists");scroll->ensureWidgetVisible(selected,0,100);pump();const int before=bar->value();check(before>1000,"lower effect scrolled into view");
 auto*fold=p->findChild<QToolButton*>("spatial.fx380.generator.fold");auto*gen=p->findChild<QWidget*>("spatial.generators380");
 check(fold&&fold->isVisible()&&!scroll->isAncestorOf(fold)&&gen&&!gen->isVisible(),"generator is pinned and initially collapsed without any generators");
 fold->click();pump();check(gen->isVisible()&&bar->value()==0,"opening pinned generator reveals its controls at top");
 fold->click();pump();check(!gen->isVisible(),"second click collapses generator controls");
 scroll->ensureWidgetVisible(selected,0,100);pump();
 auto*add=p->findChild<QPushButton*>("spatial.fx-add34");check(add&&!add->icon().isNull()&&!add->text().isEmpty(),"import has an icon and visible action label");
 auto*card=p->findChild<QWidget*>(prefix+"card");auto*section=p->findChild<QWidget*>(prefix+"section1");
 check(card&&section&&card->isAncestorOf(section)&&!card->styleSheet().isEmpty()&&!section->styleSheet().isEmpty(),"layer and group cards are nested and styled independently");
 selected->click();pump();std::fprintf(stderr,"scroll before=%d after=%d widgetAlive=%d\n",before,bar->value(),bool(selected));
 check(selected&&std::abs(bar->value()-before)<80,"effect toggle preserves controls and scroll position");
 selected->click();pump();check(selected&&selected->isChecked(),"same effect can be immediately reenabled");
 auto*group=p->findChild<QToolButton*>(prefix+"group6");group->click();pump();group->click();pump();check(selected&&selected->isVisible(),"group fold keeps parameter widgets");
 model.layers.front().fx.effects.erase(std::remove_if(model.layers.front().fx.effects.begin(),model.layers.front().fx.effects.end(),[](const auto&f){return f.id=="FX12.9";}),model.layers.front().fx.effects.end());p->refresh();pump();auto*removed=p->findChild<QCheckBox*>(prefix+"FX12.9.enabled");check(removed&&!removed->isChecked(),"external effect deletion refreshes controls safely");
 auto*aa=p->findChild<QCheckBox*>(prefix+"FX02.2.enabled");auto*fxaa=p->findChild<QCheckBox*>(prefix+"FX02.3.enabled");aa->click();aa->setChecked(true);pump();check(aa->isChecked()&&!fxaa->isChecked(),"AA exclusivity survives in-place refresh");
}
void familyTest(){
 spatial::StageModel model;spatial::Layer layer;layer.instanceId="owner";layer.fx.attached=true;layer.fx.groups[0]=true;
 auto gaussian=spatial::makeFx(*spatial::fxDefinition("FX01.0"));gaussian.enabled=true;gaussian.values[0]=23;gaussian.animation["radius"].enabled=true;gaussian.animation["radius"].put({0,23});layer.fx.effects.push_back(gaussian);model.layers.push_back(layer);
 FxPanel panel(&model);panel.changed=[&panel]{panel.refresh();};panel.show();pump();const QString prefix="spatial.fx34.owner.";
 check(panel.findChild<QToolButton*>(prefix+"group10")&&!panel.findChild<QToolButton*>(prefix+"group11"),"ten new primary categories remain available");
 auto*gauss=panel.findChild<QCheckBox*>(prefix+"FX01.0.enabled");auto*box=panel.findChild<QCheckBox*>(prefix+"FX01.1.enabled");
 check(gauss&&box&&!gauss->text().isEmpty()&&!box->text().isEmpty(),"Gaussian and box blur are independently named direct checkboxes");
 check(!panel.findChild<QComboBox*>(prefix+"FX01.0.processor")&&!panel.findChild<QPushButton*>(prefix+"quality.blur.add"),"ordinary FX have no processor switcher or add-layer navigation");
 QPointer<QCheckBox> stableGauss=gauss,stableBox=box;box->click();pump();
 check(stableGauss&&stableBox&&stableGauss->isChecked()&&stableBox->isChecked(),"enabling another algorithm retains the existing controls and enabled sibling");
 auto*f=spatial::findFx(model.layers[0].fx,"FX01.0");check(f&&f->values[0]==23&&f->animation.count("radius"),"direct sibling activation retains existing parameters and keyframes");
 auto*radius=panel.findChild<QDoubleSpinBox*>(prefix+"FX01.1.radius");check(radius,"enabled box blur expands its own inline parameter page");radius->setValue(41);pump();
 check(spatial::findFx(model.layers[0].fx,"FX01.1")->values[0]==41&&spatial::findFx(model.layers[0].fx,"FX01.0")->values[0]==23,"independent direct effects keep independent numeric values");
 stableBox->click();pump();stableBox->click();pump();check(stableBox&&spatial::findFx(model.layers[0].fx,"FX01.1")->values[0]==41&&model.layers[0].fx.effects.size()==2,"disable and reenable preserves values without duplicate instances");
 for(auto*w:QApplication::topLevelWidgets())check(!qobject_cast<QDialog*>(w)||!w->isVisible(),"ordinary FX toggles and numeric edits open no dialogs");
 for(const auto&d:spatial::fxCatalog())if(d.displayGroup!=8&&d.id!="FX13.1"){
  auto*button=panel.findChild<QCheckBox*>(prefix+q(d.id)+".enabled");check(button,"every retained processor is directly selectable in its new category");
 }
 auto duplicate=gaussian;duplicate.instanceId="existing-duplicate";duplicate.values[0]=67;duplicate.animation.clear();model.layers[0].fx.effects.push_back(duplicate);panel.refresh(true);pump();
 check(panel.findChild<QCheckBox*>(prefix+"existing-duplicate.enabled")&&panel.findChild<QDoubleSpinBox*>(prefix+"existing-duplicate.radius")->value()==67,"already-saved duplicate instances retain independent controls");
 auto*aa=panel.findChild<QCheckBox*>(prefix+"FX02.2.enabled");auto*fxaa=panel.findChild<QCheckBox*>(prefix+"FX02.3.enabled");aa->click();pump();fxaa->click();pump();
 check(!aa->isChecked()&&fxaa->isChecked(),"direct antialias checkboxes retain algorithm exclusivity");
 // Saved v3.8 mode switches can leave a box processor named FX01.0.
 spatial::FxInstance switched=spatial::makeFx(*spatial::fxDefinition("FX01.1"));switched.instanceId="FX01.0";switched.enabled=true;switched.values[0]=35;auto cached=gaussian;cached.animation.clear();cached.values[0]=29;switched.modeStates.push_back(cached);model.layers[0].fx.effects={switched};panel.refresh(true);pump();
 auto*restored=panel.findChild<QCheckBox*>(prefix+"FX01.0.direct1.enabled");check(restored&&!restored->isChecked(),"saved switched-mode identity never impersonates the Gaussian checkbox");restored->click();pump();
 check(model.layers[0].fx.effects.size()==2&&model.layers[0].fx.effects[0].id=="FX01.1"&&model.layers[0].fx.effects[0].values[0]==35&&model.layers[0].fx.effects[1].id=="FX01.0"&&model.layers[0].fx.effects[1].values[0]==29,"explicitly enabling old cached mode restores settings without overwriting active sibling");
 auto* group=panel.findChild<QToolButton*>(prefix+"group8");group->click();pump();
 auto* localCreate=panel.findChild<QCheckBox*>("spatial.generator380.layer.owner.cross_sparkle.create");
 check(localCreate&&localCreate->isVisible(),"layer particle types are shown directly inside the group");
 struct WindowShows : QObject {
  int shown=0;
  bool eventFilter(QObject* obj,QEvent* event)override{
   if(event->type()==QEvent::Show)if(auto* widget=qobject_cast<QWidget*>(obj);widget&&widget->isWindow())++shown;
   return false;
  }
 } shows;
 qApp->installEventFilter(&shows);
 QPointer<QCheckBox> unaffected=restored;
 localCreate->click();pump();
 check(unaffected&&model.generators.size()==1&&model.generators.front().ownerInstanceId=="owner"&&model.generators.front().enabled,
       "local checkbox creates an enabled layer generator without rebuilding unrelated FX");
 const auto localId=q(model.generators.front().id);
 check(panel.findChild<QDoubleSpinBox*>("spatial.generator380."+localId+".x")&&
       !panel.findChild<QComboBox*>("spatial.generator380."+localId+".target"),"layer particle parameters expand in place and follow their owner");
 auto* globalFold=panel.findChild<QToolButton*>("spatial.fx380.generator.fold");globalFold->click();pump();
 auto* globalCreate=panel.findChild<QCheckBox*>("spatial.generator380.global.bokeh.create");
 check(globalCreate&&globalCreate->isVisible(),"global particle kinds are available in the pinned section");
 globalCreate->click();pump();
 auto* add=panel.findChild<QToolButton*>("spatial.generator380.global.bokeh.add");check(add,"global particle type offers another instance");add->click();pump();
 check(unaffected&&model.generators.size()==3&&model.generators[1].ownerInstanceId.empty()&&model.generators[2].id!=model.generators[1].id,
       "global duplicates have distinct identities and do not replace layer particles");
 check(shows.shown==0,"layer and global particle activation shows zero transient top-level windows");
 qApp->removeEventFilter(&shows);
}
void gradientAndStageTest(){
 spatial::StageModel model;spatial::Layer layer;layer.instanceId="gradient-owner";layer.fx.attached=true;const auto identity=spatial::addFxInstance(layer.fx,"FX12.9");model.layers.push_back(layer);model.widescreenEnabled=true;auto fire=spatial::makeGenerator(spatial::GeneratorType::Fire);model.generators.push_back(fire);FxPanel panel(&model);panel.changed=[&panel]{panel.refresh();};panel.show();pump();
 auto*editor=dynamic_cast<spatial::GradientEditor*>(panel.findChild<QWidget*>("spatial.fx34.gradient-owner."+q(identity)+".gradient"));check(editor,"gradient-capable FX share the stop editor");auto*position=editor->findChild<QDoubleSpinBox*>("spatial.gradient.position");position->setValue(25);pump();auto*fx=spatial::findFx(model.layers[0].fx,identity);check(fx&&std::abs(fx->gradient.stops[0].position-.25)<1e-8,"gradient position control edits the stable stop identity");
 const auto original=fx->gradient;auto*choose=editor->findChild<QPushButton*>("spatial.gradient.choose");choose->click();pump();auto*dialog=editor->findChild<QColorDialog*>();check(dialog,"gradient colors use a real preview dialog");dialog->setCurrentColor(QColor("#57c2aa"));pump();fx=spatial::findFx(model.layers[0].fx,identity);check(fx->gradient!=original,"gradient color dialog previews the changed palette");panel.syncEvaluatedValues();check(editor->isEditing(),"evaluated refresh preserves active gradient preview");dialog->reject();pump();fx=spatial::findFx(model.layers[0].fx,identity);check(fx->gradient==original,"cancelling gradient color restores the full palette");
 auto*group=panel.findChild<QToolButton*>("spatial.fx381.stage.group10");
 auto*shortcut=panel.findChild<QToolButton*>("spatial.fx381.widescreen.animation");
 auto*enable=panel.findChild<QCheckBox*>("spatial.fx380.widescreen.enabled");
 check(group&&shortcut&&enable&&!group->icon().isNull(),"stage uses FX group, checkbox and shortcut");
 group->click();pump();check(!model.widescreenActive()&&model.widescreenEnabled&&!enable->isVisible(),"stage group pauses without clearing check");
 group->click();pump();check(model.widescreenActive()&&enable->isVisible(),"stage group restores bars");
 auto*progress=panel.findChild<QDoubleSpinBox*>("spatial.fx380.widescreen.progress");check(progress,"stage widescreen exposes one global animated progress control");progress->setValue(.35);pump();check(std::abs(model.widescreenProgress-.35)<1e-8,"widescreen progress changes geometric cut-in value");check(panel.findChildren<QWidget*>("spatial.generators380").size()==1,"generators are managed once per stage");panel.findChild<QToolButton*>("spatial.fx380.generator.fold")->click();pump();auto*fireEnabled=panel.findChild<QCheckBox*>("spatial.generator380."+q(fire.id)+".enabled");check(fireEnabled&&!fireEnabled->isChecked(),"new independent fire is disabled by default");fireEnabled->click();pump();check(model.generators[0].enabled,"independent generator can be enabled from the FX page");
 bool previewActive=false;panel.previewDocument=[&](const spatial::StageModel&){previewActive=true;};panel.cancelPreview=[&](const spatial::StageModel&){previewActive=false;};panel.applyDocument=[&](const spatial::StageModel&next){check(!previewActive,"accepting generator color closes its stage preview before committing");model=next;};auto*fireColor=panel.findChild<QPushButton*>("spatial.generator380."+q(fire.id)+".color");fireColor->click();pump();dialog=panel.findChild<QColorDialog*>();check(dialog,"independent generator exposes a color preview dialog");dialog->setCurrentColor(QColor("#2a90b8"));pump();check(previewActive,"independent generator previews its changed color");dialog->accept();pump();check(std::abs(model.generators[0].color.x-42.0/255)<1e-5&&!previewActive,"accepted generator color persists after preview teardown");
}
void hoverTest(){
 check(QGuiApplication::platformName()=="minimal","hover test requires isolated Qt minimal backend");
 QWidget root;root.resize(620,420);QToolButton button(&root);button.setGeometry(500,350,100,35);
 button.setToolTip("One second help: bounded to this OBS window.");
 static QPoint pointer;
 auto *controller=new HoverHelp(qApp,[](){return pointer;});
 installHoverHelp(&root);installHoverHelp(&root);root.show();pump();
 pointer=button.mapToGlobal(button.rect().center());
 check(root.isActiveWindow()&&button.isVisible(),"virtual window is active");
 QEvent enter(QEvent::Enter);QApplication::sendEvent(&button,&enter);pump(1150);
 check(controller->property("firedAfterMs").toLongLong()>=1000,"one-second hover threshold");
 bool native=false;for(auto*w:QApplication::topLevelWidgets())if(w->isVisible()&&w->windowType()==Qt::ToolTip){native=true;std::fprintf(stderr,"native tooltip rect=%d,%d %dx%d\n",w->x(),w->y(),w->width(),w->height());}
 check(!native,"hover help creates no native tooltip/fade surface");
 auto*bubble=root.findChild<QLabel*>("spatial.hover-bubble");check(bubble&&bubble->isVisible(),"one-second help remains available");check(root.rect().contains(bubble->geometry()),"help stays inside owning window bounds");
 pointer=root.mapToGlobal(QPoint(1,1));QEvent leave(QEvent::Leave);QApplication::sendEvent(&button,&leave);
 check(!bubble->isVisible(),"leaving the button dismisses help");
 pointer=button.mapToGlobal(button.rect().center());QApplication::sendEvent(&button,&enter);pump(1150);
 check(bubble->isVisible(),"hover can be restarted");
 QEvent deactivate(QEvent::ApplicationDeactivate);QApplication::sendEvent(qApp,&deactivate);pump();check(!bubble->isVisible(),"switching applications dismisses help");
 QApplication::sendEvent(&button,&enter);QApplication::sendEvent(qApp,&deactivate);pump(1150);check(!bubble->isVisible(),"pending help is cancelled when application deactivates");
}
}
LONG WINAPI crashTrace(EXCEPTION_POINTERS*e){auto process=GetCurrentProcess();SymInitialize(process,nullptr,TRUE);CONTEXT context=*e->ContextRecord;STACKFRAME64 frame{};frame.AddrPC={context.Rip,0,AddrModeFlat};frame.AddrFrame={context.Rbp,0,AddrModeFlat};frame.AddrStack={context.Rsp,0,AddrModeFlat};for(int i=0;i<24&&StackWalk64(IMAGE_FILE_MACHINE_AMD64,process,GetCurrentThread(),&frame,&context,nullptr,SymFunctionTableAccess64,SymGetModuleBase64,nullptr);++i){char storage[sizeof(SYMBOL_INFO)+1024]{};auto*symbol=reinterpret_cast<SYMBOL_INFO*>(storage);symbol->SizeOfStruct=sizeof(SYMBOL_INFO);symbol->MaxNameLen=1023;DWORD64 offset=0;SymFromAddr(process,frame.AddrPC.Offset,&offset,symbol);std::fprintf(stderr,"TRACE %llx %s +%llu\n",frame.AddrPC.Offset,symbol->Name,offset);}return EXCEPTION_EXECUTE_HANDLER;}
int main(int argc,char**argv){SetUnhandledExceptionFilter(crashTrace);QApplication app(argc,argv);try{if(app.arguments().contains("--hover"))hoverTest();else{scrollTest();familyTest();gradientAndStageTest();}check(!qApp->findChild<QObject*>("spatial.hover-help"),"destroying last plugin root removes application filter");return 0;}catch(const std::exception&e){std::fprintf(stderr,"%s\n",e.what());return 1;}}
