#include "procedural_source.hpp"
#include <obs.h>
#include <cmath>
#include <iostream>
#include <limits>
using namespace spatial;
namespace {int checks=0,failures=0;void check(bool value,const char*message){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<message<<'\n';}}bool near(double a,double b){return std::abs(a-b)<1e-6;}}
int main(){
 auto g=makeGenerator(GeneratorType::Snow);Camera camera;
 check(!evaluateGenerator(g,0,{},camera).active,"disabled generators allocate no draw work");
 g.enabled=true;g.side=GeneratorSide::Both;g.frontRatio=.25;g.values["count"]=128;
 auto e=evaluateGenerator(g,0,{},camera);
 check(e.active&&e.frontCount==32&&e.backCount==96,"front and back divide one particle budget");
 g.values["count"]=9000;e=evaluateGenerator(g,0,{},camera);
 check(e.frontCount+e.backCount==512,"untrusted particle count obeys upper budget");
 g.values["count"]=128;g.plane.position={10,20,5};g.targetInstanceId="target";
 EvaluatedSurface surface;surface.instanceId="target";surface.plane.position={100,200,30};surface.plane.rotation.z=90;surface.plane.scaleX=2;surface.plane.scaleY=3;
 surface.right={0,1,0};surface.down={-1,0,0};surface.normal={0,0,1};
 auto bound=evaluateGenerator(g,0,{surface},camera);
 check(bound.active&&near(bound.plane.position.x,40)&&near(bound.plane.position.y,220)&&near(bound.plane.position.z,35),"binding follows evaluated target scale and rotation");
 check(bound.cameraFront.z<-.99,"front points toward default camera");
 camera.position.z=1500;bound=evaluateGenerator(g,0,{surface},camera);
 check(bound.cameraFront.z>.99,"front switches physical surface side when camera passes behind target");
 check(!evaluateGenerator(g,0,{},camera).active,"missing instance binding safely suppresses generator");
 auto wrong=surface;wrong.instanceId="same-name-other-instance";
 check(!evaluateGenerator(g,0,{wrong},camera).active,"bindings never match labels or source identities");
 g.targetInstanceId.clear();g.plane.position={10,20,5};g.animation["x"].enabled=true;g.animation["x"].put({0,0});g.animation["x"].put({2000000,200});
 g.animation["colorR"].enabled=true;g.animation["colorR"].put({0,.2});g.animation["colorR"].put({2000000,.8});
 auto at=generatorAt(g,1000000);check(near(at.plane.position.x,100)&&near(at.color.x,.5),"pose and color animation share parameter paths");
 check(near(g.plane.position.x,10)&&near(g.color.x,1),"evaluation never overwrites base layout");
 check(near(generatorAt(g,1000000,false).plane.position.x,10),"animation bypass keeps authoring state");
 g.width=std::numeric_limits<double>::quiet_NaN();g.opacity=-10;g.frontRatio=2;g.values["speed"]=std::numeric_limits<double>::infinity();
 at=generatorAt(g,0,false);check(std::isfinite(at.width)&&at.width>0&&at.opacity==0&&at.frontRatio==1&&std::isfinite(generatorValue(at,"speed")),"invalid numeric input is sanitized before graphics");
 auto fire=makeGenerator(GeneratorType::Fire);fire.enabled=true;check(evaluateGenerator(fire,2000000,{},camera).active,"independent fire requires no source canvas");
 auto snow=makeGenerator(GeneratorType::Snow);check(snow.id!=fire.id&&!snow.id.empty(),"new generators receive distinct persistent identities");
 auto*data=obs_data_create();g.width=600;g.opacity=.8;g.values["speed"]=42;g.targetInstanceId="target";g.label="雪";writeGenerators(data,{g,fire});auto restored=readGenerators(data);
 check(restored.size()==2,"independent generators survive save and reload");
 if(restored.size()==2){check(restored[0].id==g.id&&restored[0].targetInstanceId=="target"&&restored[0].type==GeneratorType::Snow,"serialization preserves generator and target identities");check(near(generatorAt(restored[0],1000000).plane.position.x,100)&&near(generatorValue(restored[0],"speed"),42),"parameters and keyframes survive save and reload");}
 obs_data_release(data);
 for(int i=0;i<kGeneratorTypeCount;++i){auto item=makeGenerator(GeneratorType(i));item.enabled=true;auto a=evaluateGenerator(item,3250000,{},camera),b=evaluateGenerator(item,3250000,{},camera);check(a.active&&near(a.seconds,3.25)&&a.frontCount==b.frontCount&&a.backCount==b.backCount,"all algorithms evaluate deterministically at explicit timeline time");}
 for(auto type:{GeneratorType::CrossSparkle,GeneratorType::Bokeh,GeneratorType::NeonHeart}){
  auto item=makeGenerator(type);item.enabled=true;item.side=GeneratorSide::Both;item.frontRatio=.25;
  check(setGeneratorValue(item,"count",128),"new particle styles expose particle count");
  auto sample=evaluateGenerator(item,1000000,{},camera);
  check(sample.frontCount==32&&sample.backCount==96,"new particle styles draw the selected population on both sides");
  item.animation["size"].enabled=true;item.animation["size"].put({0,32});item.animation["size"].put({2000000,160});
  auto*saved=obs_data_create();writeGenerators(saved,{item});auto loaded=readGenerators(saved);obs_data_release(saved);
  check(loaded.size()==1&&loaded[0].type==type&&near(generatorValue(generatorAt(loaded[0],1000000),"size"),96),"new styles retain their identity and animated size after a reload");
 }
 std::cout<<checks<<" checks, "<<failures<<" failures\n";return failures?1:0;
}
