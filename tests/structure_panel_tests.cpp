#include "widgets.hpp"
#include "scene_evaluator.hpp"
#include "timeline_object.hpp"
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QTimer>
#include <QMouseEvent>
#include <cstdio>
#include <stdexcept>
#include <cmath>

using namespace spatial;
void check(bool ok,const char*name){std::fprintf(stderr,"%s: %s\n",ok?"PASS":"FAIL",name);if(!ok)throw std::runtime_error(name);}
template<class T>T*field(QWidget&w,const char*name){auto*p=w.findChild<T*>(name);check(p!=nullptr,name);return p;}
Layer layer(const char*id,SurfaceRole role){Layer l;l.instanceId=id;l.label=id;l.importWidth=600;l.importHeight=400;l.assembly.role=role;return l;}
void answer(bool accept){QTimer::singleShot(0,qApp,[accept]{for(auto*w:QApplication::topLevelWidgets())if(auto*box=qobject_cast<QMessageBox*>(w))for(auto*b:box->buttons())if(box->buttonRole(b)==(accept?QMessageBox::AcceptRole:QMessageBox::RejectRole)){b->click();return;}});}
int main(int argc,char**argv){
    check(obs_startup("en-US",nullptr,nullptr),"OBS initialized");QApplication app(argc,argv);
    try{
        StageModel model;model.layers={layer("wall",SurfaceRole::Background),layer("floor-a",SurfaceRole::Floor),layer("floor-b",SurfaceRole::Floor),layer("actor-a",SurfaceRole::Free),layer("actor-b",SurfaceRole::Free)};
        model.layers[2].plane.position.x=900;
        StructurePreview*preview=new StructurePreview;StructurePanel panel(preview);panel.resize(720,760);panel.show();
        int commits=0,previews=0,cancels=0;StageModel candidate;
        panel.previewDocument=[&](const auto&m){candidate=m;++previews;};panel.cancelPreview=[&]{++cancels;};panel.applyDocument=[&](const auto&m){model=m;++commits;panel.refresh(model,3);};preview->select=[&](int i){panel.refresh(model,i);};panel.refresh(model,3);
        auto*roles=field<QComboBox>(panel,"spatial.assembly-role370");auto*parents=field<QComboBox>(panel,"spatial.assembly-parent370");auto*apply=field<QPushButton>(panel,"spatial.assembly-apply370");auto*show=field<QPushButton>(panel,"spatial.assembly-preview370");auto*cancel=field<QPushButton>(panel,"spatial.assembly-cancel370");
        roles->setCurrentIndex(int(SurfaceRole::Insert));check(model.layers[3].assembly.role==SurfaceRole::Free,"role selection stays in draft");check(parents->count()==3&&parents->findData("floor-a")>0&&parents->findData("floor-b")>0&&parents->findData("wall")<0,"insert reference list contains independent floors only");
        parents->setCurrentIndex(parents->findData("floor-b"));show->click();check(previews==1&&commits==0&&candidate.layers[3].assembly.parentInstanceId=="floor-b"&&model.layers[3].assembly.parentInstanceId.empty(),"preview uses a copied document without mutation");cancel->click();check(cancels==1&&roles->currentIndex()==int(SurfaceRole::Free),"cancel restores role and published preview");
        roles->setCurrentIndex(int(SurfaceRole::Insert));parents->setCurrentIndex(parents->findData("floor-a"));apply->click();check(commits==1&&model.layers[3].assembly.parentInstanceId=="floor-a"&&model.layers[4].assembly.parentInstanceId.empty(),"apply binds only the selected instance");
        const auto before=evaluateSceneAt(model,0);field<QPushButton>(panel,"spatial.assembly-unlink370")->click();const auto after=evaluateSceneAt(model,0);const auto delta=sub(before.surfaces[3].plane.position,after.surfaces[3].plane.position);check(commits==2&&model.layers[3].assembly.parentInstanceId.empty()&&dot(delta,delta)<1e-10,"unlink preserves evaluated world pose");
        model.layers[3].locked=true;panel.refresh(model,3);check(!roles->isEnabled()&&!show->isEnabled()&&!apply->isEnabled(),"locked instance disables assembly mutations");model.layers[3].locked=false;panel.refresh(model,3);
        model.layers[3].animation["x"].enabled=true;model.layers[3].animation["x"].put({0,12});panel.refresh(model,3);roles->setCurrentIndex(int(SurfaceRole::Insert));parents->setCurrentIndex(parents->findData("floor-a"));answer(false);apply->click();check(commits==2&&model.layers[3].animation["x"].contains(0),"cancel animation-space change retains keys");answer(true);show->click();check(candidate.layers[3].animation.count("x")==0,"accepted coordinate-space change clears affected spatial track");apply->click();check(commits==3&&model.layers[3].animation.count("x")==0,"applying confirmed preview does not request confirmation twice");
        auto*fold=field<QPushButton>(panel,"spatial.structure-expand33");check(!fold->isChecked(),"assembly initially collapsed");fold->click();
        auto*views=field<QComboBox>(panel,"spatial.structure-view370");for(int i=0;i<4;++i){views->setCurrentIndex(i);QApplication::processEvents();check(preview->view==i&&!preview->grab().isNull(),"shared geometry renders each observation view");}
        panel.refresh(model,3);field<QDoubleSpinBox>(panel,"spatial.assembly-anchor-u370")->setValue(.25);field<QDoubleSpinBox>(panel,"spatial.assembly-anchor-v370")->setValue(.8);apply->click();check(std::abs(model.layers[3].assembly.anchorU-.25)<1e-8&&std::abs(model.layers[3].assembly.anchorV-.8)<1e-8,"normalized contact anchor is retained per instance");
        StageModel overlap;overlap.layers={layer("overlap-a",SurfaceRole::Free),layer("overlap-b",SurfaceRole::Free)};StructurePreview stacked;stacked.resize(400,240);stacked.model=overlap;stacked.view=0;stacked.selected=0;stacked.select=[&](int i){stacked.selected=i;};stacked.show();stacked.grab();auto click=[&]{const QPointF point(200,130);QMouseEvent event(QEvent::MouseButtonPress,point,point,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(&stacked,&event);};click();check(stacked.selected==1,"overlap click selects the next instance");click();check(stacked.selected==0,"repeated overlap click cycles back to the obscured instance");
        std::string error;const auto copied=model.layers[3];check(duplicateTimelineLayer(model,copied,error)&&model.layers.back().assembly.parentInstanceId=="floor-a","single insert duplication retains its own floor reference");model.layers.erase(model.layers.begin()+1);const auto count=model.layers.size();check(!duplicateTimelineLayer(model,copied,error)&&model.layers.size()==count,"stale layer clipboard rejects a removed assembly parent");
        StageModel box;box.layers={layer("box-wall",SurfaceRole::Background),layer("box-panel",SurfaceRole::Free)};StructurePanel boxPanel(new StructurePreview);boxPanel.refresh(box,1);auto*boxRole=field<QComboBox>(boxPanel,"spatial.assembly-role370");auto*boxParent=field<QComboBox>(boxPanel,"spatial.assembly-parent370");auto*boxWidth=field<QDoubleSpinBox>(boxPanel,"spatial.assembly-width370");auto*boxHeight=field<QDoubleSpinBox>(boxPanel,"spatial.assembly-height370");auto*boxDepth=field<QDoubleSpinBox>(boxPanel,"spatial.assembly-depth370");check(boxWidth->isEnabled()&&boxHeight->isEnabled(),"free layer retains editable world dimensions");for(auto role:{SurfaceRole::Floor,SurfaceRole::Ceiling,SurfaceRole::LeftWall,SurfaceRole::RightWall}){boxRole->setCurrentIndex(int(role));boxParent->setCurrentIndex(boxParent->findData("box-wall"));check(!boxWidth->isEnabled()&&!boxHeight->isEnabled()&&boxDepth->isEnabled(),"connected panel dimensions derive from reference and editable depth");check(boxWidth->toolTip()==QString::fromUtf8("接边尺寸由参考面和进深决定，解除关系后可编辑世界宽高"),"connected dimension explanation uses shared delayed hover help");}boxRole->setCurrentIndex(int(SurfaceRole::Background));check(boxWidth->isEnabled()&&boxHeight->isEnabled(),"background retains custom dimensions after role transition");
        panel.cancelCurrentPreview();panel.cancelPreview={};panel.applyDocument={};panel.previewDocument={};
    }catch(const std::exception&error){std::fprintf(stderr,"FAIL: %s\n",error.what());obs_shutdown();return 1;}
    obs_shutdown();return 0;
}
