#include "scene_evaluator.hpp"
#include "timeline_object.hpp"
#include "presets/presets.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace spatial {
#include "fx_geometry.inc"
namespace {
double at(const StageModel&m,int o,const char*p,TimeUs t,bool motion){double b=baseValue(m,o,p);const auto&a=objectAnimation(m,o);auto i=a.find(p);double v=motion&&i!=a.end()?i->second.value(t,b):b;if(!motion||o==-2)return v;const auto&id=o==-1?std::string("camera"):m.layers[size_t(o)].instanceId;double offset=presets::motionOffset(m,id,p,t);return std::string(p)=="sx"||std::string(p)=="sy"||std::string(p)=="opacity"?v*(1+offset):v+offset;}
Vec3 position(const StageModel&m,int o,TimeUs t,bool motion){auto orbit=o==-1?m.cameraOrbit:m.layers[size_t(o)].orbit;const bool insert=o>=0&&m.layers[size_t(o)].assembly.role==SurfaceRole::Insert&&!m.layers[size_t(o)].assembly.parentInstanceId.empty();if(orbit.enabled&&!insert){Vec3 target{at(m,o,"tx",t,motion),at(m,o,"ty",t,motion),at(m,o,"tz",t,motion)};return add(target,rotate({0,0,-at(m,o,"radius",t,motion)},{at(m,o,"pitch",t,motion),at(m,o,"yaw",t,motion),0}));}return {at(m,o,"x",t,motion),at(m,o,"y",t,motion),at(m,o,"z",t,motion)};}
}
TimeUs contentEnd(const StageModel&m){TimeUs t=0;const bool separate=m.program.cards||(!m.program.clips.empty()&&!m.program.usesLegacyClock());for(const auto&o:timelineObjects(m,TimelineScope::RetainedAnimations))if(!separate||o.handle!=-1)t=std::max(t,lastTime(objectAnimation(m,o.handle)));for(const auto&b:m.motionBlocks)if(b.enabled&&(!separate||!b.camera))t=std::max(t,b.end);for(const auto&g:m.geometries)if(g.enabled)t=std::max(t,g.revealStart+g.revealPeriod);return t;}
Plane effectivePlane(const Layer&l){return l.plane;}
EvaluatedScene evaluateSceneAt(const StageModel&m,TimeUs t,const std::vector<SourceSize>&sizes,bool motion,double fxSeconds,const Camera*liveCamera){
 EvaluatedScene e;e.camera=m.camera;e.camera.position=position(m,-1,t,motion);e.camera.rotation={at(m,-1,"rx",t,motion),at(m,-1,"ry",t,motion),at(m,-1,"rz",t,motion)};e.camera.fov=std::clamp(at(m,-1,"fov",t,motion),10.0,140.0);
 if(m.lookAtTarget)e.camera=lookAt(e.camera,{at(m,-1,"tx",t,motion),at(m,-1,"ty",t,motion),at(m,-1,"tz",t,motion)});if(liveCamera)e.camera=*liveCamera;
 else if(!m.program.cards&&!m.program.usesLegacyClock()&&!m.program.clips.empty())e.camera=shotAt(m,t).camera;
 else if(m.program.cards&&m.program.cue!=1){if(auto*s=m.program.find(m.program.cue))e.camera=evaluateRig(m,s->rig,s->cycle?t%s->cycle:t,false);}
 if(!m.preview)e.camera={};
 std::vector<AssemblyInput> inputs;inputs.reserve(m.layers.size());
 for(size_t i=0;i<m.layers.size();++i){const auto&l=m.layers[i];TimeUs layerTime=t;double layerFxTime=fxSeconds<0?toSeconds(t):fxSeconds;
  const auto temporalFx=evaluateLayerFx(m,i,layerTime,motion);if(const auto*d=fxDefinition("FX14.0"))if(const auto*f=activeFx(temporalFx,*d))if(f->values[1]>.5){const double fps=std::clamp(f->values[0],1.,60.);layerTime=toTime(std::floor(toSeconds(t)*fps+1e-8)/fps);layerFxTime=std::floor(layerFxTime*fps+1e-8)/fps;}
  Plane p=l.plane;p.position=position(m,int(i),layerTime,motion);p.rotation={at(m,int(i),"rx",layerTime,motion),at(m,int(i),"ry",layerTime,motion),at(m,int(i),"rz",layerTime,motion)};p.scaleX=at(m,int(i),"sx",layerTime,motion);p.scaleY=at(m,int(i),"sy",layerTime,motion);double opacity=std::clamp(at(m,int(i),"opacity",layerTime,motion),0.0,1.0);Layer fxLayer=l;fxLayer.fx=evaluateLayerFx(m,i,layerTime,motion);e.layerFx.push_back(fxLayer.fx);fxLayer.plane=p;fxLayer.opacity=opacity;applyFxGeometry(fxLayer,layerFxTime,e.camera);p=fxLayer.plane;opacity=fxLayer.opacity;e.authoring.push_back({p,opacity});
  const double w=i<sizes.size()&&sizes[i].width>0?sizes[i].width:(l.importWidth>0?l.importWidth:1),h=i<sizes.size()&&sizes[i].height>0?sizes[i].height:(l.importHeight>0?l.importHeight:1);
  SourceLayout crop;crop.left=l.cropLeft;crop.right=l.cropRight;crop.top=l.cropTop;crop.bottom=l.cropBottom;crop.width=std::max(1.0,w-crop.left-crop.right);crop.height=std::max(1.0,h-crop.top-crop.bottom);
  if(l.followSourceSize&&l.importWidth>0&&l.importHeight>0){auto ref=sourceLayout(l.importWidth,l.importHeight,l.importTransform);crop=sourceLayout(w,h,l.importTransform);if(std::abs(ref.scaleX)>.000001&&std::abs(ref.scaleY)>.000001){if(l.assembly.parentInstanceId.empty())p.position=add(p.position,rotate({(crop.x-ref.x)/ref.scaleX*p.scaleX,(crop.y-ref.y)/ref.scaleY*p.scaleY,0},p.rotation));p.scaleX*=crop.scaleX/ref.scaleX;p.scaleY*=crop.scaleY/ref.scaleY;}}
  else if(l.boundsType&&l.boundsWidth>0&&l.boundsHeight>0){SourceTransform bounds=l.importTransform;bounds.left=l.cropLeft;bounds.right=l.cropRight;bounds.top=l.cropTop;bounds.bottom=l.cropBottom;bounds.scaleX=bounds.scaleY=1;bounds.boundsType=l.boundsType;bounds.boundsWidth=l.boundsWidth;bounds.boundsHeight=l.boundsHeight;crop=sourceLayout(w,h,bounds);p.scaleX*=crop.scaleX;p.scaleY*=crop.scaleY;}
  AssemblyInput input;input.instanceId=l.instanceId;input.binding=l.assembly;input.plane=p;input.width=crop.width;input.height=crop.height;input.u0=std::clamp(double(crop.left)/w,0.0,1.0);input.v0=std::clamp(double(crop.top)/h,0.0,1.0);input.u1=std::clamp(1-double(crop.right)/w,0.0,1.0);input.v1=std::clamp(1-double(crop.bottom)/h,0.0,1.0);input.cropLeft=crop.left;input.cropRight=crop.right;input.cropTop=crop.top;input.cropBottom=crop.bottom;inputs.push_back(std::move(input));
 }
 e.surfaces=resolveAssembly(inputs,&e.camera);
 for(size_t i=0;i<e.surfaces.size();++i){auto&s=e.surfaces[i];const auto&l=m.layers[i];if(!l.assembly.parentInstanceId.empty()&&l.assembly.role!=SurfaceRole::Insert){const auto&a=e.authoring[i].plane;if(std::abs(a.position.x)+std::abs(a.position.y)+std::abs(a.position.z)+std::abs(a.rotation.x)+std::abs(a.rotation.y)+std::abs(a.rotation.z)>1e-7||std::abs(a.scaleX-1)+std::abs(a.scaleY-1)>1e-7){s.valid=false;s.error="持续接边与位姿或缩放动画冲突，请先解除接边";}}
 }
 for(size_t pass=0;pass<m.layers.size();++pass)for(size_t i=0;i<m.layers.size();++i)if(e.surfaces[i].valid&&!m.layers[i].assembly.parentInstanceId.empty())for(size_t parent=0;parent<m.layers.size();++parent)if(m.layers[parent].instanceId==m.layers[i].assembly.parentInstanceId&&!e.surfaces[parent].valid){e.surfaces[i].valid=false;e.surfaces[i].error=e.surfaces[parent].error;break;}
 for(size_t i=0;i<e.surfaces.size();++i)e.world.push_back({e.surfaces[i].valid?e.surfaces[i].plane:Plane{},e.surfaces[i].valid?e.authoring[i].opacity:0});
 std::vector<Plane>world;world.reserve(e.world.size());for(const auto&w:e.world)world.push_back(w.plane);e.geometries=presets::evaluateGeometry(m,t,world,motion);
 for(auto&g:e.geometries)if(!g.geometry.anchorId.empty())for(size_t i=0;i<m.layers.size();++i)if(m.layers[i].instanceId==g.geometry.anchorId&&!e.surfaces[i].valid)g.active=false;
 auto light=[&](int handle){auto l=evaluateLight(m,handle,t,motion);Vec3 p=l.position;if(!l.bindUuid.empty()||!l.bindInstanceId.empty()){bool found=false;for(size_t i=0;i<m.layers.size();++i)if(lightMatchesLayer(l,m.layers[i])){found=e.surfaces[i].valid;if(found)p=bindPosition(p,e.world[i].plane);break;}if(!found)l.enabled=false;}e.lightStates.push_back(l);e.lights.push_back(p);};light(lightHandleBase);for(size_t i=0;i<m.extraLights.size();++i)light(lightHandleBase-1-int(i));
 e.outputScaleX=at(m,-2,"sx",t,motion);e.outputScaleY=at(m,-2,"sy",t,motion);e.outputOpacity=std::clamp(at(m,-2,"opacity",t,motion),0.0,1.0);return e;
}
Vec3 newLightPosition(const StageModel&m,TimeUs t,const std::vector<SourceSize>&sizes,bool motion,double fxSeconds){
 const auto e=evaluateSceneAt(m,t,sizes,motion,fxSeconds);
 double nearest=std::numeric_limits<double>::infinity(),left=nearest,top=nearest,right=-nearest,bottom=-nearest;
 for(size_t i=0;i<m.layers.size();++i){
  const auto&l=m.layers[i];if(!l.visible||!l.enabled||e.world[i].opacity<=0)continue;
  if(!e.surfaces[i].valid)continue;
  auto quad=e.surfaces[i].corners;bool valid=true;
  for(auto&v:quad){v=inverseRotate(sub(v,e.camera.position),e.camera.rotation);if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||v.z<=10){valid=false;break;}}
  if(!valid)continue; // Match the render pipeline's near-plane rejection.
  for(const auto&v:quad){nearest=std::min(nearest,v.z);left=std::min(left,v.x/v.z);right=std::max(right,v.x/v.z);top=std::min(top,v.y/v.z);bottom=std::max(bottom,v.y/v.z);}
 }
 double depth=500,x=0,y=0;
 if(std::isfinite(nearest)){
  depth=nearest-std::min(std::max(50.0,nearest*.1),(nearest-10)*.5);
  const double halfY=std::tan(e.camera.fov*pi/360),halfX=halfY*double(m.width)/std::max(1u,m.height);
  x=std::clamp((left+right)*.5,-halfX*.8,halfX*.8);y=std::clamp((top+bottom)*.5,-halfY*.8,halfY*.8);
 }
 return add(e.camera.position,rotate({x*depth,y*depth,depth},e.camera.rotation));
}
namespace {
bool spatialParameter(const std::string&p){return p=="x"||p=="y"||p=="z"||p=="rx"||p=="ry"||p=="rz"||p=="sx"||p=="sy"||p=="tx"||p=="ty"||p=="tz"||p=="radius"||p=="pitch"||p=="yaw";}
bool lockedSpatial(const Layer&l){if(l.locked)return true;for(const auto&a:l.animation)if(spatialParameter(a.first)&&a.second.locked&&!a.second.keys().empty())return true;return false;}
void clearSpatialTracks(StageModel&m,size_t index){
 auto&l=m.layers[index];for(auto i=l.animation.begin();i!=l.animation.end();)if(spatialParameter(i->first))i=l.animation.erase(i);else ++i;l.orbit.enabled=false;
 for(auto&b:m.motionBlocks)if(b.targetId==l.instanceId)b.channels.erase(std::remove_if(b.channels.begin(),b.channels.end(),[](const auto&c){return spatialParameter(c.parameter);}),b.channels.end());
 m.motionBlocks.erase(std::remove_if(m.motionBlocks.begin(),m.motionBlocks.end(),[](const auto&b){return b.channels.empty();}),m.motionBlocks.end());
 for(auto&p:m.presetInstances)p.generatedTracks.erase(std::remove_if(p.generatedTracks.begin(),p.generatedTracks.end(),[&](const auto&t){return t.targetId==l.instanceId&&spatialParameter(t.parameter);}),p.generatedTracks.end());
}
void bakePose(StageModel&m,size_t index,const EvaluatedSurface&s,TimeUs t,const Camera&camera){
 auto&l=m.layers[index];l.assembly.parentInstanceId.clear();l.plane=s.plane;l.plane.scaleX=std::copysign(1.0,s.plane.scaleX);l.plane.scaleY=std::copysign(1.0,s.plane.scaleY);l.assembly.worldWidth=s.worldWidth;l.assembly.worldHeight=s.worldHeight;l.followSourceSize=false;l.boundsType=0;
 l.cropLeft=s.cropLeft;l.cropRight=s.cropRight;l.cropTop=s.cropTop;l.cropBottom=s.cropBottom;
 // Keep current FX active without applying the same current-frame transform twice.
 Layer fx;fx.fx=evaluateLayerFx(m,index,t,true);applyFxGeometry(fx,toSeconds(t),m.camera);
 l.plane.position=sub(l.plane.position,fx.plane.position);
 if(l.assembly.facing.enabled&&(l.assembly.facing.pitch||l.assembly.facing.yaw||l.assembly.facing.roll)){
  const auto automatic=solveCameraFacing(s.plane,{}, {},camera,l.assembly.facing,false,s.plane.position,{});
  if(automatic.warning.empty())l.plane.rotation=rotationFromAxes(inverseRotate(rotate({1,0,0},s.plane.rotation),automatic.plane.rotation),inverseRotate(rotate({0,1,0},s.plane.rotation),automatic.plane.rotation),inverseRotate(rotate({0,0,1},s.plane.rotation),automatic.plane.rotation));
  l.plane.rotation.z-=fx.plane.rotation.z;
 }else {const Vec3 undo{0,0,-fx.plane.rotation.z};l.plane.rotation=rotationFromAxes(rotate(rotate({1,0,0},s.plane.rotation),undo),rotate(rotate({0,1,0},s.plane.rotation),undo),rotate(rotate({0,0,1},s.plane.rotation),undo));}
 if(std::abs(fx.plane.scaleX)>1e-8)l.plane.scaleX/=fx.plane.scaleX;if(std::abs(fx.plane.scaleY)>1e-8)l.plane.scaleY/=fx.plane.scaleY;
 l.defaultPlane=l.plane;l.hasDefault=true;
}
std::string invalidSurface(const EvaluatedScene&e,size_t i){if(i>=e.surfaces.size())return "图层不存在";return e.surfaces[i].valid?std::string{}:e.surfaces[i].error;}
}
bool hasSpatialAnimation(const StageModel&m,size_t index){
 if(index>=m.layers.size())return false;const auto&l=m.layers[index];if(l.orbit.enabled)return true;
 for(const auto&a:l.animation)if(spatialParameter(a.first)&&!a.second.keys().empty())return true;
 for(const auto&b:m.motionBlocks)if(b.targetId==l.instanceId)for(const auto&c:b.channels)if(spatialParameter(c.parameter))return true;return false;
}
std::string detachLayer(StageModel&m,size_t index,TimeUs t,const std::vector<SourceSize>&sizes,bool clear){
 if(index>=m.layers.size())return "图层不存在";if(m.layers[index].assembly.parentInstanceId.empty())return {};
 if(lockedSpatial(m.layers[index]))return "图层或受影响空间轨道已锁定";
 if(hasSpatialAnimation(m,index)&&!clear)return "此操作会改变动画坐标空间；请清除受影响的空间轨道或取消";
 const auto e=evaluateSceneAt(m,t,sizes);if(auto error=invalidSurface(e,index);!error.empty())return error;
 StageModel next=m;if(clear)clearSpatialTracks(next,index);bakePose(next,index,e.surfaces[index],t,e.camera);m=std::move(next);return {};
}
std::string detachChildren(StageModel&m,const std::string&parentId,TimeUs t,const std::vector<SourceSize>&sizes,bool clear){
 StageModel next=m;const auto e=evaluateSceneAt(m,t,sizes);
 for(size_t i=0;i<m.layers.size();++i)if(!parentId.empty()&&m.layers[i].assembly.parentInstanceId==parentId){
  if(lockedSpatial(m.layers[i]))return "受影响图层或空间轨道已锁定";
  if(hasSpatialAnimation(m,i)&&!clear)return "受影响插片含空间动画；请清除受影响轨道或取消删除";
  if(auto error=invalidSurface(e,i);!error.empty())return error;if(clear)clearSpatialTracks(next,i);bakePose(next,i,e.surfaces[i],t,e.camera);
 }m=std::move(next);return {};
}
std::string attachLayer(StageModel&m,size_t index,const std::string&parentId,SurfaceRole role,TimeUs t,const std::vector<SourceSize>&sizes,bool clear){
 if(index>=m.layers.size())return "图层不存在";
 if(lockedSpatial(m.layers[index]))return "图层或受影响空间轨道已锁定";
 const auto&old=m.layers[index];const bool changed=old.assembly.parentInstanceId!=parentId||old.assembly.role!=role;
 if(changed&&hasSpatialAnimation(m,index)&&!clear)return "此操作会改变动画坐标空间；请清除受影响的空间轨道或取消";
 StageModel next=m;
 if(parentId.empty()){
  if(auto error=detachLayer(next,index,t,sizes,clear);!error.empty())return error;if(clear&&changed)clearSpatialTracks(next,index);next.layers[index].assembly.role=role;
 }else{
  if(parentId==old.instanceId)return "图层不能绑定自身";
  auto parent=std::find_if(m.layers.begin(),m.layers.end(),[&](const auto&l){return l.instanceId==parentId;});if(parent==m.layers.end())return "装配参考图层不存在";
  const size_t parentIndex=size_t(parent-m.layers.begin());if(role==SurfaceRole::Insert&&parent->assembly.role!=SurfaceRole::Floor)return "插片必须指定底板实例";
  const auto before=evaluateSceneAt(m,t,sizes);if(auto error=invalidSurface(before,index);!error.empty())return error;if(auto error=invalidSurface(before,parentIndex);!error.empty())return error;
  auto&l=next.layers[index];l.assembly.role=role;l.assembly.parentInstanceId=parentId;if(clear&&changed)clearSpatialTracks(next,index);
  if(changed){
   const auto&s=before.surfaces[index];l.followSourceSize=false;l.boundsType=0;l.cropLeft=s.cropLeft;l.cropRight=s.cropRight;l.cropTop=s.cropTop;l.cropBottom=s.cropBottom;l.plane.position={};l.plane.rotation={};l.plane.scaleX=std::copysign(1.0,s.plane.scaleX);l.plane.scaleY=std::copysign(1.0,s.plane.scaleY);
   if(role==SurfaceRole::Insert){
    l.assembly.worldWidth=s.worldWidth;l.assembly.worldHeight=s.worldHeight;
    Layer fx;fx.fx=evaluateLayerFx(next,index,t,true);applyFxGeometry(fx,toSeconds(t),next.camera);if(std::abs(fx.plane.scaleX)>1e-8)l.plane.scaleX/=fx.plane.scaleX;if(std::abs(fx.plane.scaleY)>1e-8)l.plane.scaleY/=fx.plane.scaleY;
    const auto&p=before.surfaces[parentIndex];const auto offset=sub(s.anchor,p.plane.position);l.plane.position={dot(offset,p.right),0,-dot(offset,p.down)};
   }else {l.plane.scaleX=l.plane.scaleY=1;}
  }
  l.defaultPlane=l.plane;l.hasDefault=true;
 }
 const auto after=evaluateSceneAt(next,t,sizes);for(size_t i=0;i<after.surfaces.size();++i)if(auto error=invalidSurface(after,i);!error.empty())return error;
 if(!next.layers[index].assembly.maintainConnection&&!parentId.empty()){
  if(auto error=detachLayer(next,index,t,sizes,clear);!error.empty())return error;
 }
 m=std::move(next);return {};
}
}
