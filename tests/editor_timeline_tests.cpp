#include "editor.hpp"
#include "camera_panel.hpp"
#include <QListWidget>
#include <QDialog>
#include <QDialogButtonBox>
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QTimer>
#include <QMessageBox>
#include <QMenu>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QSlider>
#include "hover_help.hpp"
#include <obs-module.h>
#include <iostream>
#include <cstdlib>
using namespace spatial;
extern "C" obs_module_t* obs_current_module(void){return nullptr;}
void check(bool ok,const char*message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}std::cout<<"PASS: "<<message<<'\n';}
template<class T>T* field(QWidget&w,const char*name){auto*p=w.findChild<T*>(name);check(p!=nullptr,name);return p;}
void popupAction(const QString&name,bool confirm=true){QTimer::singleShot(0,qApp,[name,confirm]{for(auto*w:QApplication::topLevelWidgets())if(auto*m=qobject_cast<QMenu*>(w)){for(auto*a:m->actions())if(a->objectName()==name){if(confirm)QTimer::singleShot(0,qApp,[]{for(auto*w:QApplication::topLevelWidgets())if(auto*b=qobject_cast<QMessageBox*>(w)){if(auto*yes=b->button(QMessageBox::Yes))yes->click();else if(auto*ok=b->button(QMessageBox::Ok))ok->click();}});m->setActiveAction(a);QKeyEvent enter(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);QApplication::sendEvent(m,&enter);return;}}});}
void context(CameraEditor&w,int row,const char*name,bool confirm=true){popupAction(name,confirm);QPointF pos(80,32+row*27+13);QMouseEvent event(QEvent::MouseButtonPress,pos,pos,Qt::RightButton,Qt::RightButton,Qt::NoModifier);QApplication::sendEvent(w.timeline,&event);QApplication::processEvents();}
#include "camera_panel_tests.inc"
int main(int argc,char**argv){std::cout.setf(std::ios::unitbuf);check(obs_startup("en-US",nullptr,nullptr),"libobs initialized");struct Shutdown{~Shutdown(){obs_shutdown();}} shutdown;QApplication app(argc,argv);if(app.arguments().contains("--camera-panel"))return cameraPanelTests();StageModel model;Layer l;l.instanceId="actor";l.sourceUuid="source";l.label="角色";model.layers.push_back(l);model.light.instanceId="lamp";model.light.present=true;
 {
  StageModel m;m.layers={l};m.layers[0].animation["x"].put({0,4});CameraEditor e(&m);
  e.resize(920,1200);e.show();QApplication::processEvents();
  auto click=[&](int x,int y){QPointF pos(x,y);QMouseEvent ev(QEvent::MouseButtonPress,pos,pos,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(e.timeline,&ev);};
  auto del=[&]{QKeyEvent k(QEvent::KeyPress,Qt::Key_Delete,Qt::NoModifier);QApplication::sendEvent(e.timeline,&k);};
  click(200,10);del();check(m.layers.front().animation["x"].contains(0),"ruler Delete never erases a playhead key");
  for(bool accept:{false,true}){
   click(80,32+2*27+13);bool dialog=false;
   QTimer::singleShot(0,&e,[&]{if(auto*b=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){dialog=true;b->button(accept?QMessageBox::Yes:QMessageBox::Cancel)->click();}});
   del();check(dialog&&m.layers.size()==(accept?0:1),"layer Delete confirms, cancel preserves object");
  }
  e.undo();check(m.layers.size()==1&&m.layers[0].animation["x"].contains(0),"undo restores deleted layer keys");
  m.playing=true;m.timelinePosition=1;auto program=m.program;program.shots.push_back({2,"close"});
  e.applyCameraProgram(program);m.timelinePosition=2;e.undo();
  check(m.playing&&m.timelinePosition==2&&m.program.shots.size()==1,"camera undo preserves live stage transport");
  m.timelinePosition=3;e.redo();check(m.playing&&m.timelinePosition==3&&m.program.shots.size()==2,"camera redo preserves live stage transport");
 }
 auto*def=fxDefinition("FX03.0");auto f=makeFx(*def);f.enabled=true;model.layers[0].fx.attached=true;model.layers[0].fx.groups[2]=true;model.layers[0].fx.effects.push_back(f);
 CameraEditor editor(&model);editor.resize(950,1200);editor.show();QApplication::processEvents();auto*objects=field<QComboBox>(editor,"spatial.editor-object");check(objects->count()==5,"object picker contains camera composite layer FX and light");
 objects->setCurrentIndex(objects->findData(lightHandleBase));auto*intensity=field<QDoubleSpinBox>(editor,"spatial.param32.intensity");check(intensity->value()==1.5,"light inspector starts at base value");editor.record();editor.seek(toTime(2));model.autoKey=true;intensity->setValue(4.5);check(model.light.animation["intensity"].contains(toTime(2)),"light inspector writes native key");editor.seek(toTime(1));check(std::abs(intensity->value()-3)<.001,"light inspector follows interpolated playhead");
 editor.undo();check(!model.light.animation["intensity"].contains(toTime(2)),"undo restores light channel");editor.redo();check(model.light.animation["intensity"].contains(toTime(2)),"redo restores light channel edit");
 int fx=0;for(auto&o:timelineObjects(model))if(o.ref.kind==TimelineKind::Fx)fx=o.handle;objects->setCurrentIndex(objects->findData(fx));auto*strength=field<QDoubleSpinBox>(editor,"spatial.param32.strength");check(strength->maximum()==1,"FX inspector uses catalog limits");editor.seek(0);strength->setValue(.25);editor.record();editor.seek(toTime(3));strength->setValue(.9);check(findFx(model.layers[0].fx,def->id)->animation["strength"].contains(toTime(3)),"FX parameter can be keyed from inspector");
 editor.selectLayer(0);model.timelinePosition=0;editor.refresh();field<QDoubleSpinBox>(editor,"spatial.param32.x")->setValue(100);editor.record();editor.seek(toTime(2));field<QDoubleSpinBox>(editor,"spatial.param32.x")->setValue(400);const auto original=model.layers[0].animation;
 context(editor,2,"spatial.copy-animation364",false);editor.seek(toTime(10));context(editor,2,"spatial.paste-animation364");check(model.layers[0].animation["x"].contains(toTime(12)),"right click paste aligns group to playhead");
 context(editor,2,"spatial.copy-layer364",false);context(editor,2,"spatial.paste-layer364",false);check(model.layers.size()==2&&model.layers[1].instanceId!="actor","right click paste creates unique independent layer");editor.undo();check(model.layers.size()==1,"duplicate layer undo is atomic");editor.redo();check(model.layers.size()==2,"duplicate layer redo restores instance");
 context(editor,2,"spatial.delete-object364");check(model.layers.size()==1&&model.layers[0].instanceId!="actor","confirmed context delete removes requested row");editor.undo();check(model.layers.size()==2&&model.layers[0].instanceId=="actor","context delete undo restores exact object");
 editor.selectLayer(0);QTimer::singleShot(0,qApp,[]{for(auto*w:QApplication::topLevelWidgets())if(auto*b=qobject_cast<QMessageBox*>(w))for(auto*button:b->buttons())if(b->buttonRole(button)==QMessageBox::RejectRole)button->click();});editor.reset(false);check(!model.layers[0].animation.empty(),"cancel reset preserves keys");QTimer::singleShot(0,qApp,[]{for(auto*w:QApplication::topLevelWidgets())if(auto*b=qobject_cast<QMessageBox*>(w))for(auto*button:b->buttons())if(b->buttonRole(button)==QMessageBox::AcceptRole)button->click();});editor.reset(false);check(model.layers[0].animation.empty(),"confirmed reset clears native preset compatible keys");
 model.layers[0].animation["x"].locked=true;const auto lockedKeys=model.layers[0].animation["x"].keys().size();editor.reset(false);check(model.layers[0].animation["x"].keys().size()==lockedKeys,"reset refuses locked parameter track");model.layers[0].animation["x"].locked=false;
 // FX identity must follow its owner when the material list moves.
 int ownerFx=*resolveTimelineObject(model,{TimelineKind::Fx,def->id,"actor"});objects->setCurrentIndex(objects->findData(ownerFx));editor.reorderLayer(0,1);check(editor.active==*resolveTimelineObject(model,{TimelineKind::Fx,def->id,"actor"}),"reordering retains selected FX owner identity");
 bool blankMenu=false;QTimer::singleShot(0,qApp,[&]{for(auto*w:QApplication::topLevelWidgets())if(auto*m=qobject_cast<QMenu*>(w)){blankMenu=true;for(auto*a:m->actions())if(!a->isSeparator())check(a->objectName()=="spatial.paste-layer364","blank timeline only offers layer paste");m->close();}});QPointF blank(80,editor.timeline->height()+30);QMouseEvent blankEvent(QEvent::MouseButtonPress,blank,blank,Qt::RightButton,Qt::RightButton,Qt::NoModifier);QApplication::sendEvent(editor.timeline,&blankEvent);check(blankMenu,"empty timeline context menu exercised");
 StageModel assemblyModel;Layer floor;floor.instanceId="floor";floor.label="Floor";floor.importWidth=800;floor.importHeight=500;floor.assembly.role=SurfaceRole::Floor;floor.plane.rotation.x=-90;Layer actor;actor.instanceId="insert";actor.label="Insert";actor.importWidth=100;actor.importHeight=200;assemblyModel.layers={floor,actor};check(attachLayer(assemblyModel,1,"floor",SurfaceRole::Insert,0).empty(),"editor assembly fixture attaches insert");CameraEditor assemblyEditor(&assemblyModel);assemblyEditor.selectLayer(1);check(objectParameter(assemblyModel,1,"x")->label.find("板内")!=std::string::npos,"editor exposes bound insert positions as local parameters");
 const auto boundWorld=evaluateSceneAt(assemblyModel,0).world[1].plane.position;auto detached=assemblyModel;check(detachLayer(detached,1,0).empty(),"editor detach fixture preserves pose");assemblyEditor.applyDocument(detached);check(assemblyModel.layers[1].assembly.parentInstanceId.empty(),"assembly apply is a full document transaction");assemblyEditor.undo();check(assemblyModel.layers[1].assembly.parentInstanceId=="floor","undo restores the per-instance assembly relation");assemblyEditor.redo();check(assemblyModel.layers[1].assembly.parentInstanceId.empty(),"redo restores unlink transaction");assemblyEditor.undo();assemblyEditor.selectLayer(0);
 QTimer::singleShot(0,qApp,[]{for(auto*w:QApplication::topLevelWidgets())if(auto*b=qobject_cast<QMessageBox*>(w))if(auto*yes=b->button(QMessageBox::Yes))yes->click();});assemblyEditor.removeSelectedObject();check(assemblyModel.layers.size()==1&&assemblyModel.layers[0].assembly.parentInstanceId.empty(),"confirmed parent removal detaches its child");const auto removedWorld=evaluateSceneAt(assemblyModel,0).world[0].plane.position;const auto error=sub(boundWorld,removedWorld);check(dot(error,error)<1e-10,"parent removal retains child world pose");assemblyEditor.undo();check(assemblyModel.layers.size()==2&&assemblyModel.layers[1].assembly.parentInstanceId=="floor","parent removal undo restores parent and child relation atomically");
 assemblyEditor.selectLayer(1);auto*face=field<QCheckBox>(assemblyEditor,"spatial.camera-facing371");auto*fp=field<QCheckBox>(assemblyEditor,"spatial.facing-pitch371");auto*fy=field<QCheckBox>(assemblyEditor,"spatial.facing-yaw371");auto*fr=field<QCheckBox>(assemblyEditor,"spatial.facing-roll371");
 check(!face->isChecked()&&fp->isChecked()&&fy->isChecked()&&!fr->isChecked(),"camera facing defaults off, pitch yaw on roll off");face->setChecked(true);check(assemblyModel.layers[1].assembly.facing.enabled,"native facing checkbox writes per-instance flag");check(objectParameter(assemblyModel,1,"rx")->label.find("额外")!=std::string::npos,"rotation labels change to offsets");fy->setChecked(false);assemblyEditor.undo();check(assemblyModel.layers[1].assembly.facing.yaw,"axis change undo restores mask");assemblyEditor.redo();check(!assemblyModel.layers[1].assembly.facing.yaw,"axis change redo restores mask");assemblyEditor.undo();assemblyEditor.undo();check(!assemblyModel.layers[1].assembly.facing.enabled,"master toggle undo restores disabled state");
 assemblyEditor.selectLayer(0);check(!face->isHidden(),"free floor can face camera");assemblyEditor.selectLayer(1);assemblyModel.layers[1].locked=true;assemblyEditor.refreshValues();check(!face->isEnabled(),"locked object protects facing controls");assemblyModel.layers[1].locked=false;
 StageModel echoModel;echoModel.layers.push_back(l);
 const auto echoId=addFxInstance(echoModel.layers[0].fx,"FX01.7");
 const auto siblingId=addFxInstance(echoModel.layers[0].fx,"FX01.7");
 const int echoHandle=*timelineFxHandle(echoModel,"actor",echoId);
 const int siblingHandle=*timelineFxHandle(echoModel,"actor",siblingId);
 auto&echoAnimation=objectAnimation(echoModel,echoHandle);
 for(const char*key:{"mode","stop.a.position","stop.a.r","stop.a.alpha","strength"}){
  auto&c=echoAnimation[key];c.enabled=true;c.put({0,.5});
 }
 CameraEditor echoEditor(&echoModel);echoEditor.selectTimelineObject(echoHandle);
 auto*picker=field<QComboBox>(echoEditor,"spatial.editor-object");
 check(!echoEditor.findChild<QWidget*>("spatial.param32.mode")&&!echoEditor.findChild<QWidget*>("spatial.param32.blend_mode")&&
       !echoEditor.findChild<QWidget*>("spatial.param32.stop.a.position")&&!echoEditor.findChild<QWidget*>("spatial.param32.stop.a.alpha")&&
       !echoEditor.findChild<QWidget*>("spatial.param32.color.r"),"echo inspector hides mode, color and gradient setup");
 check(echoEditor.findChild<QWidget*>("spatial.param32.spacing")&&echoEditor.findChild<QWidget*>("spatial.param32.fade"),"echo spacing and fade remain editable");
 const auto echoRow=picker->findData(echoHandle);
 QPointF startKey(180,32+echoRow*27+13);
 QMouseEvent keyPress(QEvent::MouseButtonPress,startKey,startKey,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
 QApplication::sendEvent(echoEditor.timeline,&keyPress);
 check(echoEditor.timeline->selection.size()==1&&echoEditor.timeline->selection.front().parameter=="strength","collapsed echo selects only visible tracks at a shared key time");
 QMouseEvent keyRelease(QEvent::MouseButtonRelease,startKey,startKey,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
 QApplication::sendEvent(echoEditor.timeline,&keyRelease);
 QKeyEvent deleteKey(QEvent::KeyPress,Qt::Key_Delete,Qt::NoModifier);
 QApplication::sendEvent(echoEditor.timeline,&deleteKey);
 check(!objectAnimation(echoModel,echoHandle).at("strength").contains(0)&&objectAnimation(echoModel,echoHandle).at("mode").contains(0)
       &&objectAnimation(echoModel,echoHandle).at("stop.a.r").contains(0),"Delete on the echo summary protects hidden keys");
 echoEditor.undo();echoEditor.selectTimelineObject(echoHandle);echoEditor.record();
 check(!objectAnimation(echoModel,echoHandle).count("blend_mode")&&objectAnimation(echoModel,echoHandle).at("spacing").contains(0),"whole-effect recording creates only visible tracks");
 StageModel uncheckedEcho=echoModel;timelineFx(uncheckedEcho,echoHandle)->enabled=false;
 echoEditor.changed=[&]{echoEditor.refreshValues();};
 echoEditor.timeline->selection={{echoHandle,"strength",0}};echoEditor.applyDocument(uncheckedEcho);
 check(picker->findData(echoHandle)<0&&picker->findData(siblingHandle)>=0&&echoEditor.active!=echoHandle&&echoEditor.timeline->selection.empty(),"unchecking a selected animated effect drops exactly its row and stale selection");
 echoEditor.selectTimelineObject(echoHandle);
 check(echoEditor.active!=echoHandle,"shortcuts cannot select a hidden effect");
 echoEditor.undo();echoEditor.selectTimelineObject(echoHandle);
 check(picker->currentData()==echoHandle&&objectAnimation(echoModel,echoHandle).at("strength").contains(0),"undo restores the selected effect's keys and identity");
 StageModel test;for(int i=0;i<14;++i){Layer item;item.instanceId="layer"+std::to_string(i);test.layers.push_back(item);}
 auto&anim=test.layers[0].animation;anim["x"].put({toTime(1),42,Interpolation::Hold});anim["y"].put({toTime(1),11});anim["y"].put({toTime(2),99});
 CameraEditor editor381(&test);installHoverHelp(&editor381);editor381.selectLayer(0);editor381.seek(toTime(1));
 auto*t=editor381.timeline;auto*dest=field<QDoubleSpinBox>(editor381,"spatial.destination381");auto*go=field<QPushButton>(editor381,"spatial.move-key381");
 auto wheel=[](QWidget*w,int d,Qt::KeyboardModifiers mods=Qt::NoModifier){QPointF pos(240,60);QWheelEvent ev(pos,w->mapToGlobal(pos),{},QPoint(0,d),Qt::NoButton,mods,Qt::NoScrollPhase,false);QApplication::sendEvent(w,&ev);};
 StageModel bars;bars.widescreenAttached=true;CameraEditor barsEditor(&bars);barsEditor.selectTimelineObject(widescreenHandle);
 check(barsEditor.active==widescreenHandle&&timelineParameters(bars,widescreenHandle).size()==1&&!objectParameter(bars,-2,"widescreenProgress"),"attached stage has its own track and inspector");
 auto*progress=field<QDoubleSpinBox>(barsEditor,"spatial.param32.widescreenProgress");progress->setValue(.25);barsEditor.record();
 check(bars.widescreenAnimation.at("widescreenProgress").contains(0),"stage inspector records independent key");
 context(barsEditor,2,"spatial.delete-object364");check(!bars.hasWidescreen(),"timeline deletion removes stage");barsEditor.undo();check(bars.hasWidescreen()&&bars.widescreenAnimation.at("widescreenProgress").contains(0),"stage deletion undo restores key");
 const int initialRows=t->vertical->maximum();QPointF triangle(10,44);
 QMouseEvent expand(QEvent::MouseButtonPress,triangle,triangle,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
 QApplication::sendEvent(t,&expand);check(t->vertical->maximum()>initialRows,"first click expands camera");
 check(t->height()==302&&t->vertical->maximum()>0,"ten visible rows");wheel(t,-120);t->rebuild();check(t->vertical->value()==1,"wheel scroll survives refresh");
 wheel(t,120,Qt::ControlModifier);check(t->viewSpan<6&&t->viewStart>0,"zoom around pointer");const auto start=t->viewStart;
 wheel(t,-120,Qt::ShiftModifier);check(t->viewStart==start,"Shift wheel never pans");wheel(t,-120,Qt::AltModifier);check(t->viewStart>start&&test.timelinePosition==1&&t->horizontal->value()>0,"pan without seeking");
 t->horizontal->setValue(0);check(t->viewStart==0,"horizontal scrollbar updates viewport");
 dest->setValue(2);wheel(dest,120);check(dest->value()==2&&test.timelinePosition==1,"wheel ignored and destination independent");
 QKeyEvent up(QEvent::KeyPress,Qt::Key_Up,Qt::NoModifier);QApplication::sendEvent(dest,&up);check(dest->value()>2,"keyboard increment retained");
 auto*slider=editor381.findChild<QSlider*>();check(slider!=nullptr,"numeric slider exists");auto previous=slider->value();wheel(slider,120);wheel(slider,-120);check(slider->value()==previous,"slider wheel ignored");
 t->select(0,"");dest->setValue(2);bool conflict=false;editor381.message=[&](QString,bool error){conflict=error;};go->click();
 check(conflict&&test.layers[0].animation.at("x").contains(toTime(1))&&test.timelinePosition==1,"summary collision cancels whole move");
 dest->setValue(12.345678);test.keyPositionsLocked=true;editor381.refreshValues();check(!go->isEnabled(),"position lock");test.keyPositionsLocked=false;
 test.layers[0].animation["y"].locked=true;editor381.refreshValues();check(!go->isEnabled(),"locked member prevents partial move");
 t->select(0,"x");go->click();check(test.timelinePosition==12.345678&&t->viewStart>0&&test.layers[0].animation.at("y").contains(toTime(1)),"individual exact move follows pointer");
 auto moved=test.layers[0].animation.at("x").keys().back();check(moved.value==42&&moved.interpolation==Interpolation::Hold&&moved.time==toTime(12.345678),"key data preserved");
 editor381.undo();check(test.layers[0].animation.at("x").contains(toTime(1)),"move undo");editor381.redo();check(test.layers[0].animation.at("x").contains(moved.time),"move redo");
 editor381.seek(toTime(3));check(!go->isEnabled(),"empty time cannot move stale selection");
 std::cout<<"PASS: editor objects, parameter controls, animation and right click operations\n";
}
