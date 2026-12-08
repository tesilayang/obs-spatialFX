#include "temporal_echo.hpp"
#include "fx_catalog.hpp"
#include "fx_shader.hpp"
#include "reveal_kernel.hpp"
#include <obs.h>
#include <util/bmem.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <chrono>
#include <fstream>
#include <sstream>
#include <cmath>
#include <iostream>
#include <limits>
#include <set>
using namespace spatial;
static int errors=0,checks=0;
static void check(bool result,const char*message){++checks;if(!result){++errors;std::cerr<<"FAIL: "<<message<<'\n';}}
static bool near(double a,double b){return std::abs(a-b)<1e-8;}
static std::string readText(const std::string&path){std::ifstream input(path,std::ios::binary);std::ostringstream result;result<<input.rdbuf();return result.str();}
static gs_effect_t*compileFx(const std::string&project,const std::string&name,int selector){
 auto common=readText(project+"/data/effects/fx_common.body"),body=readText(project+"/data/effects/"+name+".body"),footer=readText(project+"/data/effects/fx_footer.body");
 if(name=="fx15")body=std::string(revealKernel)+body;
 check(!common.empty()&&!body.empty()&&!footer.empty()&&specializeFxShader(common,body,selector,name=="fx12"),"GPU shader specialization reads current shader assets");
 char*error=nullptr;auto*effect=gs_effect_create((common+"\n"+body+"\n"+footer).c_str(),name.c_str(),&error);check(effect!=nullptr,(name+" actual D3D11 shader compiles").c_str());if(error)std::cerr<<error<<'\n';bfree(error);return effect;
}
static void scalar(gs_effect_t*effect,const char*name,double v){if(auto*p=gs_effect_get_param_by_name(effect,name))gs_effect_set_float(p,float(v));}
static void four(gs_effect_t*effect,const char*name,double a,double b,double c,double d){if(auto*p=gs_effect_get_param_by_name(effect,name)){vec4 value;vec4_set(&value,float(a),float(b),float(c),float(d));gs_effect_set_vec4(p,&value);}}
static void two(gs_effect_t*effect,const char*name,double a,double b){if(auto*p=gs_effect_get_param_by_name(effect,name)){vec2 value;vec2_set(&value,float(a),float(b));gs_effect_set_vec2(p,&value);}}
static void bindTexture(gs_effect_t*effect,const char*name,gs_texture_t*texture){if(auto*p=gs_effect_get_param_by_name(effect,name))gs_effect_set_texture(p,texture);}
static double half(uint16_t bits){int exp=(bits>>10)&31;double magnitude=exp==0?std::ldexp(double(bits&1023),-24):std::ldexp(1+double(bits&1023)/1024,exp-15);return bits&32768?-magnitude:magnitude;}
static std::vector<std::array<double,4>> readPixels(gs_texture_t*texture){
 uint32_t w=gs_texture_get_width(texture),h=gs_texture_get_height(texture);auto*stage=gs_stagesurface_create(w,h,GS_RGBA16F);std::vector<std::array<double,4>> pixels;if(!stage)return pixels;gs_stage_texture(stage,texture);uint8_t*data=nullptr;uint32_t stride=0;
 if(gs_stagesurface_map(stage,&data,&stride)){pixels.resize(size_t(w)*h);for(uint32_t y=0;y<h;++y){auto*row=reinterpret_cast<const uint16_t*>(data+y*stride);for(uint32_t x=0;x<w;++x)for(size_t c=0;c<4;++c)pixels[size_t(y)*w+x][c]=half(row[x*4+c]);}gs_stagesurface_unmap(stage);}gs_stagesurface_destroy(stage);return pixels;
}
static std::vector<std::array<double,4>> renderFx(gs_effect_t*effect,gs_texture_t*source,gs_texture_t*ramp,const std::array<double,12>&parameters,double canvasX=128,double canvasY=128,double strength=1){
 auto*target=gs_texrender_create(GS_RGBA16F,GS_ZS_NONE);std::vector<std::array<double,4>> pixels;if(!gs_texrender_begin(target,128,128)){gs_texrender_destroy(target);return pixels;}
 gs_blend_state_push();gs_blend_function(GS_BLEND_ONE,GS_BLEND_ZERO);gs_matrix_push();gs_matrix_identity();gs_projection_push();gs_ortho(0,128,0,128,-100,100);vec4 clear;vec4_zero(&clear);gs_clear(GS_CLEAR_COLOR,&clear,0,0);
 bindTexture(effect,"image",source);bindTexture(effect,"gradient_texture",ramp);scalar(effect,"gradient_enabled",ramp?1:0);scalar(effect,"strength",strength);four(effect,"content_rect",0,0,1,1);four(effect,"tint",1,1,1,1);four(effect,"tint2",0,0,0,1);two(effect,"pixel_size",1.0/128,1.0/128);two(effect,"canvas_size",canvasX,canvasY);
 for(size_t p=3;p<8;++p)four(effect,("p"+std::to_string(p)).c_str(),0,0,0,0);
 bindTexture(effect,"auxiliary",source);bindTexture(effect,"history_image",source);scalar(effect,"auxiliary_valid",0);scalar(effect,"history_valid",0);scalar(effect,"elapsed",0);
 for(size_t p=0;p<3;++p)four(effect,("p"+std::to_string(p)).c_str(),parameters[p*4],parameters[p*4+1],parameters[p*4+2],parameters[p*4+3]);
 while(gs_effect_loop(effect,"Draw"))gs_draw_sprite(source,0,128,128);
 gs_projection_pop();gs_matrix_pop();gs_blend_state_pop();gs_texrender_end(target);pixels=readPixels(gs_texrender_get_texture(target));gs_texrender_destroy(target);return pixels;
}
static void shaderPixelTests(const std::string&project){
 auto*outline=compileFx(project,"fx06",0),*overlay=compileFx(project,"fx12",9),*transition=compileFx(project,"fx15",0);
 std::vector<float> original(128*128*4);for(size_t i=0;i<128*128;++i){original[i*4]=.1f;original[i*4+1]=.15f;original[i*4+2]=.2f;original[i*4+3]=.5f;}const auto*sourceBytes=reinterpret_cast<const uint8_t*>(original.data());auto*source=gs_texture_create(128,128,GS_RGBA32F,1,&sourceBytes,GS_DYNAMIC);
 Gradient gradient;gradient.stops={{"r",0,{1,0,0},1},{"g",1.0/3,{0,1,0},1},{"b",2.0/3,{0,0,1},1},{"y",1,{1,1,0},1}};auto rampPixels=gradientTexture(gradient);const auto*rampBytes=reinterpret_cast<const uint8_t*>(rampPixels.data());auto*ramp=gs_texture_create(256,1,GS_RGBA32F,1,&rampBytes,GS_DYNAMIC);
 if(overlay){std::array<double,12>params{1,.5,.5,1,1,0,0,1,1,0,1,0};auto pixels=renderFx(overlay,source,ramp,params);
  if(pixels.size()==128*128)for(size_t x:std::array<size_t,4>{0,49,78,127}){const auto&c=pixels[64*128+x];std::cout<<"overlay pixel "<<x<<": "<<c[0]<<","<<c[1]<<","<<c[2]<<","<<c[3]<<'\n';}
  bool fourColors=pixels.size()==128*128;const std::array<size_t,4>xs{0,49,78,127};for(size_t i=0;i<4&&fourColors;++i){const auto&c=pixels[64*128+xs[i]];fourColors=c[3]>.49&&c[3]<.51&&(i==0?c[0]>.45&&c[1]<.1:i==1?c[1]>.45&&c[0]<.15&&c[2]<.15:i==2?c[2]>.45&&c[0]<.15&&c[1]<.15:c[0]>.45&&c[1]>.45&&c[2]<.1);}check(fourColors,"GPU overlay visibly renders all four cached gradient colors and retains source alpha");
  const std::array<std::array<double,3>,4>expected{{{{.5,0,0}},{{.6,.15,.2}},{{.1,0,0}},{{.5,.15,.2}}}};
  for(int mode=0;mode<4;++mode){params[9]=mode;pixels=renderFx(overlay,source,ramp,params);bool matched=pixels.size()==128*128;if(matched){const auto&c=pixels[64*128];for(size_t channel=0;channel<3;++channel)matched=matched&&std::abs(c[channel]-expected[size_t(mode)][channel])<.015;matched=matched&&std::abs(c[3]-.5)<.001;}check(matched,("GPU overlay blend mode "+std::to_string(mode)+" matches premultiplied pixel math").c_str());}
  params[9]=0;params[10]=.5;pixels=renderFx(overlay,source,ramp,params);check(pixels.size()==128*128&&std::abs(pixels[64*128][0]-.3)<.015&&std::abs(pixels[64*128][1]-.075)<.015,"GPU overlay mix amount interpolates with original pixels");
  gradient.stops[0].alpha=0;rampPixels=gradientTexture(gradient);gs_texture_set_image(ramp,reinterpret_cast<const uint8_t*>(rampPixels.data()),256*4*sizeof(float),false);params[10]=1;pixels=renderFx(overlay,source,ramp,params);check(pixels.size()==128*128&&std::abs(pixels[64*128][0]-.1)<.015&&std::abs(pixels[64*128][3]-.5)<.001,"transparent gradient stop fades overlay while preserving source coverage");gradient.stops[0].alpha=1;rampPixels=gradientTexture(gradient);gs_texture_set_image(ramp,reinterpret_cast<const uint8_t*>(rampPixels.data()),256*4*sizeof(float),false);
 }
 if(outline){std::fill(original.begin(),original.end(),0.f);for(size_t y=32;y<96;++y)for(size_t x=32;x<96;++x){size_t i=(y*128+x)*4;original[i]=.2f;original[i+1]=.3f;original[i+2]=.4f;original[i+3]=1;}gs_texture_set_image(source,reinterpret_cast<const uint8_t*>(original.data()),128*4*sizeof(float),false);std::array<double,12>params{0,6,1,.1,1,.5,.5,0,.5,1,1,0};auto pixels=renderFx(outline,source,ramp,params);bool fourColors=pixels.size()==128*128;const std::array<size_t,4>xs{34,53,75,94};for(size_t i=0;i<4&&fourColors;++i){const auto&c=pixels[28*128+xs[i]];fourColors=c[3]>.8&&(i==0?c[0]>.8&&c[1]<.5:i==1?c[1]>.8&&c[0]<.4&&c[2]<.4:i==2?c[2]>.8&&c[0]<.4&&c[1]<.4:c[0]>.8&&c[1]>.8&&c[2]<.5);}check(fourColors,"GPU outside outline renders four gradient colors on transparent border pixels");}
 if(transition){std::fill(original.begin(),original.end(),.5f);gs_texture_set_image(source,reinterpret_cast<const uint8_t*>(original.data()),128*4*sizeof(float),false);std::set<uint64_t>hashes;bool endpoints=true,intermediate=true,reversed=true;
  for(int mode=0;mode<22;++mode){std::array<double,12>params{};params[0]=mode;params[3]=3;params[4]=params[5]=.5;params[7]=.003;params[8]=12;params[9]=8;for(int endpoint=0;endpoint<2;++endpoint){params[1]=endpoint;auto pixels=renderFx(transition,source,nullptr,params,192,128);if(pixels.size()!=128*128){endpoints=false;continue;}for(const auto&c:pixels)endpoints=endpoints&&std::abs(c[3]-endpoint*.5)<.002;}
   params[1]=.5;auto pixels=renderFx(transition,source,nullptr,params,192,128);double sum=0;uint64_t hash=1469598103934665603ull;for(const auto&c:pixels){sum+=c[3];hash=(hash^uint64_t(std::clamp(c[3]*510,0.0,255.0)))*1099511628211ull;}intermediate=intermediate&&sum>100&&sum<128*128*.5-100;hashes.insert(hash);params[2]=1;auto reversePixels=renderFx(transition,source,nullptr,params,192,128);reversed=reversed&&reversePixels.size()==pixels.size();for(size_t i=0;i<pixels.size()&&reversed;++i)reversed=std::abs(pixels[i][3]+reversePixels[i][3]-.5)<.003;
  }check(endpoints,"all 22 manual masks render exact hidden and visible GPU endpoints");check(intermediate,"all 22 manual masks produce partial GPU coverage at midpoint");check(reversed,"all 22 manual masks reverse coverage on actual GPU pixels");check(hashes.size()==22,"all 22 manual mask geometries produce distinct GPU coverage images");
 }
 gs_texture_destroy(source);gs_texture_destroy(ramp);gs_effect_destroy(outline);gs_effect_destroy(overlay);gs_effect_destroy(transition);
}
static bool solidPixel(gs_texture_t*texture,int channel){
 auto*stage=gs_stagesurface_create(gs_texture_get_width(texture),gs_texture_get_height(texture),GS_RGBA16F);if(!stage)return false;
 gs_stage_texture(stage,texture);uint8_t*data=nullptr;uint32_t stride=0;bool matches=false;
 if(gs_stagesurface_map(stage,&data,&stride)){const auto*p=reinterpret_cast<const uint16_t*>(data);matches=p[channel]==0x3c00&&p[3]==0x3c00;for(int c=0;c<3;++c)if(c!=channel&&p[c]!=0)matches=false;gs_stagesurface_unmap(stage);}
 gs_stagesurface_destroy(stage);return matches;
}
static void benchmarkEcho(uint32_t w,uint32_t h,size_t count,size_t objects,bool budgetBoundary=false){
 auto*texture=gs_texture_create(w,h,GS_RGBA,1,nullptr,0);check(texture!=nullptr,"benchmark source texture allocates");if(!texture)return;
 EchoRenderer renderer;FxInstance effect;effect.id="FX01.7";effect.enabled=true;effect.values[0]=1;effect.values[5]=double(count);effect.values[6]=2;effect.values[7]=100;effect.values[8]=1;effect.values[9]=.7;
 EchoCapture capture;capture.texture=texture;capture.sourceId="benchmark";capture.width=w;capture.height=h;capture.effect=&effect;
 auto step=[&](uint64_t frame){renderer.beginFrame(frame,1,true,double(frame)*2/60);for(size_t object=0;object<objects;++object){capture.instanceId="bench"+std::to_string(object);renderer.history(capture);}for(size_t object=0;object<objects;++object){capture.instanceId="bench"+std::to_string(object);renderer.submit(capture);}renderer.endFrame();};
 for(size_t frame=0;frame<count;++frame)step(frame);const auto warm=renderer.stats();
 if(budgetBoundary)check(warm.bytes==echoBudgetBytes&&warm.capacity==16&&warm.budgetDenied>0,"actual GPU cache fills 128MiB and rejects third object's excess reservations");
 auto*timer=gs_timer_create();auto*range=gs_timer_range_create();gs_timer_range_begin(range);gs_timer_begin(timer);const auto started=std::chrono::steady_clock::now();
 constexpr uint64_t frames=120;for(uint64_t frame=count;frame<count+frames;++frame)step(frame);
 gs_timer_end(timer);gs_timer_range_end(range);gs_flush();uint64_t ticks=0,frequency=0;bool disjoint=true;const bool timed=gs_timer_get_data(timer,&ticks)&&gs_timer_range_get_data(range,&disjoint,&frequency)&&!disjoint&&frequency;
 const double wallMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();const auto after=renderer.stats();
 check(after.allocations==warm.allocations&&after.bytes==warm.bytes&&after.bytes<=echoBudgetBytes&&after.failures==0,"120 steady GPU cache frames reuse allocations and remain within memory budget");check(timed,"GPU timestamp interval is valid and nondisjoint");
 const auto copies=after.copies-warm.copies;const uint64_t bytesPerCopy=uint64_t((w+1)/2)*((h+1)/2)*8;
 std::cout<<"ECHO_COMPONENT_BENCH source="<<w<<"x"<<h<<" half_resolution=1 requested_layers="<<count<<" objects="<<objects<<" frames="<<frames<<" simulated_fps=60 spacing_frames=2 elapsed_wall_ms="<<wallMs<<" gpu_ms="<<(timed?double(ticks)*1000/double(frequency):-1)<<" gpu_ms_per_frame="<<(timed?double(ticks)*1000/double(frequency)/frames:-1)<<" copies="<<copies<<" destination_copy_bytes="<<copies*bytesPerCopy<<" resident_bytes="<<after.bytes<<" allocations_delta="<<after.allocations-warm.allocations<<" failures="<<after.failures<<" output_frame_drop_measurement=NOT_RUN\n";
 gs_timer_destroy(timer);gs_timer_range_destroy(range);renderer.clear();check(renderer.stats().bytes==0,"benchmark cache cleanup releases its complete reservation");gs_texture_destroy(texture);
}
static void gpuTests(const std::string&root,const std::string&project){
 check(obs_startup("en-US",nullptr,nullptr),"isolated libobs starts for actual D3D11 test");
#pragma warning(push)
#pragma warning(disable:4996)
 obs_add_data_path((root+"/data/libobs/").c_str());
#pragma warning(pop)
 obs_video_info video{};const std::string graphics=root+"/bin/64bit/libobs-d3d11.dll";video.graphics_module=graphics.c_str();video.fps_num=60;video.fps_den=1;video.base_width=64;video.base_height=64;video.output_width=64;video.output_height=64;video.output_format=VIDEO_FORMAT_RGBA;video.colorspace=VIDEO_CS_709;video.range=VIDEO_RANGE_FULL;video.scale_type=OBS_SCALE_BILINEAR;
 const int reset=obs_reset_video(&video);check(reset==OBS_VIDEO_SUCCESS,"isolated real D3D11 graphics context initializes");if(reset!=OBS_VIDEO_SUCCESS){obs_shutdown();return;}
 obs_enter_graphics();{
 if(!project.empty())shaderPixelTests(project);
 EchoRenderer renderer;FxInstance effect;effect.id="FX01.7";effect.enabled=true;effect.strength=1;effect.values[0]=1;effect.values[5]=3;effect.values[6]=2;effect.values[7]=100;effect.values[8]=1;effect.values[9]=.7;effect.color={1,1,1};
 std::array<uint8_t,8*8*4> pixels{};const uint8_t*initial=pixels.data();auto*texture=gs_texture_create(8,8,GS_RGBA,1,&initial,GS_DYNAMIC);
 check(texture!=nullptr,"real source texture exists");
 EchoCapture capture;capture.instanceId="actor";capture.sourceId="source";capture.texture=texture;capture.width=80;capture.height=40;capture.opacity=.6;capture.uv={.1,.2,.9,.8};capture.effect=&effect;
 for(uint64_t frame=0;frame<3;++frame){for(size_t p=0;p<64;++p){pixels[p*4]=frame==0?255:0;pixels[p*4+1]=frame==1?255:0;pixels[p*4+2]=frame==2?255:0;pixels[p*4+3]=255;}gs_texture_set_image(texture,pixels.data(),32,false);capture.plane.position.x=double(frame)*10;renderer.beginFrame(frame,1,true,double(frame)*2/60,60);renderer.history(capture);check(renderer.submit(capture),"GPU captures actual source pixel snapshot");renderer.endFrame();}
 renderer.beginFrame(3,1,true,6.0/60);auto echoes=renderer.history(capture);
 check(echoes.size()==3&&near(echoes.front().plane.position.x,0)&&near(echoes.back().plane.position.x,20),"history uses actual recorded world poses in oldest-first order");
 check(echoes.size()==3&&solidPixel(echoes[0].texture,0)&&solidPixel(echoes[1].texture,1)&&solidPixel(echoes[2].texture,2),"three GPU copies retain distinct red green blue historical pixels");
 check(echoes.size()==3&&echoes.front().uv==capture.uv&&near(echoes.front().width,80)&&near(echoes.front().opacity,.6*.49),"historical UV dimensions and opacity survive GPU cache");
 check(echoes.size()==3&&gs_texture_get_width(echoes.front().texture)==4&&renderer.stats().bytes==3*4*4*8,"half-resolution RGBA16F bytes match actual texture sizes");
 renderer.submit(capture);renderer.endFrame();const auto allocated=renderer.stats().allocations;
 for(uint64_t frame=4;frame<100;++frame){renderer.beginFrame(frame,1,true,double(frame)*2/60);renderer.history(capture);renderer.submit(capture);renderer.endFrame();}
 check(renderer.stats().allocations==allocated&&allocated==3,"96 subsequent frames reuse three GPU slots without texture allocation");
 renderer.beginFrame(101,2,true,0);check(renderer.history(capture).empty(),"epoch change invalidates history before draw");renderer.submit(capture);renderer.endFrame();check(renderer.stats().allocations==allocated,"epoch reset retains reusable GPU allocation");
 const auto copies=renderer.stats().copies;renderer.beginFrame(102,2,false,.1);renderer.history(capture);check(!renderer.submit(capture)&&renderer.stats().copies==copies,"paused render does not copy or advance history");renderer.endFrame();
 capture.sourceId="replacement";renderer.beginFrame(103,2,true,.2);check(renderer.history(capture).empty(),"source replacement removes incompatible pixel and pose history");renderer.submit(capture);renderer.endFrame();
 auto*resized=gs_texture_create(16,8,GS_RGBA,1,nullptr,0);capture.texture=resized;renderer.beginFrame(105,2,true,.25);check(renderer.history(capture).empty(),"source texture size change clears incompatible history before draw");renderer.submit(capture);renderer.endFrame();renderer.beginFrame(106,2,false,.3);auto resizedHistory=renderer.history(capture);check(resizedHistory.size()==1&&gs_texture_get_width(resizedHistory[0].texture)==8&&gs_texture_get_height(resizedHistory[0].texture)==4&&renderer.stats().bytes==8*4*8,"resized source uses correct half-resolution allocation and byte accounting");renderer.endFrame();
 capture.fullResolution=true;renderer.beginFrame(107,2,true,.35);check(renderer.history(capture).empty(),"switching full-resolution mode clears incompatible cache");renderer.submit(capture);renderer.endFrame();renderer.beginFrame(108,2,false,.4);resizedHistory=renderer.history(capture);check(resizedHistory.size()==1&&gs_texture_get_width(resizedHistory[0].texture)==16&&renderer.stats().bytes==16*8*8,"full-resolution mode retains original source dimensions");renderer.endFrame();capture.texture=texture;capture.fullResolution=false;gs_texture_destroy(resized);
 renderer.beginFrame(104,2,true,.3);renderer.endFrame();check(renderer.stats().bytes==0&&renderer.stats().capacity==0,"removed or disabled objects release cache and budget");
 effect.values[5]=8;
 for(uint64_t frame=0;frame<8;++frame){renderer.beginFrame(frame+200,3,true,double(frame)*2/60);for(int object=0;object<5;++object){capture.instanceId="crowd"+std::to_string(object);renderer.history(capture);}for(int object=0;object<5;++object){capture.instanceId="crowd"+std::to_string(object);renderer.submit(capture);}renderer.endFrame();}
 renderer.beginFrame(209,3,true,16.0/60);size_t visible=0;for(int object=0;object<5;++object){capture.instanceId="crowd"+std::to_string(object);visible+=renderer.history(capture).size();}check(visible==32&&renderer.stats().visible==32,"five objects enforce exactly 32 visible GPU history images");renderer.endFrame();
 effect.values[0]=0;renderer.beginFrame(210,3,false,16.0/60);visible=0;for(int object=0;object<5;++object){capture.instanceId="crowd"+std::to_string(object);visible+=renderer.history(capture).size();}check(visible==0&&renderer.stats().visible==0,"zero-opacity historical layers do not consume visible stage budget");renderer.endFrame();effect.values[0]=1;
 renderer.clear();capture.instanceId="long-trail";effect.values[6]=600;effect.values[7]=400;
 const auto initialCopies=renderer.stats().copies;
 for(unsigned step=0;step<16;++step){
  const double seconds=20.0*step;
  renderer.beginFrame(300+step,4,true,seconds,60);
  capture.plane.position.x=seconds*10;renderer.history(capture);
  check(renderer.submit(capture)==(step%2==0),"600-frame spacing at 400 percent captures exactly once every 40 seconds");
  renderer.endFrame();
 }
 renderer.beginFrame(316,4,true,320,60);capture.plane.position.x=3200;echoes=renderer.history(capture);
 check(echoes.size()==8&&near(echoes.front().ageSeconds,320)&&near(echoes.front().plane.position.x,0)&&near(echoes.back().ageSeconds,40),"maximum trail covers 320 seconds and 3200 world units of actual motion");
 check(renderer.stats().copies-initialCopies==8&&renderer.stats().bytes==8*4*4*8,"tenfold time range retains exactly eight GPU snapshots");
 renderer.submit(capture);renderer.endFrame();
 renderer.beginFrame(317,4,true,320+1.0/60,60);echoes=renderer.history(capture);
 check(echoes.size()==8&&near(echoes.front().plane.position.x,400)&&near(echoes.back().plane.position.x,3200),"all eight captured poses persist between sparse capture ticks");renderer.endFrame();
 gs_texture_destroy(texture);
 }benchmarkEcho(1920,1080,1,1);benchmarkEcho(1920,1080,3,1);benchmarkEcho(1920,1080,8,1);benchmarkEcho(2048,2048,8,3,true);obs_leave_graphics();obs_shutdown();
}
int main(int argc,char**argv){
 auto plan=planEchoStorage(1920,1080,false,8);
 check(plan.width==960&&plan.height==540&&plan.bytesPerSample==4147200&&plan.capacity==8,"half-resolution RGBA16F eight-sample capacity");
 plan=planEchoStorage(1920,1080,true,8);check(plan.bytesPerSample==16588800&&plan.capacity==8,"full-resolution capacity counts all eight channels bytes");
 plan=planEchoStorage(3840,2160,true,8);check(plan.capacity==2&&plan.bytesPerSample*plan.capacity<=echoBudgetBytes,"128MiB global budget lowers UHD capacity");
 plan=planEchoStorage(1919,1079,false,100);check(plan.width==960&&plan.height==540&&plan.capacity==8,"odd source dimensions round half-resolution up and enforce object limit");
 plan=planEchoStorage(1920,1080,false,8,1);check(plan.capacity==0,"budget exhaustion refuses allocation");
 plan=planEchoStorage(0,1080,false,8);check(plan.capacity==0,"invalid source dimensions allocate nothing");
 check(near(echoInterval(2,200,60),4.0/60),"200 percent doubles temporal span");
 check(near(echoInterval(2,50,60),1.0/60),"50 percent halves temporal span");
 check(near(echoInterval(600,400,60),40)&&near(echoInterval(600,400,30),80),"actual maximum interval supports 2400 output frames at multiple frame rates");
 check(std::isfinite(echoInterval(std::numeric_limits<double>::quiet_NaN(),100,0)),"unsafe timing input remains finite");
 auto selected=selectEchoSamples({0,2.0/60,4.0/60,6.0/60},8.0/60,2.0/60,3);
 check(selected==std::vector<int>({3,2,1}),"each history layer selects distinct true prior snapshot nearest requested age");
 selected=selectEchoSamples({1,1.1},1.2,.1,3);check(selected.size()==3&&selected[0]==1&&selected[1]==0&&selected[2]==-1,"insufficient history warms instead of duplicating a texture");
 selected=selectEchoSamples({1,2,3},2,1,2);check(selected.size()==2&&selected[0]==0&&selected[1]==-1,"current and future samples cannot become echoes");
 selected=selectEchoSamples({},1,.1,20);check(selected.size()==8,"selection caps requested count at eight");
 selected=selectEchoSamples({.81,.61,.41,.21},1,.2,4);std::set<int> unique;for(int i:selected)if(i>=0)unique.insert(i);check(unique.size()==4,"jittered sample times retain unique history identity");
 selected=selectEchoSamples({0,1.0/30,2.0/30},.1,4.0/30,3);check(selected.size()==3&&selected[0]==0&&selected[1]==-1&&selected[2]==-1,"increasing history span warms missing old layers instead of assigning newer poses to older layers");
 selected=selectEchoSamples({.91,.73,.51,.31},1,.2,4);bool monotonic=true;double previous=1;for(int index:selected)if(index>=0){double sampleTime=std::array<double,4>{.91,.73,.51,.31}[size_t(index)];monotonic=monotonic&&sampleTime<previous;previous=sampleTime;}check(monotonic,"all selected historical poses stay strictly ordered in time under irregular samples");
 if(argc>2&&std::string(argv[1])=="--gpu")gpuTests(argv[2],argc>3?argv[3]:"");
 std::cout<<checks<<" checks, "<<errors<<" failures\n";return errors?1:0;
}
