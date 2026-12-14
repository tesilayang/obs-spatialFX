#include "model.hpp"
#include "timeline_object.hpp"
#include "scene_evaluator.hpp"
#include "fx_stage.hpp"
#include <cmath>
#include <iostream>
#include <set>
using namespace spatial;
namespace {
int failed=0,passed=0;
void check(bool ok,const std::string&message){std::cout<<(ok?"PASS ":"FAIL ")<<message<<'\n';ok?++passed:++failed;}
bool close(double a,double b){return std::abs(a-b)<1e-8;}
Curve linear(double first,double last){Curve c;c.enabled=true;c.put({0,first});c.put({toTime(2),last});return c;}
StageModel reopened(const StageModel&m){auto*data=modelData(m);const std::string json=obs_data_get_json(data);auto*serialized=obs_data_create_from_json(json.c_str());auto out=readModel(serialized);obs_data_release(serialized);obs_data_release(data);return out;}
Layer layer(const char*id){Layer l;l.instanceId=id;l.sourceUuid="shared-source";l.sceneUuid="scene";l.label=id;l.itemId=7;l.importWidth=640;l.importHeight=480;return l;}
}
int main(){
 {
  StageModel scene;scene.layers={layer("front"),layer("back")};
  scene.layers[1].plane.position.z=375;scene.layers[1].depthOrder=45;
  auto legacy=reopened(scene);
  check(!legacy.flatImport && legacy.layers[1].depthOrder==45 && legacy.layers[1].plane.position.z==375,"legacy keeps authored depth and order");
  scene.flatImport=true;scene.layers[1].plane.position.z=0;
  auto flat=reopened(scene);
  check(flat.flatImport && flat.layers.front().depthOrder>flat.layers.back().depthOrder,"flat import is persistent, top timeline row wins");
  std::swap(flat.layers.front(),flat.layers.back());flat=reopened(flat);
  check(flat.layers.front().instanceId=="back" && flat.layers.front().depthOrder>flat.layers.back().depthOrder,"reordered rows override stale depth keys");
 }

 {
  StageModel scene;scene.layers={layer("first"),layer("second")};
  scene.layers[0].fx.attached=true;scene.layers[0].fx.groups[7]=true;
  scene.layers[0].plane.position.x=30;scene.layers[1].plane.position.x=700;
  auto owned=makeGenerator(GeneratorType::Rain);
  owned.ownerInstanceId="first";owned.enabled=true;owned.animation["speed"]=linear(1,3);
  auto global=makeGenerator(GeneratorType::Snow);global.targetInstanceId="first";global.enabled=true;
  scene.generators={owned,global};
  auto restored=reopened(scene);
  check(restored.generators.size()==2&&restored.generators[0].ownerInstanceId=="first"&&restored.generators[1].ownerInstanceId.empty()&&restored.generators[1].targetInstanceId=="first","scoped FX and bound global objects keep separate identities on reload");
  auto state=evaluateSceneAt(scene,toTime(1));
  check(close(evaluateGenerator(owned,toTime(1),state.surfaces,state.camera).plane.position.x,30),"scoped particle position follows the owning instance among identical source items");
  auto rows=timelineObjects(scene);
  const auto row=[&](const std::string& id){return std::find_if(rows.begin(),rows.end(),[&](const auto& entry){return entry.ref.id==id;});};
  check(row(owned.id)!=rows.end()&&row(owned.id)->enabled&&row(owned.id)<row("second"),"scoped particle timeline row appears below the correct layer");
  scene.layers[0].fx.groups[7]=false;rows=timelineObjects(scene);
  check(row(owned.id)!=rows.end()&&!row(owned.id)->enabled&&row(global.id)!=rows.end()&&row(global.id)->enabled,"disabling layer particles leaves bound global particle active");
  scene.generators[0].enabled=false;rows=timelineObjects(scene);
  check(row(owned.id)==rows.end()&&contentEnd(scene)==toTime(2),"unchecked layer particle hides its row and preserves authored keyframe duration");
  scene.layers[0].locked=true;check(objectLocked(scene,generatorHandleBase)&&!objectLocked(scene,generatorHandleBase-1),"layer lock propagates only to owned generator");
  scene.generators[0].animation["speed"].locked=true;check(hasLockedLayerGenerators(scene,"first"),"removal detects a locked particle curve");
  const auto clipboard=copyTimelineLayer(scene,scene.layers[0]);
  removeLayerGenerators(scene,"first");scene.layers.erase(scene.layers.begin());
  check(scene.generators.size()==1&&scene.generators[0].id==global.id,"removing a layer discards only owned particles");
  std::string error;check(duplicateTimelineLayer(scene,clipboard,error)&&scene.generators.size()==2&&scene.generators.back().id!=owned.id&&scene.generators.back().ownerInstanceId==scene.layers.back().instanceId&&scene.generators.back().animation.at("speed").keys().size()==2,"paste from clipboard after deleting original restores independent generator and keys");
  scene.generators.resize(16,global);const auto n=scene.layers.size();
  check(!duplicateTimelineLayer(scene,clipboard,error)&&scene.layers.size()==n&&scene.generators.size()==16,"generator budget rejects whole paste without partially duplicating a layer");
  scene.generators={owned,global};restored=reopened(scene);
  check(restored.generators.size()==1&&restored.generators[0].id==global.id,"missing owners cannot become unbound world particles during reload");
 }
 // Schema7's geometry and animation carry their original units into the new container.
 auto*old=obs_data_create_from_json(R"({"schema_version":7,"camera_z":-1800,"layers":[{"uuid":"shared-source","instance_id":"legacy-actor","label":"legacy actor","import_width":640,"import_height":480,"x":123,"y":-77,"z":450,"rx":12,"ry":-23,"rz":34,"sx":-1.25,"sy":0.75,"animation":[{"parameter":"x","enabled":true,"keys":[{"time_us":"0","value":123},{"time_us":"2000000","value":323}]}]}]})");
 const auto upgraded=readModel(old);obs_data_release(old);check(upgraded.documentError.empty()&&upgraded.documentVersion==8&&upgraded.layers.size()==1,"schema7 upgrades to a usable schema8 model");
 if(!upgraded.layers.empty()){check(close(upgraded.layers[0].plane.position.x,123)&&close(upgraded.layers[0].plane.position.z,450)&&close(upgraded.layers[0].plane.scaleX,-1.25),"schema7 upgrade preserves signed world coordinates and scale");const auto scene=evaluateSceneAt(upgraded,toTime(1));check(close(scene.authoring[0].plane.position.x,223),"schema7 spatial animation retains its interpolation and units");const auto saved=reopened(upgraded);check(saved.documentError.empty()&&saved.documentVersion==8&&close(evaluateSceneAt(saved,toTime(1)).authoring[0].plane.position.x,223),"upgraded world animation survives actual JSON save and reload");}
 auto*legacy=obs_data_create_from_json(R"({"schema_version":7,"layers":[{"uuid":"legacy-source","instance_id":"legacy-fx","import_width":640,"import_height":480,"fx_stack":{"attached":true,"group_states":[{"enabled":true},{"enabled":false}],"effects":[{"id":"FX01.0","enabled":true,"strength":1},{"id":"FX02.0","enabled":true,"strength":1}]}}]})");
 const auto migratedFx=readModel(legacy);obs_data_release(legacy);if(!migratedFx.layers.empty()){const auto&stack=migratedFx.layers[0].fx;const auto*blur=findFx(stack,"FX01.0"),*sharp=findFx(stack,"FX02.0");check(blur&&fxEnabled(stack,*blur),"enabled legacy blur remains enabled after category merge");check(sharp&&!fxEnabled(stack,*sharp),"disabled legacy category cannot turn on through another merged category");}
 auto*legacyParticles=obs_data_create_from_json(R"({"schema_version":7,"layers":[{"uuid":"ember-source","instance_id":"ember-layer","import_width":640,"import_height":480,"fx_stack":{"attached":true,"group_states":[{"enabled":false},{"enabled":false},{"enabled":false},{"enabled":false},{"enabled":false},{"enabled":false},{"enabled":true}],"effects":[{"id":"FX07.5","enabled":true,"strength":0.6,"parameters":{"count":17,"size":7,"seed":41},"animation":[{"parameter":"count","enabled":true,"keys":[{"time_us":"0","value":8},{"time_us":"2000000","value":20}]}]}]}}]})");
 const auto migratedParticles=readModel(legacyParticles);obs_data_release(legacyParticles);check(migratedParticles.generators.size()==1,"schema7 ember processor migrates into an independent generator");if(migratedParticles.generators.size()==1){const auto&g=migratedParticles.generators[0];check(close(generatorValue(g,"count"),17)&&close(generatorValue(g,"size"),7)&&close(generatorValue(g,"seed"),41),"generator migration preserves count, size and seed in their existing units");check(g.animation.count("count")&&close(generatorValue(generatorAt(g,toTime(1)),"count"),14),"generator migration preserves equivalent numeric animation tracks");}
 StageModel m;m.layers={layer("actor-a"),layer("actor-b")};m.layers[1].instanceNumber=2;m.light.instanceId="spot-a";m.light.present=true;m.light.enabled=true;m.light.type=int(LightType::Spot);m.light.coneLinked=false;m.light.targetEnabled=true;m.light.targetInstanceId="actor-b";m.light.beamEnabled=true;m.light.rotation={10,20,30};m.light.target={15,25,35};m.light.coneX=62;m.light.coneY=24;m.light.coneRotation=-31;m.light.coneSoftness=.36;m.light.beamDensity=.42;m.light.beamSoftness=.63;m.light.beamLength=1450;m.light.beamColor={.2,.3,.8};
 m.layers[0].material.enabled=true;m.layers[0].material.invert=true;m.layers[0].material.strength=2.3;m.layers[0].material.detail=1.7;m.layers[0].material.smoothing=4.2;m.layers[0].material.roughness=.32;m.layers[0].material.specular=1.3;m.layers[0].material.contour=.4;m.layers[0].material.luminance=.8;
 const auto first=addFxInstance(m.layers[0].fx,"FX01.0"),second=addFxInstance(m.layers[0].fx,"FX01.0");check(!first.empty()&&!second.empty()&&first!=second,"stacking one processor creates distinct effect identities");
 if(m.layers[0].fx.effects.size()>=2){auto&a=m.layers[0].fx.effects[0];auto&b=m.layers[0].fx.effects[1];a.values[0]=10;b.values[0]=30;a.animation["radius"]=linear(10,20);b.animation["radius"]=linear(30,70);const auto ah=timelineFxHandle(m,"actor-a",first),bh=timelineFxHandle(m,"actor-a",second);check(ah&&bh&&*ah!=*bh,"repeated processor instances resolve separate timeline handles");if(ah&&bh)check(close(evaluatedValue(m,*ah,"radius",toTime(1)),15)&&close(evaluatedValue(m,*bh,"radius",toTime(1)),50),"same processor instances evaluate independent parameter curves");const auto at=evaluateLayerFx(m,0,toTime(1));check(close(at.effects[0].values[0],15)&&close(at.effects[1].values[0],50),"rendered evaluated stack retains both independent values");}
 m.light.animation["coneX"]=linear(20,80);m.light.animation["beamLength"]=linear(200,1000);m.light.animation["beamColor.r"]=linear(.1,.9);m.light.animation["rx"]=linear(0,90);m.light.animation["targetZ"]=linear(10,110);m.layers[0].animation["material.strength"]=linear(1,3);m.layers[0].animation["material.roughness"]=linear(.2,.8);
 const auto spot=evaluateLight(m,lightHandleBase,toTime(1));check(close(spot.coneX,50)&&close(spot.beamLength,600)&&close(spot.beamColor.x,.5)&&close(spot.rotation.x,45)&&close(spot.target.z,60),"all new spotlight numeric and color tracks reach evaluated light state");check(close(evaluatedValue(m,0,"material.strength",toTime(1)),2)&&close(evaluatedValue(m,0,"material.roughness",toTime(1)),.5)&&close(m.layers[0].material.strength,2.3),"material tracks evaluate without overwriting authored values");
 auto generator=makeGenerator(GeneratorType::Rain);generator.id="rain-a";generator.enabled=true;generator.targetInstanceId="actor-b";generator.side=GeneratorSide::Both;generator.frontRatio=.25;generator.plane.position={13,29,53};generator.values["count"]=100;generator.values["seed"]=17;generator.animation["speed"]=linear(100,300);generator.animation["frontRatio"]=linear(.2,.6);m.generators.push_back(generator);
 check(objectParameter(m,generatorHandleBase,"speed").has_value()&&objectParameter(m,generatorHandleBase,"count")->integer,"generator values are registered on their own timeline object");check(close(evaluatedValue(m,generatorHandleBase,"speed",toTime(1)),200),"generator timeline evaluates native numeric tracks");const auto scene=evaluateSceneAt(m,toTime(1));const auto generated=evaluateGenerator(m.generators[0],toTime(1),scene.surfaces,scene.camera);check(generated.active&&generated.frontCount==40&&generated.backCount==60&&close(generatorValue(generated.state,"speed"),200),"generator renderer receives animated parameters and one shared front/back budget");
 m.widescreenEnabled=true;m.timelinePreview=true;m.timelinePosition=1;m.widescreenProgress=.7;m.widescreenAnimation["widescreenProgress"]=linear(0,1);const auto bars=stageWidescreen(m,nullptr,toTime(1));check(bars.enabled&&!bars.transparent&&close(bars.visibleFraction,(1+double(1920)*9/(21*1080))*.5),"composite black bars use the animated stage progress and opaque mode");
 const auto copy=reopened(m);check(copy.documentError.empty()&&copy.layers.size()==2&&copy.generators.size()==1,"schema8 new objects survive JSON persistence");
 if(copy.layers.size()==2){const auto&mat=copy.layers[0].material;check(mat.enabled&&mat.invert&&close(mat.strength,2.3)&&close(mat.detail,1.7)&&close(mat.smoothing,4.2)&&close(mat.roughness,.32)&&close(mat.specular,1.3)&&close(mat.contour,.4)&&close(mat.luminance,.8),"all automatic material controls persist per layer");const auto&stack=copy.layers[0].fx;check(stack.effects.size()==2&&stack.effects[0].instanceId==first&&stack.effects[1].instanceId==second,"repeated processor identities remain stable after save and reload");if(stack.effects.size()==2)check(close(stack.effects[0].values[0],10)&&close(stack.effects[1].values[0],30)&&close(evaluateLayerFx(copy,0,toTime(1)).effects[1].values[0],50),"independent same-processor bases and animation survive persistence");check(copy.layers[1].material.enabled==false&&copy.layers[1].fx.effects.empty(),"same-source layer instances retain independent material and effect state");}
 const auto&lamp=copy.light;check(lamp.type==2&&lamp.targetEnabled&&lamp.targetInstanceId=="actor-b"&&!lamp.coneLinked&&lamp.beamEnabled&&close(lamp.coneY,24)&&close(lamp.coneRotation,-31)&&close(lamp.coneSoftness,.36)&&close(lamp.beamSoftness,.63)&&close(lamp.beamDensity,.42)&&close(lamp.beamColor.z,.8),"spot type, aim, ellipse, beam controls and target identity persist");check(close(evaluateLight(copy,lightHandleBase,toTime(1)).beamLength,600)&&close(evaluatedValue(copy,0,"material.strength",toTime(1)),2),"saved light and material tracks retain parameter names");
 if(copy.generators.size()==1)check(copy.generators[0].id=="rain-a"&&copy.generators[0].targetInstanceId=="actor-b"&&close(generatorValue(generatorAt(copy.generators[0],toTime(1)),"speed"),200),"generator target identity and animation survive persistence");check(copy.widescreenEnabled&&close(copy.widescreenProgress,.7)&&close(evaluatedValue(copy,widescreenHandle,"widescreenProgress",toTime(1)),.5),"stage black bar base and animation save independently");
 StageModel oldBars;oldBars.compositeAnimation["widescreenProgress"]=linear(0,1);oldBars.compositeAnimation["opacity"]=linear(1,0);
 auto*prior=modelData(oldBars);obs_data_erase(prior,"widescreen_attached");auto restored=readModel(prior);obs_data_release(prior);
 check(restored.hasWidescreen()&&!restored.widescreenEnabled&&restored.widescreenAnimation.count("widescreenProgress")&&!restored.compositeAnimation.count("widescreenProgress"),"legacy disabled bars restore independent keyframes");
 restored.widescreenAnimation["widescreenProgress"].locked=true;check(!removeWidescreen(restored),"locked bars protected");
 restored.widescreenAnimation["widescreenProgress"].locked=false;check(removeWidescreen(restored)&&!restored.hasWidescreen()&&restored.compositeAnimation.count("opacity"),"removing bars leaves composite animation intact");
 const auto before=m.layers[0];std::string error;check(duplicateTimelineLayer(m,before,error),"layer with repeated effects can be duplicated");if(m.layers.size()==3){check(m.layers[2].instanceId!=m.layers[0].instanceId,"duplicated layer receives fresh instance identity");if(m.layers[2].fx.effects.size()==2)check(m.layers[2].fx.effects[0].instanceId!=first&&m.layers[2].fx.effects[1].instanceId!=second,"duplicated effects receive independent stable identities");}
 auto limits=m;limits.layers.resize(1);limits.layers[0].animation.clear();for(const char*id:{"material.strength","material.detail"}){const auto meta=objectParameter(limits,0,id);if(meta){setBaseValue(limits,0,id,meta->maximum);const auto roundtrip=reopened(limits);check(!roundtrip.layers.empty()&&close(baseValue(roundtrip,0,id),meta->maximum),std::string("editable material limit survives persistence: ")+id);}}
 setBaseValue(limits,generatorHandleBase,"count",12.7);setBaseValue(limits,generatorHandleBase,"seed",8.8);check(close(baseValue(limits,generatorHandleBase,"count"),13)&&close(baseValue(limits,generatorHandleBase,"seed"),9),"generator integer base edits use the same rounding as timeline evaluation");
 const auto rotationMeta=objectParameter(m,lightHandleBase,"rx");check(rotationMeta&&close(rotationMeta->sliderMin,-360)&&close(rotationMeta->sliderMax,360),"light rotation sliders map directly to the rotation contract");
 auto*unsafe=modelData(m);obs_data_set_double(unsafe,"beam_color_x",-5);obs_data_set_double(unsafe,"beam_color_y",2);const auto safe=readModel(unsafe);obs_data_release(unsafe);check(close(safe.light.beamColor.x,0)&&close(safe.light.beamColor.y,1),"imported beam colors obey the same normalized channel bounds as lamp colors");
 std::cout<<"v380 integration model: "<<passed<<" PASS, "<<failed<<" FAIL\n";return failed?1:0;
}
