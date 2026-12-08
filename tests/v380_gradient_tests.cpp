#include "gradient.hpp"
#include <obs-data.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <set>
#ifdef SPATIAL_GRADIENT_EDITOR_TESTS
#include "gradient_editor.hpp"
#include <QApplication>
#include <QColorDialog>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#endif
using namespace spatial;
static int gradientErrors=0,checks=0;
static void check(bool result,const char*message){++checks;if(!result){++gradientErrors;std::cerr<<"FAIL: "<<message<<'\n';}}
static bool near(double a,double b,double epsilon=1e-5){return std::abs(a-b)<epsilon;}
int main(int argc,char**argv){
 auto g=makeGradient({1,0,0},{0,0,1});
 check(g.stops.size()==2&&g.stops[0].id=="a"&&g.stops[1].id=="b","two stable default stop IDs");
 auto c=sampleGradient(g,.5);
 check(near(c.color.x,.735356983)&&near(c.color.z,.735356983)&&near(c.alpha,1),"interpolate RGB in linear light");
 g.stops[1].alpha=0;c=sampleGradient(g,.5);
 check(near(c.color.x,1)&&near(c.color.z,0)&&near(c.alpha,.5),"premultiplied interpolation prevents invisible blue fringe");
 if(argc>1&&std::string(argv[1])=="red")return gradientErrors?1:0;
 auto pixels=gradientTexture(g);
 check(near(pixels[0],1)&&near(pixels[3],1)&&near(pixels[255*4+3],0),"RGBA32F ramp endpoints and alpha");
 g=makeGradient({1,0,0},{0,0,1});
 g.stops.push_back({"hard-left",.5,{0,1,0},1});g.stops.push_back({"hard-right",.5,{1,1,0},1});
 normalizeGradient(g);c=sampleGradient(g,.5);
 check(g.stops[1].id=="hard-left"&&g.stops[2].id=="hard-right","equal-position sort preserves authored hard-edge order");
 check(near(c.color.x,1)&&near(c.color.y,1),"hard edge selects last coincident stop at exact position");
 c=sampleGradient(g,.5-1e-7);check(c.color.x<.001&&c.color.y>.999,"hard edge retains preceding color on left");
 const auto original=g;reverseGradient(g);reverseGradient(g);
 check(g==original,"two reversals retain IDs and equal-position order");
 auto id=addGradientStop(g,.3);check(!id.empty()&&gradientValue(g,"stop."+id+".position")&&near(*gradientValue(g,"stop."+id+".position"),.3),"new stop exposes animation by stable ID");
 *gradientValue(g,"stop."+id+".position")=.9;normalizeGradient(g);
 check(near(*gradientValue(g,"stop."+id+".position"),.9),"position reorder retains animation identity");
 check(removeGradientStop(g,id)&&!gradientValue(g,"stop."+id+".r"),"deletion removes requested identity");
 while(g.stops.size()>2)removeGradientStop(g,g.stops[1].id);
 check(!removeGradientStop(g,g.stops[0].id)&&g.stops.size()==2,"deletion enforces two-stop minimum");
 while(g.stops.size()<8)addGradientStop(g,.4);
 check(addGradientStop(g,.7).empty()&&g.stops.size()==8,"addition enforces eight-stop maximum");
 obs_data_t*data=obs_data_create();writeGradient(data,g);auto*parsed=obs_data_create_from_json(obs_data_get_json(data));auto restored=readGradient(parsed);obs_data_release(parsed);obs_data_release(data);
 check(restored==g,"OBS JSON round trip preserves complete gradient and IDs");
 data=obs_data_create();restored=readGradient(data,{.2,.3,.4},{.6,.7,.8});obs_data_release(data);
 check(near(restored.stops.front().color.y,.3)&&near(restored.stops.back().color.z,.8),"missing gradient uses legacy color pair");
 g.stops[0].id=g.stops[1].id;g.stops[0].position=std::numeric_limits<double>::quiet_NaN();g.stops[0].color.x=std::numeric_limits<double>::infinity();normalizeGradient(g);
 std::set<std::string> ids;for(const auto&s:g.stops)ids.insert(s.id);
 check(ids.size()==g.stops.size()&&std::isfinite(g.stops.front().position)&&std::isfinite(g.stops.front().color.x),"normalization repairs IDs and unsafe persisted values");
 check(!gradientValue(g,"stop.missing.position")&&!gradientValue(g,"stop.a.unknown"),"unknown animation keys fail safely");
#ifdef SPATIAL_GRADIENT_EDITOR_TESTS
 QApplication application(argc,argv);GradientEditor editor;editor.resize(420,130);editor.setGradient(makeGradient({1,0,0},{0,0,1}));editor.show();application.processEvents();
 int commits=0,previews=0,cancels=0;Gradient baseline=editor.gradient();
 editor.committed=[&](const Gradient&){++commits;};editor.previewChanged=[&](const Gradient&){++previews;};editor.cancelled=[&](const Gradient&){++cancels;};
 auto*choose=editor.findChild<QPushButton*>("spatial.gradient.choose");choose->click();application.processEvents();
 auto*dialog=editor.findChild<QColorDialog*>("spatial.gradient.color-dialog");
 check(dialog&&dialog->testOption(QColorDialog::DontUseNativeDialog)&&dialog->testOption(QColorDialog::ShowAlphaChannel),"Qt color picker is nonnative and supports alpha");
 if(dialog){dialog->setCurrentColor(QColor(0,255,0,100));application.processEvents();check(previews>0&&editor.gradient()!=baseline,"color change publishes live gradient preview");dialog->reject();application.processEvents();check(cancels==1&&editor.gradient()==baseline&&commits==0,"cancel restores entire original gradient without commit");}
 auto*bar=editor.findChild<QWidget*>("spatial.gradient.bar");
 QMouseEvent press(QEvent::MouseButtonPress,QPointF(bar->width()*.5,10),QPointF(bar->width()*.5,10),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);application.sendEvent(bar,&press);
 check(editor.gradient().stops.size()==3&&commits==1,"clicking gradient bar adds and commits a stop");
 editor.findChild<QPushButton*>("spatial.gradient.delete")->click();check(editor.gradient().stops.size()==2,"delete button preserves minimum two stops");
 editor.selectStop("b");editor.findChild<QDoubleSpinBox*>("spatial.gradient.position")->setValue(20);
 check(editor.selectedStopId()=="b"&&near(*gradientValue(editor.gradient(),"stop.b.position"),.2),"editor position change keeps selected stable ID");
 editor.setReadOnly(true);check(!choose->isEnabled()&&!editor.findChild<QDoubleSpinBox*>("spatial.gradient.position")->isEnabled()&&editor.findChild<QLineEdit*>("spatial.gradient.hex")->isReadOnly(),"readonly mode preserves visible gradient while disabling mutation");
#endif
 std::cout<<checks<<" checks, "<<gradientErrors<<" failures\n";return gradientErrors?1:0;
}
