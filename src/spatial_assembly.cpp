#include "spatial_assembly.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <unordered_map>
namespace spatial {
namespace {
bool finite(Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
bool validNumber(double x){return std::isfinite(x)&&x>=0&&x<=1e8;}
Vec3 transform(const EvaluatedSurface&s,Vec3 p){return add(add(multiply(s.right,p.x),multiply(s.down,p.y)),multiply(s.normal,p.z));}
Vec3 composedRotation(const EvaluatedSurface&s,Vec3 rotation){return rotationFromAxes(transform(s,rotate({1,0,0},rotation)),transform(s,rotate({0,1,0},rotation)),transform(s,rotate({0,0,1},rotation)));}
void complete(EvaluatedSurface&s,const AssemblyBinding&b){
 s.right=rotate({1,0,0},s.plane.rotation);s.down=rotate({0,1,0},s.plane.rotation);s.normal=rotate({0,0,1},s.plane.rotation);
 s.worldWidth=std::abs(s.width*s.plane.scaleX);s.worldHeight=std::abs(s.height*s.plane.scaleY);
 s.corners=spatial::corners(s.plane,s.width,s.height);
 s.anchor=add(s.plane.position,rotate({(b.anchorU-.5)*s.width*s.plane.scaleX,(b.anchorV-.5)*s.height*s.plane.scaleY,0},s.plane.rotation));
 if(b.coverTexture&&s.worldWidth>0&&s.worldHeight>0){
  const bool panel=!b.parentInstanceId.empty()&&b.role!=SurfaceRole::Insert;
  const double sourceAspect=s.width/s.height,worldAspect=panel?s.worldWidth/s.worldHeight:(b.worldWidth>0?b.worldWidth:s.width)/(b.worldHeight>0?b.worldHeight:s.height);
  if(sourceAspect>worldAspect){const double center=(s.u0+s.u1)*.5,half=(s.u1-s.u0)*.5*worldAspect/sourceAspect;s.u0=center-half;s.u1=center+half;}
  else {const double center=(s.v0+s.v1)*.5,half=(s.v1-s.v0)*.5*sourceAspect/worldAspect;s.v0=center-half;s.v1=center+half;}
 }
}
std::vector<std::string> topology(const std::vector<AssemblyInput>&input){
 std::vector<std::string> errors(input.size());std::unordered_map<std::string,size_t> ids;
 for(size_t i=0;i<input.size();++i)if(!input[i].instanceId.empty()){
  auto inserted=ids.emplace(input[i].instanceId,i);if(!inserted.second){errors[i]="图层实例 ID 重复";errors[inserted.first->second]=errors[i];}
 }
 std::vector<int> visited(input.size());std::function<void(size_t)> visit=[&](size_t i){
  if(visited[i]==2)return;if(visited[i]==1){errors[i]="装配绑定存在循环";return;}visited[i]=1;
  const auto&b=input[i].binding;
  if(!b.parentInstanceId.empty()){
   const auto parent=ids.find(b.parentInstanceId);
   if(parent==ids.end())errors[i]="装配参考图层不存在";
   else if(parent->second==i)errors[i]="图层不能绑定自身";
   else {visit(parent->second);if(!errors[parent->second].empty())errors[i]=errors[parent->second];
    if(b.role==SurfaceRole::Insert&&input[parent->second].binding.role!=SurfaceRole::Floor)errors[i]="插片必须指定底板实例";}
   if(b.role==SurfaceRole::Free||b.role==SurfaceRole::Background)errors[i]="此图层用途不支持父级绑定";
  }
  visited[i]=2;
 };for(size_t i=0;i<input.size();++i)visit(i);return errors;
}
}
std::string validateAssembly(const std::vector<AssemblyInput>&input){for(const auto&s:resolveAssembly(input))if(!s.valid)return s.error;return {};}
std::vector<EvaluatedSurface> resolveAssembly(const std::vector<AssemblyInput>&input,const Camera*camera){
 auto errors=topology(input);std::vector<EvaluatedSurface> result(input.size());std::vector<bool> ready(input.size());std::unordered_map<std::string,size_t> ids;
 for(size_t i=0;i<input.size();++i)if(!input[i].instanceId.empty())ids.emplace(input[i].instanceId,i);
 std::function<void(size_t)> resolve=[&](size_t n){
  if(ready[n])return;ready[n]=true;const auto&i=input[n];const auto&b=i.binding;auto&s=result[n];s.instanceId=i.instanceId;s.plane=i.plane;s.width=i.width;s.height=i.height;s.u0=i.u0;s.v0=i.v0;s.u1=i.u1;s.v1=i.v1;s.cropLeft=i.cropLeft;s.cropRight=i.cropRight;s.cropTop=i.cropTop;s.cropBottom=i.cropBottom;
  s.error=errors[n];
  if(!finite(i.plane.position)||!finite(i.plane.rotation)||!std::isfinite(i.plane.scaleX)||!std::isfinite(i.plane.scaleY)||!validNumber(i.width)||!validNumber(i.height)||i.width<=0||i.height<=0||!validNumber(b.depth)||!validNumber(b.worldWidth)||!validNumber(b.worldHeight)||!std::isfinite(b.anchorU)||!std::isfinite(b.anchorV)||b.anchorU<0||b.anchorU>1||b.anchorV<0||b.anchorV>1||int(b.role)<0||int(b.role)>int(SurfaceRole::Insert))s.error="装配几何包含无效数值";
  if(!std::isfinite(i.u0)||!std::isfinite(i.v0)||!std::isfinite(i.u1)||!std::isfinite(i.v1)||i.u0<0||i.v0<0||i.u1>1||i.v1>1||i.u0>=i.u1||i.v0>=i.v1)s.error="素材裁切区域无效";
  if(b.facing.enabled&&!b.parentInstanceId.empty()&&b.role!=SurfaceRole::Insert)s.error="持续接边面不能自动朝向摄像机，请先解除关系";
  if(!s.error.empty()){s.valid=false;return;}
  if(b.worldWidth>0)s.plane.scaleX=b.worldWidth/i.width*i.plane.scaleX;
  if(b.worldHeight>0)s.plane.scaleY=b.worldHeight/i.height*i.plane.scaleY;
  Vec3 facingFrame{},targetAnchor{};bool anchored=false;
  if(!b.parentInstanceId.empty()){
   const size_t parent=ids.at(b.parentInstanceId);resolve(parent);const auto&p=result[parent];if(!p.valid){s.valid=false;s.error=p.error;return;}
   if(b.role==SurfaceRole::Insert){
    EvaluatedSurface frame;frame.right=p.right;frame.down=p.normal;frame.normal=multiply(p.down,-1);
    s.contact=add(p.plane.position,transform(frame,{i.plane.position.x,0,i.plane.position.z}));
    targetAnchor=add(s.contact,multiply(frame.down,i.plane.position.y));anchored=true;
    facingFrame=rotationFromAxes(frame.right,frame.down,frame.normal);
    s.plane.rotation=composedRotation(frame,i.plane.rotation);
    s.plane.position=sub(targetAnchor,rotate({(b.anchorU-.5)*i.width*s.plane.scaleX,(b.anchorV-.5)*i.height*s.plane.scaleY,0},s.plane.rotation));
   }else{
    const double signedW=p.width*p.plane.scaleX,signedH=p.height*p.plane.scaleY;
    const double depth=b.depth>0?b.depth:((b.role==SurfaceRole::Floor||b.role==SurfaceRole::Ceiling)?p.worldWidth*i.height/i.width:p.worldHeight*i.width/i.height);
    Vec3 offset{},rotation{};
    if(b.role==SurfaceRole::Floor){offset={0,signedH*.5,-depth*.5};rotation={-90,0,0};s.plane.scaleX=signedW/i.width;s.plane.scaleY=depth/i.height;}
    if(b.role==SurfaceRole::Ceiling){offset={0,-signedH*.5,-depth*.5};rotation={90,0,0};s.plane.scaleX=signedW/i.width;s.plane.scaleY=depth/i.height;}
    if(b.role==SurfaceRole::LeftWall){offset={-signedW*.5,0,-depth*.5};rotation={0,-90,0};s.plane.scaleX=depth/i.width;s.plane.scaleY=signedH/i.height;}
    if(b.role==SurfaceRole::RightWall){offset={signedW*.5,0,-depth*.5};rotation={0,90,0};s.plane.scaleX=depth/i.width;s.plane.scaleY=signedH/i.height;}
    s.plane.position=add(p.plane.position,transform(p,offset));s.plane.rotation=composedRotation(p,rotation);
   }
  }
  if(camera&&b.facing.enabled){const auto result=solveCameraFacing(s.plane,i.plane.rotation,facingFrame,*camera,b.facing,anchored,anchored?targetAnchor:s.plane.position,{(b.anchorU-.5)*i.width*s.plane.scaleX,(b.anchorV-.5)*i.height*s.plane.scaleY,0});s.plane=result.plane;s.warning=result.warning;}
  complete(s,b);if(b.role!=SurfaceRole::Insert||b.parentInstanceId.empty())s.contact=s.anchor;
 };for(size_t n=0;n<input.size();++n)resolve(n);return result;
}
}
