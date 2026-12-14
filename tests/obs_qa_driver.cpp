#include <algorithm>
#include <memory>
#include <vector>
#include <obs-module.h>
#include <graphics/vec4.h>
#include <obs-frontend-api.h>
#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QCheckBox>
#include <QColorDialog>
#include <cmath>
#include <QComboBox>
#include <QDockWidget>
#include <QMainWindow>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QFile>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QTimer>
#include <QDir>
#include <QPixmap>
#include <QSlider>
#include <QScrollArea>
#include <QScrollBar>
#include <QScreen>
#include <QMouseEvent>
#include <QMessageBox>
#include <QToolTip>
#include <QEnterEvent>
#include <QCursor>
#include <QGroupBox>
#include <QToolButton>
#include <QLayout>
#include <QDialog>
#include <QMenu>
#include <QImage>
#include <QFileDialog>
#include <QDialogButtonBox>
#include <QPointer>
#include <QFileInfo>
#include <QEvent>
#include <QUuid>
#include "project/project_obs.hpp"
#include "project/project_archive.hpp"
#include <QDateTime>
#include "presets/presets.hpp"
#include "scene_evaluator.hpp"
OBS_DECLARE_MODULE()
#include "v364_alpha_source.inc"
namespace {
QString output,scenario;QJsonArray checks;int failures=0;
void check(bool ok,const QString&label){checks.push_back(QJsonObject{{"name",label},{"pass",ok}});if(!ok)++failures;blog(ok?LOG_INFO:LOG_ERROR,"[SpatialFX QA] %s %s",ok?"PASS":"FAIL",label.toUtf8().constData());}
QWidget* mainWidget(){return static_cast<QWidget*>(obs_frontend_get_main_window());}
QWidget* panel(){auto*main=mainWidget();return main?main->findChild<QWidget*>("spatial.dock"):nullptr;}
obs_source_t* stageSource(){auto*scene=obs_frontend_get_current_scene();obs_source_t*result=nullptr;if(scene){auto*s=obs_scene_from_source(scene);if(s)obs_scene_enum_items(s,[](obs_scene_t*,obs_sceneitem_t*i,void*p){auto*source=obs_sceneitem_get_source(i);if(QString::fromUtf8(obs_source_get_unversioned_id(source))=="obs_spatial_fx_stage"){auto**out=static_cast<obs_source_t**>(p);if(!*out)*out=obs_source_get_ref(source);}return true;},&result);obs_source_release(scene);}return result;}
obs_data_t* currentSettings(obs_source_t*source){if(!source)return nullptr;calldata_t cd;calldata_init(&cd);const bool ok=proc_handler_call(obs_source_get_proc_handler(source),"spatial_fx_get_state",&cd);auto*d=ok?static_cast<obs_data_t*>(calldata_ptr(&cd,"settings")):nullptr;calldata_free(&cd);return d?d:obs_source_get_settings(source);}
void finish();
#include "v361_ui_bridge.inc"
void bridge(){
    static QString lastId;static QByteArray cachedAnswer;static bool answerPending=false;
    const auto publishAnswer=[&]{QSaveFile answer(output+"/native-answer.json");if(answer.open(QIODevice::WriteOnly)&&answer.write(cachedAnswer)==cachedAnswer.size()&&answer.commit())answerPending=false;};
    // A Windows reader can temporarily prevent response replacement. Retry the
    // cached response instead of executing the same UI action a second time.
    if(answerPending){publishAnswer();return;}
    QFile f(output+"/native-command.json");if(!f.open(QIODevice::ReadOnly))return;const auto command=QJsonDocument::fromJson(f.readAll()).object();const QString id=command.value("id").toString();if(id.isEmpty()||id==lastId)return;f.close();
    lastId=id;
    if(command.value("action").toString()=="finish"){QTimer::singleShot(0,qApp,finish);return;}
    auto*source=obs_get_source_by_name(command.value("source").toString().toUtf8().constData());bool ok=source!=nullptr;
    const auto action=command.value("action").toString();
    QJsonObject ui;
    if(action=="v370-evaluate"&&source){auto*d=currentSettings(source);const auto model=spatial::readModel(d);obs_data_release(d);std::vector<spatial::SourceSize>sizes;for(const auto&layer:model.layers){auto*input=obs_get_source_by_uuid(layer.sourceUuid.c_str());sizes.push_back({input?double(obs_source_get_width(input)):0,input?double(obs_source_get_height(input)):0});obs_source_release(input);}const auto e=spatial::evaluateSceneAt(model,spatial::toTime(command["time"].toDouble()),sizes,command["motion"].toBool(true));QJsonArray surfaces;auto vec=[](spatial::Vec3 v){return QJsonArray{v.x,v.y,v.z};};for(const auto&s:e.surfaces){QJsonArray corners;for(auto p:s.corners)corners.append(vec(p));surfaces.append(QJsonObject{{"id",QString::fromStdString(s.instanceId)},{"valid",s.valid},{"error",QString::fromStdString(s.error)},{"corners",corners},{"position",vec(s.plane.position)},{"anchor",vec(s.anchor)},{"contact",vec(s.contact)},{"width",s.worldWidth},{"height",s.worldHeight},{"uv",QJsonArray{s.u0,s.v0,s.u1,s.v1}}});}ui["surfaces"]=surfaces;ui["error"]=QString::fromStdString(model.documentError);}
    if(action.startsWith("ui-")&&action!="ui-refresh")ui=v361Ui(command,ok);
    if(action=="project-roundtrip"){
        auto*scene=obs_frontend_get_current_scene();QString error;auto document=spatial::projects::captureScene(scene,error);obs_source_release(scene);
        const auto original=document;bool restored=false;
        if(command["package"].toBool()){
            spatial::projects::discoverAssets(document);std::atomic_bool canceled{false};
            const auto suffix=id.left(12),zip=output+"/v361-package-"+suffix+".zip",folder=output+"/v361-unpacked-"+suffix;
            if(spatial::projects::writeProjectPackage(document,zip,canceled,{},error)&&spatial::projects::extractProjectPackage(zip,folder,canceled,{},error))document=spatial::projects::readProjectFolder(folder,canceled,{},error);else document={};
        }
        if(!document.isEmpty()&&error.isEmpty()){
            document["scene_name"]="V361 roundtrip "+id.left(10);const auto result=spatial::projects::restoreScene(document,false);restored=result.success;
            if(restored){auto*sceneCopy=obs_get_source_by_uuid(result.sceneUuid.toUtf8().constData());const auto copy=spatial::projects::captureScene(sceneCopy,error);obs_source_release(sceneCopy);ui["original"]=original;ui["restored"]=copy;}else error=result.error;
        }ok&=restored&&error.isEmpty();ui["error"]=error;
    }
    if(action=="ui-refresh"){auto*b=panel()?panel()->findChild<QPushButton*>("spatial.refresh"):nullptr;ok&=b!=nullptr;if(b)b->click();}
    if(action=="fx-color-open"){auto*b=panel()?panel()->findChild<QPushButton*>(command.value("widget").toString()):nullptr;ok&=b!=nullptr;if(b)b->click();}
    if(action.startsWith("fx-color-")&&action!="fx-color-open"){
        QColorDialog*d=nullptr;if(panel())for(auto*c:panel()->findChildren<QColorDialog*>("spatial.fx-color-dialog34"))if(c->isVisible())d=c;ok&=d!=nullptr;
        if(d){if(action=="fx-color-set")d->setCurrentColor(QColor(command.value("color").toString()));else if(action=="fx-color-cancel")d->reject();else if(action=="fx-color-accept")d->accept();}
    }
    if(source&&command.value("settings").isObject()){
        const auto bytes=QJsonDocument(command.value("settings").toObject()).toJson(QJsonDocument::Compact);auto*d=obs_data_create_from_json(bytes.constData());calldata_t cd;calldata_init(&cd);calldata_set_ptr(&cd,"settings",d);ok=proc_handler_call(obs_source_get_proc_handler(source),"spatial_fx_set_state",&cd);calldata_free(&cd);obs_data_release(d);
    }
    auto*state=source?currentSettings(source):nullptr;QJsonObject data=state?QJsonDocument::fromJson(obs_data_get_json(state)).object():QJsonObject{};obs_data_release(state);
    if(source&&action.startsWith("ui-")){auto*privateData=obs_source_get_private_settings(source);auto*saved=obs_data_get_obj(privateData,"spatial_fx_model");ui["authoritative"]=QJsonDocument::fromJson(obs_data_get_json(saved)).object();obs_data_release(saved);obs_data_release(privateData);}
    if(source){calldata_t metrics;calldata_init(&metrics);if(proc_handler_call(obs_source_get_proc_handler(source),"spatial_fx_get_metrics",&metrics))data.insert("_metrics",QJsonObject{{"allocations",qint64(calldata_int(&metrics,"fx_allocations"))},{"passes",qint64(calldata_int(&metrics,"fx_passes"))},{"failures",qint64(calldata_int(&metrics,"fx_failures"))},{"renders",qint64(calldata_int(&metrics,"renders"))},{"renderMs",calldata_float(&metrics,"render_ms")}});calldata_free(&metrics);}obs_source_release(source);
    cachedAnswer=QJsonDocument(QJsonObject{{"id",id},{"ok",ok},{"state",data},{"ui",ui}}).toJson();answerPending=true;publishAnswer();
}
void click(const char*name){auto*p=panel();auto*b=p?p->findChild<QPushButton*>(name):nullptr;check(b&&b->isEnabled(),QString("button available: %1").arg(name));if(b&&b->isEnabled())b->click();}
void setNumber(const char*name,double v){auto*p=panel();auto*f=p?p->findChild<QDoubleSpinBox*>(name):nullptr;check(f!=nullptr,QString("field available: %1").arg(name));if(f)f->setValue(v);}
void finish(){
    auto*main=mainWidget();auto*p=panel();auto*tabs=p?p->findChild<QTabWidget*>("spatial.tabs"):nullptr;
    check(p!=nullptr,"native dock content exists");check(tabs&&tabs->count()==5,"expected native tabs exist");bool native=false;if(p)for(auto*w=p->parentWidget();w;w=w->parentWidget())if(qobject_cast<QDockWidget*>(w))native=true;check(native,"content is inside OBS QDockWidget");
    QJsonArray labels;
    if(tabs)for(int i=0;i<tabs->count();++i){tabs->setCurrentIndex(i);labels.append(tabs->tabText(i));QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);check(p->grab().save(output+QString("/dock-tab-%1.png").arg(i)),QString("real dock tab %1 screenshot").arg(i));}
    if(tabs)tabs->setCurrentIndex(0);if(main)check(main->grab().save(output+"/obs-main.png"),"real OBS main window screenshot");
    QJsonObject settings;auto*source=stageSource();if(source){auto*d=currentSettings(source);settings=QJsonDocument::fromJson(obs_data_get_json(d)).object();obs_data_release(d);obs_source_release(source);}
    if(!scenario.startsWith("camera-remake")&&!scenario.startsWith("v3")&&scenario!="phase1"&&scenario!="v2"&&scenario!="v2persist"&&scenario!="v2hold"&&scenario!="v2regress"&&scenario!="v2migrate"){
        auto*layers=p?p->findChild<QListWidget*>("spatial.layers"):nullptr;check(layers&&layers->count()>=3,"demo layers are editable in dock");check(settings.value("camera_x").toDouble()==177,"camera control persisted to actual OBS source settings");
        if(scenario!="phase2"){auto*keys=p?p->findChild<QTableWidget*>("spatial.keyframes"):nullptr;check(keys&&keys->rowCount()>=2,"keyframe table populated");auto*presets=p?p->findChild<QComboBox*>("spatial.preset-choice"):nullptr;check(presets&&presets->findText("QA Persisted")>=0,"saved preset available in native UI");}
    }
    auto*perf=p?p->findChild<QLabel*>("spatial.performance"):nullptr;
    QJsonObject report{{"scenario",scenario},{"checks",checks},{"failed",failures},{"tabs",labels},{"qtRuntime",qVersion()},{"stageSettings",settings},{"performanceLabel",perf?perf->text():QString()}};
    QFile file(output+"/dock-smoke.json");if(file.open(QIODevice::WriteOnly))file.write(QJsonDocument(report).toJson());
    obs_frontend_save();blog(LOG_INFO,"[SpatialFX QA] scenario %s finished: %d failures",scenario.toUtf8().constData(),failures);
    QTimer::singleShot(1000,main,[main](){main->close();});
}

void lifecycle(){
    auto*original=obs_frontend_get_current_scene();auto*originalStage=stageSource();
    auto*seed=originalStage?currentSettings(originalStage):nullptr;auto*arr=seed?obs_data_get_array(seed,"layers"):nullptr;auto*first=arr?obs_data_array_item(arr,0):nullptr;auto*image=first?obs_get_source_by_uuid(obs_data_get_string(first,"uuid")):nullptr;
    auto*imageSettings=image?obs_source_get_settings(image):nullptr;auto*test=obs_scene_create("Spatial FX Lifecycle QA");
    if(imageSettings&&test){
        auto*source=obs_source_create("image_source","Spatial lifecycle original",imageSettings,nullptr);auto*item=source?obs_scene_add(test,source):nullptr;
        obs_frontend_set_current_scene(obs_scene_get_source(test));click("spatial.refresh");click("spatial.create-stage");
        if(item)obs_sceneitem_select(item,true);click("spatial.import-selected");
        auto*stage=stageSource();auto*d=stage?currentSettings(stage):nullptr;auto*layers=d?obs_data_get_array(d,"layers"):nullptr;
        check(layers&&obs_data_array_count(layers)==1,"selected source imports into actual stage");check(item&&!obs_sceneitem_visible(item),"import hides original item");
        if(source)obs_source_set_name(source,"Spatial lifecycle renamed");click("spatial.refresh");auto*list=panel()->findChild<QListWidget*>("spatial.layers");check(list&&list->count()==1&&list->item(0)->text()=="Spatial lifecycle renamed","UUID association survives source rename");
        click("spatial.restore-all");check(item&&obs_sceneitem_visible(item),"restore button restores original visibility");
        if(item)obs_sceneitem_select(item,true);click("spatial.import-selected");if(source)obs_source_remove(source);click("spatial.refresh");
        check(list&&list->count()==1&&list->item(0)->text().contains(QString::fromUtf8("源已删除")),"deleted source marked safely in dock");click("spatial.restore-all");
        obs_data_array_release(layers);obs_data_release(d);obs_source_release(stage);obs_source_release(source);
    }else check(false,"lifecycle fixture available");
    if(original){obs_frontend_set_current_scene(original);click("spatial.refresh");}
    auto*checkStage=stageSource();check(checkStage!=nullptr,"scene switching returns to persisted stage");obs_source_release(checkStage);obs_source_release(original);obs_source_release(originalStage);obs_source_release(image);obs_data_release(imageSettings);obs_data_release(first);obs_data_array_release(arr);obs_data_release(seed);if(test)obs_scene_release(test);
    QTimer::singleShot(2000,qApp,finish);
}

#include "v390_qa.inc"
#include "v2_qa.inc"
#include "v3_qa.inc"
#include "v31_qa.inc"
#include "v32_qa.inc"
#include "v32fix_qa.inc"
#include "v33_qa.inc"
#include "v33fix_qa.inc"
#include "v33ui_qa.inc"
#include "v34_qa.inc"
#include "v341_qa.inc"
#include "v342_qa.inc"
#include "v342patch_qa.inc"
#include "v35_qa.inc"
#include "v35_ui_qa.inc"
#include "v36_qa.inc"
void exercise(){
    if(scenario=="v36"){v36qa::exercise();return;}
    if(scenario=="v36-persist"){v36qa::persist();return;}
    if(scenario=="v36-baseline"){v36qa::baseline();return;}
    if(scenario=="v35-baseline"){v35Baseline();return;}
    if(scenario=="v35"){v35exercise();return;}
    if(scenario=="v35-ui"){v35ui();return;}
    if(scenario=="v35-persist"){v35persist();return;}
    auto*main=mainWidget();if(main)main->resize(1460,920);if(scenario=="baseline"){QTimer::singleShot(3000,qApp,[]{mainWidget()->close();});return;}auto*p=panel();if(!p){check(false,"dock found for scenario");finish();return;}
    if(scenario=="baseline"){QTimer::singleShot(3000,qApp,[]{mainWidget()->close();});return;}
    if(scenario=="v390"){v390qa::run();return;}
    if(scenario=="v381"){
        auto*t=p->findChild<QWidget*>("spatial.timeline32");auto*dest=p->findChild<QDoubleSpinBox*>("spatial.destination381");
        auto*now=p->findChild<QDoubleSpinBox*>("spatial.playhead32");auto*go=p->findChild<QPushButton*>("spatial.move-key381");
        auto*v=p->findChild<QScrollBar*>("spatial.tracks381");auto*h=p->findChild<QScrollBar*>("spatial.time381");
        check(t&&v&&h&&dest&&now&&go,"381 time controls loaded");
        if(t&&v&&h&&dest&&now&&go){
            QPointF pt(10,44);QMouseEvent expand(QEvent::MouseButtonPress,pt,t->mapToGlobal(pt),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(t,&expand);
            QApplication::processEvents();check(t->height()==302&&v->maximum()>0,"expanded timeline shows ten rows");
            auto wheel=[](QWidget*w,Qt::KeyboardModifiers mods){QPointF pos(220,45);QWheelEvent evt(pos,w->mapToGlobal(pos),{},QPoint(0,-120),Qt::NoButton,mods,Qt::NoScrollPhase,false);QApplication::sendEvent(w,&evt);};
            wheel(t,Qt::NoModifier);check(v->value()>0,"vertical wheel");const int beforeShift=h->value();wheel(t,Qt::ShiftModifier);check(h->value()==beforeShift,"Shift wheel leaves time viewport fixed");wheel(t,Qt::AltModifier);check(h->value()>0,"Alt wheel pans");
            dest->setValue(2.5);wheel(dest,Qt::NoModifier);check(dest->value()==2.5,"wheel protected");
            check(t->parentWidget()->grab(QRect(0,0,t->parentWidget()->width(),h->geometry().bottom()+1)).save(output+"/tracks.png"),"timeline screenshot");
            check(dest->parentWidget()->grab(QRect(0,dest->y(),dest->parentWidget()->width(),dest->height())).save(output+"/time-row.png"),"time row screenshot");
        }
        auto*tabs=p->findChild<QTabWidget*>("spatial.tabs");if(tabs)tabs->setCurrentIndex(2);
        if(auto*add=p->findChild<QPushButton*>("spatial.fx-add34")){
            QTimer::singleShot(0,qApp,[]{if(auto*m=qobject_cast<QMenu*>(QApplication::activePopupWidget())){m->actions().last()->trigger();m->close();}});add->click();
            QApplication::processEvents();auto*card=p->findChild<QWidget*>("spatial.fx380.global");
            check(card&&card->property("fxCard").toBool()&&card->findChild<QDoubleSpinBox*>("spatial.fx380.widescreen.progress"),"stage has independent FX card");
            auto*enabled=card?card->findChild<QCheckBox*>("spatial.fx380.widescreen.enabled"):nullptr;
            auto*diamond=card?card->findChild<QToolButton*>("spatial.fx381.widescreen.animation"):nullptr;
            auto*progress=card?card->findChild<QDoubleSpinBox*>("spatial.fx380.widescreen.progress"):nullptr;
            check(enabled&&diamond&&progress&&!diamond->isEnabled()&&!progress->isVisibleTo(card),"inactive bars collapse parameters and disable shortcut");
            auto*scroll=p->findChild<QScrollArea*>("spatial.editor-scroll33");
            auto*remove=card?card->findChild<QToolButton*>("spatial.fx381.stage.remove"):nullptr;
            auto findBars=[p](){for(auto*combo:p->findChildren<QComboBox*>())for(int i=0;i<combo->count();++i)if(combo->itemText(i).contains(QString::fromUtf8("舞台 · 21:9 黑边")))return std::make_pair(combo,i);return std::make_pair(static_cast<QComboBox*>(nullptr),-1);};
            const auto entry=findBars();check(entry.first!=nullptr,"FX import inserts stage track immediately");
            if(enabled&&diamond&&progress){
                enabled->click();QApplication::processEvents();
                check(diamond->isEnabled()&&progress->isVisibleTo(card),"enabled bars reveal parameters and shortcut");
                check(card->grab().save(output+"/stage-card.png"),"stage card screenshot");
                diamond->click();
            }
            QApplication::processEvents();
            check(entry.first&&tabs&&tabs->currentIndex()==0&&entry.first->currentIndex()==entry.second,"diamond selects the stage track in camera tab");
            check(p->findChild<QDoubleSpinBox*>("spatial.param32.widescreenProgress")!=nullptr,"stage track exposes bar progress");
            if(scroll){
                auto*dock=qobject_cast<QDockWidget*>(p->parentWidget());auto*window=qobject_cast<QMainWindow*>(mainWidget());
                auto*record=p->findChild<QPushButton*>("spatial.record32");auto*fold=p->findChild<QToolButton*>("spatial.import-toggle33");
                if(fold&&fold->isChecked())fold->click();
                auto*structure=p->findChild<QPushButton*>("spatial.structure-expand33");
                if(structure&&structure->isChecked())structure->click();
                check(v&&v->maximum()>0&&v->value()==v->maximum(),"stage jump reveals progress below expanded camera");
                auto settle=[](){for(int i=0;i<4;++i)QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);};
                if(window&&dock&&record){
                    dock->show();dock->raise();settle();const auto original=dock->width();
                    window->resizeDocks({dock},{580},Qt::Horizontal);settle();const auto wide=record->width();
                    window->resizeDocks({dock},{180},Qt::Horizontal);settle();
                    check(record->width()<wide,QString("record button shrinks %1 to %2").arg(wide).arg(record->width()));
                    auto fits=[&]{return scroll->horizontalScrollBar()->maximum()==0&&scroll->widget()->width()<=scroll->viewport()->width()&&scroll->mapTo(p,QPoint(scroll->width(),0)).x()<=p->width()&&p->width()<=dock->width();};
                    check(fits(),QString("narrow dock %1 content %2 viewport %3 panel %4").arg(dock->width()).arg(scroll->widget()->width()).arg(scroll->viewport()->width()).arg(p->width()));
                    bool visible=true;
                    for(const auto*name:{"spatial.reset-current32","spatial.redo32","spatial.start32","spatial.move-key381","spatial.snap32"}){
                        auto*b=p->findChild<QPushButton*>(name);visible&=b&&b->isVisibleTo(p)&&b->mapTo(p,QPoint(b->width(),0)).x()<=p->width()&&b->width()>=b->fontMetrics().horizontalAdvance(b->text());
                    }
                    check(visible,"rightmost controls fit native dock");
                    scroll->verticalScrollBar()->setValue(0);settle();
                    check(p->grab().save(output+"/narrow-editor.png"),"minimum width screenshot");
                    check(scroll->widget()->grab().save(output+"/editor-controls.png"),"whole camera editor at minimum width");
                    if(entry.first)entry.first->setCurrentIndex(0);settle();
                    check(fits(),"camera controls fit after switching object");
                    scroll->ensureWidgetVisible(record,0,140);settle();
                    check(p->grab().save(output+"/narrow-camera.png"),"camera at native minimum screenshot");
                    window->resizeDocks({dock},{original},Qt::Horizontal);settle();
                }else check(false,"native dock and record available");
            }else check(false,"editor viewport exists");
            if(tabs)tabs->setCurrentIndex(2);
            if(remove){
                QTimer::singleShot(0,qApp,[]{if(auto*box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))box->button(QMessageBox::Yes)->click();});
                remove->click();QApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);QApplication::processEvents();
                check(!findBars().first&&!p->findChild<QWidget*>("spatial.fx380.global"),"card removal deletes track and card");
            }else check(false,"remove button available");
        }else check(false,"FX add button");
        QTimer::singleShot(1200,qApp,finish);return;
    }
    if(scenario=="phase1"){finish();return;}

    if(scenario=="presets"){
        click("spatial.refresh");auto*source=stageSource();auto*before=source?currentSettings(source):nullptr;
        const auto previous=before?QJsonDocument::fromJson(obs_data_get_json(before)).object().value("layers").toArray():QJsonArray{};
        auto*choice=p->findChild<QComboBox*>("spatial.preset-choice");const int index=choice?choice->findText("QA Persisted"):-1;
        check(index>=0,"named preset exists before apply");if(index>=0)choice->setCurrentIndex(index);
        setNumber("spatial.camera-x",999);click("spatial.apply-preset");
        auto*after=source?currentSettings(source):nullptr;check(after&&obs_data_get_double(after,"camera_x")==177,"named preset restores camera through actual button");
        const auto current=after?QJsonDocument::fromJson(obs_data_get_json(after)).object().value("layers").toArray():QJsonArray{};
        bool stable=previous.size()==current.size();for(qsizetype i=0;stable&&i<previous.size();++i)stable=previous[i].toObject().value("uuid")==current[i].toObject().value("uuid")&&previous[i].toObject().value("scene_uuid")==current[i].toObject().value("scene_uuid");
        check(stable,"preset apply preserves actual layer and scene UUIDs");obs_data_release(before);obs_data_release(after);obs_source_release(source);
        QTimer::singleShot(2500,qApp,finish);return;
    }

    if(scenario=="v34-hold"){
        click("spatial.refresh");
        QSaveFile ready(output+"/native-ready.json");
        if(ready.open(QIODevice::WriteOnly)){
            ready.write(QJsonDocument(QJsonObject{{"ready",true},{"scenario",scenario},{"pid",qint64(QCoreApplication::applicationPid())},{"utc",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)}}).toJson());
            ready.commit();
        }
        return;
    }
    if(scenario=="v341"){v341exercise();return;}
    if(scenario=="v342"){v342exercise();return;}
    if(scenario=="v342patch"){v342patchExercise();return;}
    if(scenario=="v342patch-persist"){v342patchPersist();return;}
    if(scenario=="v342-persist"){v342persist();return;}
    if(scenario=="v341-persist"){v341persist();return;}
    if(scenario=="v34"){v34exercise();return;}
    if(scenario=="v34-persist"){v34persist();return;}
    if(scenario=="v33"){v33exercise();return;}
    if(scenario=="v33-ui"){v33uiExercise();return;}
    if(scenario=="v33-fix"){v33fixExercise();return;}
    if(scenario=="v33-fix-persist"){v33fixPersist();return;}
    if(scenario=="v33-fix-hold"){click("spatial.refresh");return;}
    if(scenario=="v33-edge"){v33edge();return;}
    if(scenario=="v33-shutdown"){v33shutdown();return;}
    if(scenario=="v33-persist"){v33persist();return;}
    if(scenario=="camera-remake-fix"){v32fixExercise();return;}
    if(scenario=="camera-remake-edit"){v32editExercise();return;}
    if(scenario=="camera-remake-dense"){v32denseExercise();return;}
    if(scenario=="camera-remake-audio"){v32audioExercise();return;}
    if(scenario=="camera-remake-persist"){QTimer::singleShot(1500,qApp,finish);return;}
    if(scenario=="camera-remake"){v32exercise();return;}
    if(scenario=="camera-remake-hold"){click("spatial.refresh");return;}
    if(scenario=="v31"){v31exercise();return;}
    if(scenario=="v3"){v3exercise();return;}
    if(scenario=="v3hold"){click("spatial.refresh");return;}
    if(scenario=="v2regress"){v2regression();return;}
    if(scenario=="v2"){v2exercise();return;}
    if(scenario=="v2migrate"){
        click("spatial.refresh");auto*stage=stageSource();auto*d=stage?currentSettings(stage):nullptr;auto*a=d?obs_data_get_array(d,"layers"):nullptr;auto*l=a?obs_data_array_item(a,0):nullptr;
        check(d&&obs_data_get_int(d,"schema_version")==2,"actual v1 scene saved as schema2 after installed upgrade");check(l&&obs_data_get_double(l,"z")>0,"actual v1 all-flat scene receives depth after upgrade");check(d&&obs_data_get_double(d,"animation_duration")==3,"v1 three-second animation survives installed upgrade");
        obs_data_release(l);obs_data_array_release(a);obs_data_release(d);obs_source_release(stage);QTimer::singleShot(4000,qApp,finish);return;
    }
    if(scenario=="v2persist"){
        click("spatial.refresh");auto*stage=stageSource();auto*d=stage?currentSettings(stage):nullptr;
        check(d&&obs_data_get_int(d,"schema_version")==2,"schema2 persisted across restart");
        auto*extra=d?obs_data_get_array(d,"extra_lights"):nullptr;check(extra&&obs_data_array_count(extra)>=1,"additional area light persisted");
        obs_data_array_release(extra);obs_data_release(d);obs_source_release(stage);QTimer::singleShot(3000,qApp,finish);return;
    }
    if(scenario=="stress"){
        click("spatial.create-demo");if(auto*fx=p->findChild<QCheckBox*>("spatial.fx-enabled"))fx->setChecked(true);auto*light=p->findChild<QCheckBox*>("spatial.light-enabled");if(light)light->setChecked(true);
        auto*t=new QTimer(qApp);t->setInterval(std::clamp(qEnvironmentVariableIntValue("SPATIAL_QA_STRESS_INTERVAL_MS")?qEnvironmentVariableIntValue("SPATIAL_QA_STRESS_INTERVAL_MS"):2,1,100));auto*step=new int(0);
        QObject::connect(t,&QTimer::timeout,qApp,[t,step]{
            const int n=(*step)++;auto*p=panel();if(!p)return;
            const char*names[]={"spatial.light-x","spatial.light-y","spatial.light-z","spatial.camera-x","spatial.camera-y","spatial.camera-z","spatial.camera-ry","spatial.layer-z"};
            for(int i=0;i<8;++i){auto*f=p->findChild<QDoubleSpinBox*>(names[i]);if(f)f->setValue(i==6?((n*31)%360-180):(i==5?-1500+(n%7)*250:((n*(71+i*13))%4000-2000)));}
            if(n%100==0)blog(LOG_INFO,"[SpatialFX QA] stress edits=%d",n*8);
            if(n>=std::clamp(qEnvironmentVariableIntValue("SPATIAL_QA_STRESS_ITERATIONS")?qEnvironmentVariableIntValue("SPATIAL_QA_STRESS_ITERATIONS"):2000,2000,200000)){t->stop();delete step;setNumber("spatial.camera-x",177);setNumber("spatial.camera-y",0);setNumber("spatial.camera-z",-1500);setNumber("spatial.camera-ry",0);check(true,QString("%1 spatial edits finished without process termination").arg((n+1)*8));QTimer::singleShot(1500,qApp,finish);}
        });t->start();return;
    }
    if(scenario=="lifecycle"){lifecycle();return;}
    if(scenario=="persist"||scenario=="hold"||scenario=="v2hold"){click("spatial.refresh");int hold=qEnvironmentVariableIntValue("SPATIAL_QA_HOLD_SECONDS");if(scenario=="hold"||scenario=="v2hold")hold=std::clamp(hold,10,600);else hold=3;QTimer::singleShot(hold*1000,qApp,finish);return;}
    click("spatial.create-demo");auto*layers=p->findChild<QListWidget*>("spatial.layers");if(layers)layers->setCurrentRow(0);setNumber("spatial.layer-z",0);setNumber("spatial.camera-x",177);
    if(scenario!="phase2"){
        setNumber("spatial.key-time",0);click("spatial.add-key");setNumber("spatial.camera-x",277);setNumber("spatial.key-time",3);click("spatial.add-key");setNumber("spatial.camera-x",177);
        auto*name=p->findChild<QLineEdit*>("spatial.preset-name");if(name)name->setText("QA Persisted");click("spatial.save-preset");click("spatial.play");
        QTimer::singleShot(2500,qApp,[]{click("spatial.stop");});
    }
    if(scenario=="phase4"){
        auto*light=p->findChild<QCheckBox*>("spatial.light-enabled");if(light)light->setChecked(true);setNumber("spatial.light-intensity",2.0);setNumber("spatial.fx-saturation",.8);
    }
    QTimer::singleShot(scenario=="phase4"?25000:15000,qApp,finish);
}
void event(enum obs_frontend_event e,void*){if(e==OBS_FRONTEND_EVENT_FINISHED_LOADING)QTimer::singleShot(1800,qApp,exercise);}
}
bool obs_module_load(void){registerAlphaFixture();output=qEnvironmentVariable("SPATIAL_QA_OUTPUT");scenario=qEnvironmentVariable("SPATIAL_QA_SCENARIO");if(output.isEmpty())return false;if(scenario.isEmpty())scenario="phase1";QDir().mkpath(output);obs_frontend_add_event_callback(event,nullptr);auto*bridgeTimer=new QTimer(qApp);bridgeTimer->setInterval(30);QObject::connect(bridgeTimer,&QTimer::timeout,qApp,bridge);bridgeTimer->start();return true;}
void obs_module_unload(void){obs_frontend_remove_event_callback(event,nullptr);}
