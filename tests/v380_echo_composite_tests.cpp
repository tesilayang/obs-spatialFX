#include "echo_composite.hpp"
#include <obs.h>
#include <graphics/vec4.h>
#include <util/bmem.h>
#include <chrono>
#include <cmath>
#include <iostream>
using namespace spatial;
static int errors=0,checks=0;
static void check(bool result,const char*message){++checks;if(!result){++errors;std::cerr<<"FAIL: "<<message<<'\n';}}
static bool near(double a,double b){return std::abs(a-b)<1e-6;}
static EchoPremultiplied over(EchoPremultiplied s,EchoPremultiplied d){return {{s.rgb.x+d.rgb.x*(1-s.alpha),s.rgb.y+d.rgb.y*(1-s.alpha),s.rgb.z+d.rgb.z*(1-s.alpha)},s.alpha+d.alpha*(1-s.alpha)};}
static gs_texture_t*solid(EchoPremultiplied c){std::array<float,4>pixel{float(c.rgb.x),float(c.rgb.y),float(c.rgb.z),float(c.alpha)};const auto*data=reinterpret_cast<const uint8_t*>(pixel.data());return gs_texture_create(1,1,GS_RGBA32F,1,&data,0);}
static double half(uint16_t bits){int exp=(bits>>10)&31;return ((bits&32768)?-1:1)*(exp==0?std::ldexp(double(bits&1023),-24):std::ldexp(1+double(bits&1023)/1024,exp-15));}
static EchoPremultiplied readPixel(gs_texture_t*texture,uint32_t x,uint32_t y){EchoPremultiplied c;const auto format=gs_texture_get_color_format(texture);auto*stage=gs_stagesurface_create(gs_texture_get_width(texture),gs_texture_get_height(texture),format);gs_stage_texture(stage,texture);uint8_t*data=nullptr;uint32_t stride=0;if(gs_stagesurface_map(stage,&data,&stride)){const auto*p=reinterpret_cast<uint16_t*>(data+y*stride)+(format==GS_R16F?x:x*4);c.rgb.x=half(p[0]);if(format==GS_RGBA16F){c.rgb.y=half(p[1]);c.rgb.z=half(p[2]);c.alpha=half(p[3]);}gs_stagesurface_unmap(stage);}gs_stagesurface_destroy(stage);return c;}
static void scalar(gs_effect_t*e,const char*n,double v){if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_float(p,float(v));}
static void texture(gs_effect_t*e,const char*n,gs_texture_t*t){if(auto*p=gs_effect_get_param_by_name(e,n))gs_effect_set_texture(p,t);}
static EchoPremultiplied drawComposite(gs_effect_t*effect,gs_texture_t*old,gs_texture_t*owner,EchoPremultiplied destination,const EchoCompositeBinding&binding,double ownerDistance,int mode,bool ownerAfter=false){
 auto*target=gs_texrender_create(GS_RGBA16F,GS_ZS_NONE);gs_texrender_begin(target,32,32);gs_matrix_push();gs_matrix_identity();gs_projection_push();gs_ortho(0,32,0,32,-100,100);gs_blend_state_push();gs_enable_blending(true);vec4 clear;vec4_set(&clear,float(destination.rgb.x),float(destination.rgb.y),float(destination.rgb.z),float(destination.alpha));gs_clear(GS_CLEAR_COLOR,&clear,0,0);
 auto configure=[&](double subtraction,double after){texture(effect,"image",old);texture(effect,"owner_image",owner);bindEchoComposite(effect,binding);scalar(effect,"owner_distance",ownerDistance);scalar(effect,"mode",mode);scalar(effect,"subtraction",subtraction);scalar(effect,"owner_after",after);};configure(0,0);
 gs_blend_function_separate(GS_BLEND_ONE,mode==2?GS_BLEND_ONE:mode==1?GS_BLEND_INVSRCCOLOR:GS_BLEND_INVSRCALPHA,GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);while(gs_effect_loop(effect,"Draw"))gs_draw_sprite(old,0,32,32);
 if(mode==1){configure(1,0);gs_blend_function(GS_BLEND_ONE,GS_BLEND_ONE);gs_blend_op(GS_BLEND_OP_REVERSE_SUBTRACT);while(gs_effect_loop(effect,"Draw"))gs_draw_sprite(old,0,32,32);gs_blend_op(GS_BLEND_OP_ADD);}
 if(ownerAfter){configure(0,1);gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);while(gs_effect_loop(effect,"Draw"))gs_draw_sprite(old,0,32,32);}
 gs_blend_state_pop();gs_projection_pop();gs_matrix_pop();gs_texrender_end(target);auto result=readPixel(gs_texrender_get_texture(target),16,16);gs_texrender_destroy(target);return result;
}
static void benchmarkAtlas(size_t count,gs_texture_t*texture){
 EchoComposite composite;Camera camera;camera.position={0,0,-10};EchoCompositeRequest request;request.echo.width=request.echo.height=request.owner.width=request.owner.height=4;request.echo.plane.position.z=-2;request.owner.id="owner";request.width=960;request.height=540;std::vector<EchoCompositeRequest>requests(count,request);for(size_t n=0;n<count;++n)requests[n].id="history"+std::to_string(n);
 EchoCompositeSurface obstacle;obstacle.id="middle";obstacle.texture=texture;obstacle.width=obstacle.height=4;obstacle.plane.position.z=-1;composite.prepare(requests,{obstacle},camera);const auto before=composite.stats();
 auto*timer=gs_timer_create();auto*range=gs_timer_range_create();gs_timer_range_begin(range);gs_timer_begin(timer);const auto start=std::chrono::steady_clock::now();constexpr size_t frames=120;bool valid=true;for(size_t frame=0;frame<frames;++frame){auto bindings=composite.prepare(requests,{obstacle},camera);for(const auto&binding:bindings)valid=valid&&binding.valid;}
 gs_timer_end(timer);gs_timer_range_end(range);gs_flush();uint64_t ticks=0,frequency=0;bool disjoint=true;const bool timed=gs_timer_get_data(timer,&ticks)&&gs_timer_range_get_data(range,&disjoint,&frequency)&&!disjoint&&frequency;const auto after=composite.stats();
 check(valid&&after.allocations==before.allocations&&after.passes-before.passes==frames&&after.failures==0,"120 atlas frames retain one pass per frame and reuse texture allocation");check(timed,"atlas GPU timestamp sample is nondisjoint");
 std::cout<<"ECHO_ATLAS_COMPONENT_BENCH history_resolution=960x540 histories="<<count<<" blockers_per_history=1 frames="<<frames<<" atlas_bytes="<<after.bytes<<" draw_count="<<after.draws-before.draws<<" allocation_delta="<<after.allocations-before.allocations<<" wall_ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" gpu_ms_per_frame="<<(timed?double(ticks)*1000/double(frequency)/frames:-1)<<" output_frame_drop_measurement=NOT_RUN\n";
 gs_timer_destroy(timer);gs_timer_range_destroy(range);
}
static void gpuTests(const std::string&root){
 check(obs_startup("en-US",nullptr,nullptr),"isolated libobs starts");
#pragma warning(push)
#pragma warning(disable:4996)
 obs_add_data_path((root+"/data/libobs/").c_str());
#pragma warning(pop)
 const std::string graphics=root+"/bin/64bit/libobs-d3d11.dll";obs_video_info video{};video.graphics_module=graphics.c_str();video.fps_num=60;video.fps_den=1;video.base_width=video.base_height=video.output_width=video.output_height=64;video.output_format=VIDEO_FORMAT_RGBA;video.colorspace=VIDEO_CS_709;video.range=VIDEO_RANGE_FULL;video.scale_type=OBS_SCALE_BILINEAR;const int reset=obs_reset_video(&video);check(reset==OBS_VIDEO_SUCCESS,"actual D3D11 context initializes");if(reset!=OBS_VIDEO_SUCCESS){obs_shutdown();return;}
 obs_enter_graphics();{
 const std::string prefix=R"GPU(uniform float4x4 ViewProj;uniform texture2d image;uniform texture2d owner_image;uniform float owner_distance;uniform float mode;uniform float subtraction;uniform float owner_after;sampler_state linear_sampler{Filter=Linear;AddressU=Clamp;AddressV=Clamp;};struct V{float4 pos:POSITION;float2 uv:TEXCOORD0;};V VS(V v){v.pos=mul(float4(v.pos.xyz,1),ViewProj);return v;}
)GPU";
 const std::string suffix=R"GPU(float4 PS(V v):TARGET{float4 e=image.Sample(linear_sampler,v.uv),owner=owner_image.Sample(linear_sampler,v.uv);if(owner_after>.5)return owner;if(owner_distance<=1)owner=float4(0,0,0,0);float t=echoBetweenT(v.uv);if(subtraction>.5)return echoScreenSubtractionGPU(e,owner,t);return echoPrioritySourceGPU(e,owner,t,mode);}technique Draw{pass{vertex_shader=VS(v);pixel_shader=PS(v);}})GPU";
 char*error=nullptr;auto*effect=gs_effect_create((prefix+echoCompositeShader()+suffix).c_str(),"echo-composite-gpu-tests",&error);check(effect!=nullptr,"actual D3D11 compiles exported composition shader helpers");if(error)std::cerr<<error<<'\n';bfree(error);
 auto*old=solid({{0,0,1},1}),*owner=solid({{.5,0,0},.5}),*blocker=solid({{0,.5,0},.5}),*opaque=solid({{0,1,0},1});
 if(effect){EchoCompositeBinding none;auto pixel=drawComposite(effect,old,owner,{{.5,0,0},.5},none,1.25,0);check(std::abs(pixel.rgb.x-.5)<.002&&std::abs(pixel.rgb.z-.5)<.002&&std::abs(pixel.alpha-1)<.002,"GPU closer echo preserves exact half-transparent owner priority and total alpha");pixel=drawComposite(effect,old,owner,{},none,.8,0,true);check(std::abs(pixel.rgb.x-.5)<.002&&std::abs(pixel.rgb.z-.5)<.002&&std::abs(pixel.alpha-1)<.002,"GPU farther echo uses ordinary owner-over-echo without alpha loss");
  Camera camera;camera.position={0,0,-10};EchoCompositeRequest request;request.id="echo";request.echo.id="history";request.echo.plane.position.z=-2;request.echo.width=request.echo.height=4;request.owner.id="owner";request.owner.width=request.owner.height=4;request.width=request.height=32;
  EchoCompositeSurface obstacle;obstacle.id="middle";obstacle.texture=blocker;obstacle.plane.position.z=-1;obstacle.width=obstacle.height=4;
  EchoComposite composite;auto bindings=composite.prepare({request},{obstacle},camera);check(bindings.size()==1&&bindings[0].valid&&bindings[0].transmittance&&composite.stats().passes==1,"intervening surface creates one real R16F atlas pass");
  if(bindings[0].transmittance){auto*atlas=bindings[0].transmittance;uint32_t x=uint32_t((bindings[0].atlasUV[0]+bindings[0].atlasUV[2]*.5)*gs_texture_get_width(atlas)),y=uint32_t((bindings[0].atlasUV[1]+bindings[0].atlasUV[3]*.5)*gs_texture_get_height(atlas));check(std::abs(readPixel(atlas,x,y).rgb.x-.5)<.002,"GPU ray intersection records the middle surface alpha transmittance");pixel=drawComposite(effect,old,owner,{{.25,.5,0},.75},bindings[0],1.25,0);check(std::abs(pixel.rgb.x-.25)<.002&&std::abs(pixel.rgb.z-.75)<.002&&std::abs(pixel.alpha-1)<.002,"GPU intervening translucent object suppresses only hidden owner contribution");}
  const auto allocations=composite.stats().allocations;bindings=composite.prepare({request},{obstacle},camera);check(composite.stats().allocations==allocations,"unchanged transmittance atlas reuses GPU texture allocation");
  obstacle.texture=opaque;bindings=composite.prepare({request},{obstacle},camera);pixel=drawComposite(effect,old,owner,{{0,1,0},1},bindings[0],1.25,0);check(pixel.rgb.x<.002&&std::abs(pixel.rgb.z-1)<.002,"GPU opaque middle object prevents impossible owner restoration through occlusion");
  obstacle.texture=blocker;EchoCompositeSurface second=obstacle;second.id="second";second.plane.position.z=-.5;bindings=composite.prepare({request},{obstacle,second},camera);pixel=drawComposite(effect,old,owner,{{.125,.75,0},.875},bindings[0],1.25,0);check(std::abs(pixel.rgb.x-.125)<.002&&std::abs(pixel.rgb.z-.875)<.002,"GPU multiple middle surfaces multiply transmittance inside the same atlas pass");
  obstacle.plane.position.z=-3;bindings=composite.prepare({request},{obstacle},camera);check(!bindings[0].transmittance&&bindings[0].blockers==0,"foreground real surface needs no owner correction atlas and remains normal world occluder");
  obstacle.plane.position.z=1;bindings=composite.prepare({request},{obstacle},camera);check(!bindings[0].transmittance,"surface behind owner does not attenuate owner restoration");
  obstacle.plane.position.z=-1;obstacle.id="owner";bindings=composite.prepare({request},{obstacle},camera);check(!bindings[0].transmittance,"owner is excluded from intervening blocker product");
  obstacle.id="middle";bindings=composite.prepare({request},{obstacle},camera,1);check(!bindings[0].valid,"insufficient atlas budget reports failure rather than using incorrect no-occlusion result");
  auto collapsed=request;collapsed.owner.plane.scaleX=0;bindings=composite.prepare({collapsed},{obstacle},camera);check(bindings[0].valid&&!bindings[0].transmittance,"zero-area current owner leaves historical world pose drawable without correction");
  auto*screenOld=solid({{.2,.3,.4},.5}),*screenOwner=solid({{.1,.2,.3},.5});const std::array<Vec3,3>expected{{{.3,.45,.6},{.36,.49,.62},{.4,.55,.7}}};for(int mode=0;mode<3;++mode){pixel=drawComposite(effect,screenOld,screenOwner,{{.3,.4,.5},1},none,1.25,mode);check(std::abs(pixel.rgb.x-expected[size_t(mode)].x)<.003&&std::abs(pixel.rgb.y-expected[size_t(mode)].y)<.003&&std::abs(pixel.rgb.z-expected[size_t(mode)].z)<.003&&std::abs(pixel.alpha-1)<.002,("GPU owner-priority blend "+std::to_string(mode)+" matches exact premultiplied composition").c_str());}gs_texture_destroy(screenOld);gs_texture_destroy(screenOwner);
  std::vector<EchoCompositeRequest>many(32,request);for(size_t n=0;n<many.size();++n)many[n].id="echo"+std::to_string(n);const auto passes=composite.stats().passes;bindings=composite.prepare(many,{obstacle},camera);bool all=true;for(const auto&b:bindings)all=all&&b.valid&&b.transmittance;check(all&&composite.stats().passes==passes+1&&composite.stats().activeTiles==32,"32 historical planes share one atlas render pass with bounded tile count");composite.clear();check(composite.stats().bytes==0,"atlas cleanup releases its reported memory");
 }
 benchmarkAtlas(1,blocker);benchmarkAtlas(3,blocker);benchmarkAtlas(8,blocker);benchmarkAtlas(32,blocker);
 gs_texture_destroy(old);gs_texture_destroy(owner);gs_texture_destroy(blocker);gs_texture_destroy(opaque);gs_effect_destroy(effect);
 }obs_leave_graphics();obs_shutdown();
}
int main(int argc,char**argv){
 EchoPremultiplied current{{.5,0,0},.5},old{{0,0,1},1};
 auto adjusted=echoPrioritySource(old,current,2);auto result=over(adjusted,current);
 check(near(result.rgb.x,.5)&&near(result.rgb.z,.5)&&near(result.alpha,1),"closer old echo preserves half-transparent current owner above itself");
 adjusted=echoPrioritySource(old,current,1.000001);result=over(adjusted,current);
 check(near(result.rgb.x,.5)&&near(result.rgb.z,.5),"a small positive depth gap preserves the same live owner priority");
 adjusted=echoPrioritySource(old,current,.5);result=over(current,adjusted);
 check(near(result.rgb.x,.5)&&near(result.rgb.z,.5)&&near(result.alpha,1),"farther old echo uses normal composition without double alpha attenuation");
 EchoPremultiplied middle{{0,.5,0},.5};auto destination=over(middle,current);EchoPremultiplied ownerVisible{{.25,0,0},.25};adjusted=echoPrioritySource(old,ownerVisible,2);result=over(adjusted,destination);
 check(near(result.rgb.x,.25)&&near(result.rgb.y,0)&&near(result.rgb.z,.75)&&near(result.alpha,1),"intervening half-transparent real surface attenuates owner before restoration");
 adjusted=echoPrioritySource(old,{},2);result=over(adjusted,{{0,1,0},1});check(near(result.rgb.z,1)&&near(result.rgb.x,0),"opaque intervening real surface prevents hidden owner from being restored through it");
 adjusted=echoPrioritySource(old,current,2,2);check(near(adjusted.rgb.z,.5)&&near(adjusted.alpha,1),"additive echo attenuates its RGB under the visible owner");
 auto subtract=echoScreenSubtraction({{.2,.3,.4},.5},{{.1,.2,.3},.5},2);
 check(near(subtract.rgb.x,.08)&&near(subtract.rgb.y,.09)&&near(subtract.rgb.z,.08)&&near(subtract.alpha,0),"screen subtraction preserves separate original screen destination coefficient");
 if(argc>2&&std::string(argv[1])=="--gpu")gpuTests(argv[2]);
 std::cout<<checks<<" checks, "<<errors<<" failures\n";return errors?1:0;
}
