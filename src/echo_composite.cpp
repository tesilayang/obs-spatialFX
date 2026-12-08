#include "echo_composite.hpp"
#include <graphics/graphics.h>
#include <graphics/vec3.h>
#include <graphics/vec4.h>
#include <util/bmem.h>
#include <algorithm>
#include <cmath>
#include <limits>
namespace spatial {
EchoPremultiplied echoPrioritySource(EchoPremultiplied e,EchoPremultiplied owner,double distance,int mode){
 if(distance<=1||mode==1)return e;const double alpha=std::clamp(owner.alpha,0.0,1.0);
 e.rgb=multiply(e.rgb,1-alpha);if(mode==0)e.rgb=add(e.rgb,multiply(owner.rgb,e.alpha));return e;
}
EchoPremultiplied echoScreenSubtraction(EchoPremultiplied e,EchoPremultiplied owner,double distance){if(distance<=1)return {};const double a=std::clamp(owner.alpha,0.0,1.0);return {{e.rgb.x*(a-owner.rgb.x),e.rgb.y*(a-owner.rgb.y),e.rgb.z*(a-owner.rgb.z)},0};}
const char*echoCompositeShader(){return R"ECHO(
uniform texture2d echo_between_image;
uniform float4 echo_between_uv;
uniform float echo_between_valid;
float echoBetweenT(float2 uv){if(echo_between_valid<.5)return 1.0;return echo_between_image.Sample(linear_sampler,echo_between_uv.xy+saturate(uv)*echo_between_uv.zw).r;}
float4 echoPrioritySourceGPU(float4 e,float4 owner,float transmittance,float mode){
 if(mode>.5&&mode<1.5)return e;
 owner*=saturate(transmittance);float alpha=saturate(owner.a);
 return float4(e.rgb*(1-alpha)+(mode<.5?e.a*owner.rgb:float3(0,0,0)),e.a);
}
float4 echoScreenSubtractionGPU(float4 e,float4 owner,float transmittance){
 owner*=saturate(transmittance);
 return float4(e.rgb*(saturate(owner.a)-owner.rgb),0);
}
)ECHO";}
namespace {
const char*atlasShader=R"ATLAS(
uniform float4x4 ViewProj;
uniform texture2d blocker_image;
uniform float3 echo_center;
uniform float3 echo_right;
uniform float3 echo_down;
uniform float3 owner_center;
uniform float3 owner_normal;
uniform float3 blocker_center;
uniform float3 blocker_right;
uniform float3 blocker_down;
uniform float3 blocker_normal;
uniform float4 blocker_uv;
uniform float blocker_opacity;
uniform float3 eye;
sampler_state atlas_sampler {Filter=Linear;AddressU=Clamp;AddressV=Clamp;};
struct Vert {float4 pos:POSITION;float2 uv:TEXCOORD0;};
Vert VS(Vert v){v.pos=mul(float4(v.pos.xyz,1),ViewProj);return v;}
float4 PS(Vert v):TARGET {
 float3 local=echo_right*(v.uv.x-.5)+echo_down*(v.uv.y-.5);
 float3 ray=(echo_center-eye)+local;float ownerDen=dot(owner_normal,ray),blockerDen=dot(blocker_normal,ray);
 if(abs(ownerDen)<.000001||abs(blockerDen)<.000001)return float4(1,1,1,1);
 float ownerDelta=dot(owner_normal,(owner_center-echo_center)-local)/ownerDen;
 float3 toBlocker=(blocker_center-echo_center)-local;
 float blockerDelta=dot(blocker_normal,toBlocker)/blockerDen;
 if(blockerDelta<=0||blockerDelta>=ownerDelta)return float4(1,1,1,1);
 float3 hit=ray*blockerDelta-toBlocker;
 float2 uv=float2(dot(hit,blocker_right)/max(dot(blocker_right,blocker_right),.000001),dot(hit,blocker_down)/max(dot(blocker_down,blocker_down),.000001))+.5;
 if(uv.x<0||uv.x>1||uv.y<0||uv.y>1)return float4(1,1,1,1);
 float alpha=blocker_image.Sample(atlas_sampler,blocker_uv.xy+uv*blocker_uv.zw).a*blocker_opacity;
 float t=1-saturate(alpha);return float4(t,t,t,t);
}
technique Draw {pass {vertex_shader=VS(v);pixel_shader=PS(v);}}
)ATLAS";
void three(gs_effect_t*e,const char*n,Vec3 p){if(auto*parameter=gs_effect_get_param_by_name(e,n)){vec3 v;vec3_set(&v,float(p.x),float(p.y),float(p.z));gs_effect_set_vec3(parameter,&v);}}
void four(gs_effect_t*e,const char*n,const std::array<double,4>&p){if(auto*parameter=gs_effect_get_param_by_name(e,n)){vec4 v;vec4_set(&v,float(p[0]),float(p[1]),float(p[2]),float(p[3]));gs_effect_set_vec4(parameter,&v);}}
void scalar(gs_effect_t*e,const char*n,double v){if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_float(p,float(v));}
void texture(gs_effect_t*e,const char*n,gs_texture_t*t){if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_texture(p,t);}
Vec3 right(const EchoCompositeSurface&s){return multiply(rotate({1,0,0},s.plane.rotation),s.width*s.plane.scaleX);}
Vec3 down(const EchoCompositeSurface&s){return multiply(rotate({0,1,0},s.plane.rotation),s.height*s.plane.scaleY);}
struct Bounds {double x0=1e300,y0=1e300,x1=-1e300,y1=-1e300,z0=1e300,z1=-1e300;bool conservative=false;};
Bounds bounds(const EchoCompositeSurface&s,const Camera&camera){Bounds b;for(auto p:corners(s.plane,s.width,s.height)){auto q=inverseRotate(sub(p,camera.position),camera.rotation);b.z0=std::min(b.z0,q.z);b.z1=std::max(b.z1,q.z);if(q.z<=.00001){b.conservative=true;continue;}double x=q.x/q.z,y=q.y/q.z;b.x0=std::min(b.x0,x);b.x1=std::max(b.x1,x);b.y0=std::min(b.y0,y);b.y1=std::max(b.y1,y);}return b;}
bool overlap(const Bounds&a,const Bounds&b){return a.conservative||b.conservative||(a.x0<=b.x1&&a.x1>=b.x0&&a.y0<=b.y1&&a.y1>=b.y0);}
bool finite(Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
bool valid(const EchoCompositeSurface&s){return s.width>0&&s.height>0&&std::isfinite(s.width)&&std::isfinite(s.height)&&std::isfinite(s.plane.scaleX)&&std::isfinite(s.plane.scaleY)&&std::abs(s.plane.scaleX)>1e-10&&std::abs(s.plane.scaleY)>1e-10&&finite(s.plane.position)&&finite(s.plane.rotation)&&std::isfinite(s.opacity)&&std::all_of(s.uv.begin(),s.uv.end(),[](double v){return std::isfinite(v);});}
bool collapsed(const EchoCompositeSurface&s){return s.width>=0&&s.height>=0&&std::isfinite(s.width)&&std::isfinite(s.height)&&std::isfinite(s.plane.scaleX)&&std::isfinite(s.plane.scaleY)&&finite(s.plane.position)&&finite(s.plane.rotation)&&std::isfinite(s.opacity)&&(std::abs(s.width*s.plane.scaleX)<=1e-10||std::abs(s.height*s.plane.scaleY)<=1e-10);}
}
struct EchoComposite::Impl {
 gs_texrender_t*atlas=nullptr;gs_effect_t*effect=nullptr;uint32_t width=0,height=0;EchoCompositeStats counters;
 ~Impl(){gs_texrender_destroy(atlas);gs_effect_destroy(effect);}
};
EchoComposite::EchoComposite():impl(std::make_unique<Impl>()){}
EchoComposite::~EchoComposite()=default;
std::vector<EchoCompositeBinding> EchoComposite::prepare(const std::vector<EchoCompositeRequest>&requests,const std::vector<EchoCompositeSurface>&surfaces,const Camera&camera,uint64_t budget){
 auto&i=*impl;std::vector<EchoCompositeBinding>bindings(requests.size());std::vector<std::vector<size_t>> blockers(requests.size());std::vector<size_t>active;uint32_t tileW=1,tileH=1;
 std::vector<Bounds>surfaceBounds;surfaceBounds.reserve(surfaces.size());for(const auto&s:surfaces)surfaceBounds.push_back(bounds(s,camera));
 for(size_t n=0;n<requests.size();++n){const auto&r=requests[n];auto&binding=bindings[n];binding.id=r.id;
  if(n>=32||!valid(r.echo)||!r.width||!r.height){binding.valid=false;++i.counters.failures;continue;}
  // A collapsed current subject has no visible contribution; old world poses survive.
  // The caller supplies transparent owner pixels for this case.
  if(collapsed(r.owner))continue;
  if(!valid(r.owner)){binding.valid=false;++i.counters.failures;continue;}
  auto e=bounds(r.echo,camera),o=bounds(r.owner,camera);if(o.z1<=e.z0||!overlap(e,o))continue;
  for(size_t b=0;b<surfaces.size();++b){const auto&s=surfaces[b];const auto&bb=surfaceBounds[b];if(s.id==r.owner.id||!s.texture||!valid(s)||s.opacity<=0||!overlap(e,bb)||bb.z0>=std::max(e.z1,o.z1)||bb.z1<=std::min(e.z0,o.z0))continue;blockers[n].push_back(b);}
  binding.blockers=blockers[n].size();if(blockers[n].empty())continue;active.push_back(n);tileW=std::max(tileW,r.width);tileH=std::max(tileH,r.height);
 }
 i.counters.activeTiles=active.size();if(active.empty())return bindings;
 if(tileW>16382||tileH>16382){for(auto n:active)bindings[n].valid=false;++i.counters.failures;return bindings;}
 uint32_t cols=0,targetW=0,targetH=0;uint64_t bestArea=UINT64_MAX;uint32_t bestEdge=UINT32_MAX;
 for(uint32_t c=1;c<=active.size();++c){uint32_t rows=(uint32_t(active.size())+c-1)/c;uint64_t w=uint64_t(tileW+2)*c,h=uint64_t(tileH+2)*rows,area=w*h;if(w>16384||h>16384||area*2>budget)continue;const uint32_t edge=uint32_t(std::max(w,h));if(area<bestArea||(area==bestArea&&edge<bestEdge)){cols=c;targetW=uint32_t(w);targetH=uint32_t(h);bestArea=area;bestEdge=edge;}}
 if(!cols){for(auto n:active)bindings[n].valid=false;++i.counters.failures;return bindings;}
 if(!i.effect){char*error=nullptr;i.effect=gs_effect_create(atlasShader,"spatial-echo-transmittance",&error);bfree(error);}
 if(!i.effect){for(auto n:active)bindings[n].valid=false;++i.counters.failures;return bindings;}
 if(!i.atlas)i.atlas=gs_texrender_create(GS_R16F,GS_ZS_NONE);gs_texrender_reset(i.atlas);
 if(!gs_texrender_begin(i.atlas,targetW,targetH)){for(auto n:active)bindings[n].valid=false;++i.counters.failures;return bindings;}
 if(i.width!=targetW||i.height!=targetH){++i.counters.allocations;i.width=targetW;i.height=targetH;}i.counters.bytes=uint64_t(targetW)*targetH*2;
 gs_blend_state_push();gs_enable_blending(true);gs_blend_function_separate(GS_BLEND_ZERO,GS_BLEND_SRCCOLOR,GS_BLEND_ZERO,GS_BLEND_ONE);gs_matrix_push();gs_projection_push();gs_ortho(0,float(targetW),0,float(targetH),-100,100);vec4 clear;vec4_set(&clear,1,1,1,1);gs_clear(GS_CLEAR_COLOR,&clear,0,0);three(i.effect,"eye",camera.position);
 for(size_t a=0;a<active.size();++a){size_t n=active[a];const auto&r=requests[n];uint32_t x=uint32_t(a%cols)*(tileW+2)+1,y=uint32_t(a/cols)*(tileH+2)+1;
  gs_matrix_identity();gs_matrix_translate3f(float(x),float(y),0);
  for(auto b:blockers[n]){const auto&s=surfaces[b];
   // OBS clears effect cur_val at technique end. Set every required parameter per draw.
   three(i.effect,"eye",camera.position);three(i.effect,"echo_center",r.echo.plane.position);three(i.effect,"echo_right",right(r.echo));three(i.effect,"echo_down",down(r.echo));three(i.effect,"owner_center",r.owner.plane.position);three(i.effect,"owner_normal",rotate({0,0,-1},r.owner.plane.rotation));
   three(i.effect,"blocker_center",s.plane.position);three(i.effect,"blocker_right",right(s));three(i.effect,"blocker_down",down(s));three(i.effect,"blocker_normal",rotate({0,0,-1},s.plane.rotation));four(i.effect,"blocker_uv",{s.uv[0],s.uv[1],s.uv[2]-s.uv[0],s.uv[3]-s.uv[1]});scalar(i.effect,"blocker_opacity",std::clamp(s.opacity,0.0,1.0));texture(i.effect,"blocker_image",s.texture);while(gs_effect_loop(i.effect,"Draw"))gs_draw_sprite(s.texture,0,r.width,r.height);++i.counters.draws;}
  auto&binding=bindings[n];binding.atlasUV={(double(x)+.5)/targetW,(double(y)+.5)/targetH,double(r.width-1)/targetW,double(r.height-1)/targetH};
 }
 gs_projection_pop();gs_matrix_pop();gs_blend_state_pop();gs_texrender_end(i.atlas);++i.counters.passes;for(auto n:active)bindings[n].transmittance=gs_texrender_get_texture(i.atlas);return bindings;
}
EchoCompositeStats EchoComposite::stats()const{return impl->counters;}
void EchoComposite::clear(){auto&i=*impl;gs_texrender_destroy(i.atlas);i.atlas=nullptr;i.width=i.height=0;i.counters.bytes=0;i.counters.activeTiles=0;}
void bindEchoComposite(gs_effect_t*effect,const EchoCompositeBinding&b){texture(effect,"echo_between_image",b.transmittance);four(effect,"echo_between_uv",b.atlasUV);scalar(effect,"echo_between_valid",b.valid&&b.transmittance?1:0);}
}
