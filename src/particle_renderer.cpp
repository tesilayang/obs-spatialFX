#include "particle_renderer.hpp"
#include <obs-module.h>
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <graphics/vec4.h>
#include <util/bmem.h>
#include <array>
#include <map>
#include <set>
namespace spatial {
namespace {
// Original analytic implementation. No image, emitter source, readback or compute API.
constexpr const char*code=R"EFFECT(
uniform float4x4 ViewProj;
uniform int kind;
uniform float seconds;
uniform float seed;
uniform float2 extent;
uniform float2 texture_extent;
uniform float4 motion; // speed, wind, sway, tumble
uniform float4 shape; // size, length, softness, depth size variation
uniform float4 behavior; // spin, twinkle, lifetime, gravity
uniform float2 breath; // size modulation depth, period in seconds
uniform float4 field; // detail, brightness, turbulence/density/wave, opacity
uniform float3 color_a;
uniform float3 color_b;
struct VertIn {float4 pos:POSITION;float2 uv:TEXCOORD0;};
struct VertOut {float4 pos:POSITION;float2 uv:TEXCOORD0;float4 data:TEXCOORD1;};
float hash(float n){return frac(sin(n*127.1+seed*.0137)*43758.5453);}
float noise(float2 p){float2 cell=floor(p);float2 f=frac(p);f=f*f*(3.0-2.0*f);float n=cell.x+cell.y*57.0;return lerp(lerp(hash(n),hash(n+1.0),f.x),lerp(hash(n+57.0),hash(n+58.0),f.x),f.y);}
float fbm(float2 p){float v=0.0;float w=.5;for(int n=0;n<5;n++){v+=noise(p)*w;p=float2(p.x*1.6+p.y*1.2,-p.x*1.2+p.y*1.6)+7.3;w*=.5;}return v;}
VertOut VSMain(VertIn v){
 VertOut o;o.uv=v.uv;o.data=float4(0,1,1,0);
 if(kind>=7 && kind<=9){o.pos=mul(float4(v.uv*texture_extent,0,1),ViewProj);return o;}
 float id=v.pos.z;float r=hash(id*4.0+1.0);float r2=hash(id*4.0+2.0);float phase=hash(id*4.0+3.0);float depth=hash(id*4.0+4.0);
 float size=shape.x*lerp(1.0-depth*shape.w,1.0,r);float2 center=float2(frac(r+seconds*motion.y/extent.x),frac(r2+seconds*motion.x/extent.y));
 float angle=behavior.x*seconds+phase*6.2831853;float2 dimensions=float2(size,size);float alpha=1.0;
 if(kind==0){dimensions=float2(size,shape.y);angle=-atan2(motion.y,max(.001,motion.x));}
 if(kind==1){center.x=frac(center.x+sin(seconds*.7+phase*6.2831853)*motion.z/extent.x);angle=0;}
 if(kind==2||kind==3){center.x=frac(center.x+sin(seconds*.9+phase*6.2831853)*motion.z/extent.x);dimensions.x*=.18+.82*abs(cos(seconds*motion.w+phase*6.2831853));}
 if(kind==2)dimensions.y*=1.35;
 if(kind==3)dimensions.y=shape.y;
 if(kind==4 || kind>=10){
  // Sample heading and speed once per particle and seed. Evaluate analytically
  // in plane units so a rectangular emitter does not skew the headings.
  float heading=6.2831853*hash(id*4.0+191.0);
  float2 direction=float2(cos(heading),sin(heading));
  float rate=motion.x*(.30+1.40*hash(id*4.0+373.0));
  float2 velocity=rate*direction+float2(motion.y,0);
  float2 lateral=float2(-direction.y,direction.x);
  float wobble=sin(seconds*.38+phase*6.2831853)-sin(phase*6.2831853);
  center=frac(float2(r,r2)+(seconds*velocity+motion.z*wobble*lateral)/extent);
 }
 if(kind==4)alpha=lerp(1.0,.3+.7*pow(.5+.5*sin(seconds+phase*6.2831853),2.0),behavior.y);
 if(kind==5){center.y=frac(r2-seconds*motion.x/extent.y);center.x=frac(center.x+sin(seconds*2.0+phase*6.2831853)*motion.z/extent.x);dimensions.y*=2.0;alpha=(.3+.7*(1.0-center.y))*lerp(1.0,.4+.6*sin(seconds*4.0+phase*6.2831853)*sin(seconds*4.0+phase*6.2831853),behavior.y);}
 if(kind==6){
  float group=floor(id/32.0);float cycle=seconds/max(.2,behavior.z)+hash(group+101.0);float age=frac(cycle)*behavior.z;
  float direction=hash(id+300.0)*6.2831853;float speed=motion.x*(.4+.6*r);float2 velocity=float2(cos(direction),sin(direction))*speed;
  float2 burst=float2(.2+.6*hash(group+floor(cycle)*13.0+201.0),.2+.4*hash(group+floor(cycle)*17.0+202.0));
  center=burst+float2(velocity.x*age+motion.y*age,velocity.y*age+.5*behavior.w*age*age)/extent;
  alpha=pow(saturate(1.0-age/behavior.z),1.6)*smoothstep(0.0,.03,age);dimensions.y=max(size,speed*.08);angle=-atan2(velocity.x,velocity.y+behavior.w*age);
 }
 if(kind>=10){
  float phaseAngle=phase*6.2831853;
  float pulse=.5+.5*cos(seconds*(1.15+1.6*depth)+phaseAngle);
  // A log-scale spread gives many fine accents and a few large foreground lights.
  // At zero spread every sprite has exactly the requested base diameter.
  dimensions=shape.xx*exp2(sqrt(shape.w)*(5.2*depth-3.1));
  float safeRadius=dimensions.x*.5;
  if(kind==10 || kind==12){
   safeRadius*=1.414214*(1.0+.70*breath.x);
   float cycle=6.2831853*seconds/max(.25,breath.y)+phaseAngle;
   dimensions*=1.0+.70*breath.x*sin(cycle);
  }
  // Fade where the deterministic motion wraps, before a new particle enters.
  float2 boundary=min(center,1.0-center);
  alpha=smoothstep(0.0,.07,min(boundary.x,boundary.y));
  // Use the largest footprint over the cycle so breathing never shifts the center.
  float2 margin=min(float2(.49,.49),safeRadius/extent);
  center=margin+center*(1.0-2.0*margin);
  if(kind==10){
   float flash=pulse*pulse*pulse;
   alpha*=lerp(1.0,.08+.92*flash,behavior.y);
   angle=(phase-.5)*.24+seconds*behavior.x;
  }else if(kind==11){
   alpha*=lerp(1.0,.56+.44*pulse,behavior.y);
   angle=0;
  }else{
   alpha*=lerp(1.0,.54+.46*pulse,behavior.y);
   angle=(phase-.5)*.38+sin(phaseAngle+seconds*abs(behavior.x))*clamp(behavior.x,-1.0,1.0);
  }
 }
 float2 q=(v.uv-.5)*dimensions;float c=cos(angle),s=sin(angle);float2 rotated=float2(q.x*c-q.y*s,q.x*s+q.y*c);
 center=(center*extent+rotated)/extent;
 o.pos=mul(float4(center*texture_extent,0,1),ViewProj);o.data=float4(r,alpha,.65+.35*depth,phase);return o;
}
float4 PSMain(VertOut v):TARGET{
 float2 uv=v.uv;float2 q=(uv-.5)*2.0;float alpha=1.0;float3 color=color_a;
 if(kind>=10){
  float soft=shape.z;float radial=length(q);
  if(kind==10){
   float2 a=abs(q);
   float axisWidth=.060+.065*soft;
   float2 tapers=saturate(1.0-a);tapers*=tapers;
   float2 rays=tapers*exp2(-a.yx/max(float2(.008,.008),axisWidth*tapers));
   float core=exp2(-43.0*radial*radial);
   float halo=exp2(-(11.0-4.0*soft)*radial*radial);
   alpha=saturate(max(rays.x,rays.y)+.26*halo+.45*core);
   color=lerp(color_a,color_b,saturate(.90*core+.28*max(rays.x,rays.y)));
  }else if(kind==11){
   float disk=1.0-smoothstep(lerp(.69,.27,soft),.92,radial);
   alpha=.44*disk+.075*(1.0-smoothstep(0.0,1.0,radial));
   color=lerp(color_a,color_b,v.data.x);
  }else{
   // Algebraic heart: convert the implicit contour to a local stroke width.
   float2 p=float2(q.x*1.52,-q.y*1.51-.085);
   float ax=max(abs(p.x),.008);
   float x23=pow(ax,.6666667);
   float implicitHeart=dot(p,p)-1.0-x23*p.y;
   float2 grad=float2(2.0*p.x-.6666667*sign(p.x)*x23/ax*p.y,2.0*p.y-x23);
   float distanceToTube=abs(implicitHeart)/max(.55,length(grad));
   float tube=exp2(-distanceToTube*distanceToTube*340.0);
   float core=exp2(-distanceToTube*distanceToTube*1050.0);
   float halo=exp2(-distanceToTube*distanceToTube/(.012+.033*soft));
   alpha=saturate(.46*halo+.72*tube+.35*core);
   float3 litTube=lerp(color_a,color_b,.68*tube);
   color=lerp(litTube,float3(1,1,1),.98*core);
  }
  alpha*=v.data.y*field.w*(1.0-smoothstep(.90,1.0,max(abs(q.x),abs(q.y))));
  return float4(color*alpha,alpha);
 }
 if(kind<7){
  float soft=max(.015,shape.z);float d=length(q)-1.0;
  if(kind==0)d=max(abs(q.x),abs(q.y))-1.0;
  if(kind==2){float taper=max(.25,.78-.28*q.y);d=length(float2(q.x/taper,q.y))-.98;float notch=length(float2(q.x,(q.y+.9)*1.8))-.14;d=max(d,-notch);}
  if(kind==3){float bend=sin(q.y*3.14159265+seconds*motion.w+v.data.w*6.2831853)*min(.55,motion.z*.008);d=max(abs(q.x-bend)-.65,abs(q.y)-.98);}
  if(kind==5||kind==6)d=length(float2(q.x,q.y*.9))-1.0;
  alpha=(1.0-smoothstep(-soft,0.0,d))*v.data.y*field.w;
  color=lerp(color_a,color_b,v.data.x);
  if(kind==2)color*=.7+.3*sqrt(saturate(1.0-q.x*q.x));
  if(kind==3){float hue=frac(v.data.x*6.0);float3 rainbow=saturate(abs(frac(hue+float3(0,.6666667,.3333333))*6.0-3.0)-1.0);color=lerp(color,rainbow,.65)*(.6+.4*cos(q.y*2.5)*cos(q.y*2.5));}
  if(kind==5||kind==6)color=lerp(color,color_b,saturate(1.0-length(q)))*1.35;
  return float4(color*alpha,alpha);
 }
 float t=seconds*motion.x*.01;float detail=field.x;float brightness=field.y;
 if(kind==7){
  float rise=1.0-uv.y;
  float x=(uv.x-.5)*2.0-clamp(motion.y/max(motion.x,25.0),-1.6,1.6)*rise*.28;
  float flow=noise(float2(rise*3.0-t*.81,3.8+t*.19))-.5;
  float bend=field.z*flow*(.12+.43*rise);
  float2 p=float2((x+bend)*detail*.88,rise*detail*.82-t);
  float curl=noise(p*.75+float2(2.7,-t*.18))-.5;
  float heatNoise=fbm(p+float2(curl*field.z*1.25,0));
  float contour=x+bend+curl*field.z*.19;
  // Rounded ember bed with a more turbulent, cooler upper plume.
  float bed=1.0-length(float2(contour*1.95,(rise-.26)*4.0));
  float plume=.86-rise-contour*contour*(1.65+.6*rise);
  plume+=(heatNoise-.5)*(.24+.78*rise)*field.z;
  float tongue=.5+.5*sin(contour*11.0+curl*4.2+bend*3.0);
  plume-=rise*(.08+.22*tongue)*min(field.z,1.25);
  // Two shorter tongues move at different rates and join the same rounded fuel bed.
  float left=abs(contour+.36+.14*sin(rise*9.0-t*1.7))/.24;
  float right=abs(contour-.34-.12*sin(rise*8.0-t*1.2))/.22;
  float lobes=max(.59+.14*sin(t*.91)-rise-left*left,.65+.12*cos(t*1.31)-rise-right*right);
  float density=max(max(bed*.64,plume),lobes);
  float foot=rise-.035-.20*contour*contour;
  float envelope=smoothstep(-.03,.095,foot)*(1.0-smoothstep(.85,1.0,abs(uv.x*2.0-1.0)))
                *(1.0-smoothstep(.91,1.0,rise));
  float outer=smoothstep(-.15,.12,density);
  float core=saturate((density-.03)*1.20+max(bed,0.0)*.32+(heatNoise-.5)*.24);
  alpha=envelope*field.w*outer*(.42+.58*smoothstep(-.01,.50,density));
  color=lerp(color_a,color_b,smoothstep(.14,.92,core))*brightness*(.64+.46*core);
 }else if(kind==8){
  float2 p=uv*float2(extent.x/max(extent.y,1.0),1.0)*detail;
  p.x+=t*.08+seconds*motion.y/extent.x;
  float n=fbm(p+float2(fbm(p*.5+t*.04),0));float cloud=smoothstep(.64-field.z*.23,.8-field.z*.23,n);
  float lighting=saturate(.6+(n-fbm(p+float2(.03,-.05)))*5.0);
  alpha=cloud*field.w;color=lerp(color_a,color_b,lighting)*brightness;
 }else {
  float y=uv.y;float perspective=1.0/(.12+y*.88);float2 p=float2((uv.x-.5)*perspective*3.0+seconds*motion.y/extent.x,perspective*1.3)*detail;
  float n=fbm(p+float2(t*.13,-t*.2));float waves=sin(p.x*1.5+p.y*2.8-t*2.1+(n-.5)*field.z*5.0)*.5+.5;
  float ridge=pow(saturate(waves),12.0)*field.z;float foam=smoothstep(.69,.85,n+ridge*.25);
  color=lerp(color_a,color_b,saturate(.15+.45*n+.35*waves))*brightness;
  color+=color_b*(foam*.6+ridge*.45)*brightness;alpha=field.w;
 }
 return float4(color*alpha,alpha);
}
technique Draw {pass {vertex_shader=VSMain(v);pixel_shader=PSMain(v);}}
)EFFECT";
void scalar(gs_effect_t*e,const char*n,double x){if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_float(p,float(x));}
void two(gs_effect_t*e,const char*n,double x,double y){vec2 v;vec2_set(&v,float(x),float(y));if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_vec2(p,&v);}
void three(gs_effect_t*e,const char*n,Vec3 x){vec3 v;vec3_set(&v,float(x.x),float(x.y),float(x.z));if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_vec3(p,&v);}
void four(gs_effect_t*e,const char*n,double x,double y,double z,double w){vec4 v;vec4_set(&v,float(x),float(y),float(z),float(w));if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_vec4(p,&v);}
struct EmitterSurfaces {std::array<gs_texrender_t*,2>texture{};std::array<uint32_t,2>residentWidth{},residentHeight{};uint32_t width=0,height=0;~EmitterSurfaces(){for(auto*p:texture)gs_texrender_destroy(p);}};
}
struct ParticleRenderer::Impl {
 gs_effect_t*effect=nullptr;gs_vertbuffer_t*vertices=nullptr;bool attempted=false;
 std::map<std::string,std::unique_ptr<EmitterSurfaces>>emitters;
 uint64_t allocated=0,draws=0,errors=0,bytes=0;
 ~Impl(){emitters.clear();gs_vertexbuffer_destroy(vertices);gs_effect_destroy(effect);}
 bool resources(){if(attempted)return effect&&vertices;attempted=true;char*error=nullptr;effect=gs_effect_create(code,"spatial-v380-procedural",&error);
  if(!effect){++errors;blog(LOG_ERROR,"[SpatialFX 3.8] generator shader failed: %s",error?error:"");}bfree(error);if(!effect)return false;
  auto*data=gs_vbdata_create();data->num=512*6;data->points=static_cast<vec3*>(bzalloc(data->num*sizeof(vec3)));data->num_tex=1;data->tvarray=static_cast<gs_tvertarray*>(bzalloc(sizeof(gs_tvertarray)));data->tvarray[0].width=2;data->tvarray[0].array=bzalloc(data->num*sizeof(vec2));auto*uv=static_cast<vec2*>(data->tvarray[0].array);
  constexpr std::array<int,6>corners={0,1,2,2,1,3};for(size_t i=0;i<512;++i)for(size_t j=0;j<6;++j){const auto c=corners[j];vec3_set(&data->points[i*6+j],0,0,float(i));vec2_set(&uv[i*6+j],float(c%2),float(c/2));}
  vertices=gs_vertexbuffer_create(data,0);if(!vertices){++errors;return false;}allocated+=2;return true;
 }
 void uniforms(const EvaluatedGenerator&e,uint32_t w,uint32_t h){const auto&g=e.state;auto value=[&](const char*key){return generatorValue(g,key);};
  gs_effect_set_int(gs_effect_get_param_by_name(effect,"kind"),int(g.type));scalar(effect,"seconds",e.seconds);scalar(effect,"seed",value("seed"));two(effect,"extent",g.width,g.height);two(effect,"texture_extent",w,h);
  four(effect,"motion",value("speed"),value("wind"),value("sway"),value("tumble"));four(effect,"shape",value("size"),value("length"),value("softness"),value("depthScale"));four(effect,"behavior",value("spin"),value("twinkle"),value("lifetime"),value("gravity"));
  two(effect,"breath",value("breathAmount"),value("breathPeriod"));
  const double fieldValue=g.type==GeneratorType::Fire?value("turbulence"):g.type==GeneratorType::Cloud?value("density"):value("wave");
  four(effect,"field",value("detail"),value("brightness"),fieldValue,g.opacity);three(effect,"color_a",g.color);three(effect,"color_b",g.color2);
 }
};
ParticleRenderer::ParticleRenderer():impl(std::make_unique<Impl>()){}ParticleRenderer::~ParticleRenderer()=default;
uint64_t ParticleRenderer::allocations()const{return impl->allocated;}uint64_t ParticleRenderer::passes()const{return impl->draws;}uint64_t ParticleRenderer::failures()const{return impl->errors;}uint64_t ParticleRenderer::textureBytes()const{return impl->bytes;}
std::vector<GeneratorDrawable>ParticleRenderer::render(const std::vector<Generator>&generators,const std::array<double,16>& ownerOpacity,TimeUs time,const std::vector<EvaluatedSurface>&surfaces,const Camera&camera,bool animation){auto&s=*impl;std::vector<GeneratorDrawable>out;std::set<std::string>active;
 for(size_t i=0;i<std::min(ownerOpacity.size(),generators.size());++i){
  if(ownerOpacity[i]<=0)continue;
  auto e=evaluateGenerator(generators[i],time,surfaces,camera,animation);if(!e.active||!active.insert(e.state.id).second)continue;if(!s.resources())break;
  e.state.opacity*=ownerOpacity[i];
  const auto&g=e.state;auto&ptr=s.emitters[g.id];if(!ptr)ptr=std::make_unique<EmitterSurfaces>();auto&cache=*ptr;
  const double scale=std::min(1.0,1024.0/std::max(g.width,g.height));const uint32_t w=std::max(1u,uint32_t(std::ceil(g.width*scale))),h=std::max(1u,uint32_t(std::ceil(g.height*scale)));
  cache.width=w;cache.height=h;s.uniforms(e,w,h);
  for(size_t side=0;side<2;++side){uint32_t count=side==0?e.frontCount:e.backCount;if(!count){gs_texrender_destroy(cache.texture[side]);cache.texture[side]=nullptr;cache.residentWidth[side]=cache.residentHeight[side]=0;continue;}
   auto*&target=cache.texture[side];if(!target)target=gs_texrender_create(GS_RGBA,GS_ZS_NONE);if(!target){++s.errors;continue;}
   gs_texrender_reset(target);if(!gs_texrender_begin(target,w,h)){++s.errors;continue;}
   if(cache.residentWidth[side]!=w||cache.residentHeight[side]!=h){++s.allocated;cache.residentWidth[side]=w;cache.residentHeight[side]=h;}
   vec4 clear;vec4_zero(&clear);gs_clear(GS_CLEAR_COLOR,&clear,0,0);gs_ortho(0,float(w),0,float(h),-100,100);gs_enable_depth_test(false);gs_set_cull_mode(GS_NEITHER);gs_load_vertexbuffer(s.vertices);gs_load_indexbuffer(nullptr);
   gs_blend_state_push();gs_enable_blending(true);gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
   while(gs_effect_loop(s.effect,"Draw"))gs_draw(GS_TRIS,side==0?0:e.frontCount*6,count*6);
   gs_blend_state_pop();gs_texrender_end(target);++s.draws;
   GeneratorDrawable d;d.generatorId=g.id;d.plane=e.plane;d.plane.position=add(d.plane.position,multiply(e.cameraFront,side==0?2.0:-2.0));d.width=g.width;d.height=g.height;d.texture=gs_texrender_get_texture(target);d.front=side==0;if(d.texture)out.push_back(std::move(d));
  }
 }
 for(auto it=s.emitters.begin();it!=s.emitters.end();)if(!active.count(it->first))it=s.emitters.erase(it);else++it;
 s.bytes=0;for(const auto&entry:s.emitters)for(auto*texture:entry.second->texture)if(texture)s.bytes+=uint64_t(entry.second->width)*entry.second->height*4;
 return out;
}
}
