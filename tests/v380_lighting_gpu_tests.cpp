#include "material_normal_gpu.hpp"
#include "echo_composite.hpp"
#include <graphics/vec4.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <cstring>
#include <cmath>
#include <vector>
using namespace spatial;
static float half(uint16_t h){const int sign=(h>>15)&1,exponent=(h>>10)&31,mantissa=h&1023;const double v=exponent==0?std::ldexp(double(mantissa),-24):std::ldexp(1.0+double(mantissa)/1024,exponent-15);return float(sign?-v:v);}
int main(int argc,char**argv){
 if(argc<2)return 2;graphics_t*graphics=nullptr;if(gs_create(&graphics,argc>2?argv[2]:"libobs-d3d11.dll",0)!=GS_SUCCESS)return 3;gs_enter_context(graphics);
 std::ifstream file(argv[1],std::ios::binary);std::ostringstream stream;stream<<file.rdbuf();auto code=stream.str();const auto ps=code.find("float4 PSDefault(");if(ps==std::string::npos){std::cerr<<"FAIL missing spatial pixel shader entry\n";return 1;}code.insert(ps,echoCompositeShader());char*error=nullptr;auto*effect=gs_effect_create(code.c_str(),"v380-spatial-probe",&error);if(!effect){std::cerr<<"FAIL shader compilation: "<<(error?error:"")<<'\n';return 1;}
 int failures=0;const auto require=[&](bool ok,const char*name){std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n';if(!ok)++failures;};
 {
  constexpr unsigned size=64;std::vector<uint8_t>pixels(size*size*4);
  for(unsigned y=0;y<size;++y)for(unsigned x=0;x<size;++x){const bool inside=(int(x)-32)*(int(x)-32)+(int(y)-32)*(int(y)-32)<26*26;auto*p=&pixels[(y*size+x)*4];p[0]=p[1]=p[2]=inside?128:0;p[3]=inside?255:0;}
  const uint8_t*data=pixels.data();auto*raw=gs_texture_create(size,size,GS_RGBA,1,&data,0);MaterialNormalGpu cache;MaterialNormal material;material.enabled=true;material.contour=1;material.luminance=0;
  auto*normal=cache.process(0,"circle",raw,1,material,640,640,0,0,1,1,effect);require(normal!=nullptr,"automatic normal preprocessing produces a real GPU texture");require(cache.allocations()==2&&cache.passes()==4&&cache.failures()==0,"normal preprocessing metrics include two real textures and four passes");
  cache.process(0,"circle",raw,1,material,640,640,0,0,1,1,effect);require(cache.allocations()==2&&cache.passes()==4,"unchanged raw pixels and material reuse normal textures without drawing");auto disabled=material;disabled.enabled=false;require(cache.process(0,"circle",raw,2,disabled,640,640,0,0,1,1,effect)==nullptr&&cache.passes()==4,"disabled material stops normal generation and cache activity");auto*stage=gs_stagesurface_create(256,256,GS_RGBA16F);
  const auto read=[&](gs_texture_t*texture,unsigned x,unsigned y){gs_stage_texture(stage,texture);uint8_t*mapped=nullptr;uint32_t stride=0;Vec3 result{};if(gs_stagesurface_map(stage,&mapped,&stride)){uint16_t values[4];std::memcpy(values,mapped+(y*4+2)*stride+(x*4+2)*8,8);result={half(values[0])*2-1,half(values[1])*2-1,half(values[2])*2-1};gs_stagesurface_unmap(stage);}return result;};
  if(normal){gs_stage_texture(stage,normal);uint8_t*mapped=nullptr;uint32_t stride=0;float inside=0,outside=1;if(gs_stagesurface_map(stage,&mapped,&stride)){uint16_t value;std::memcpy(&value,mapped+130*stride+130*8+6,2);inside=half(value);std::memcpy(&value,mapped+130*stride+242*8+6,2);outside=half(value);gs_stagesurface_unmap(stage);}require(inside>.99&&outside<.001,"normal texture preserves raw alpha so generated FX outlines cannot become material");}
  if(normal){const auto center=read(normal,32,32),edge=read(normal,56,32);require(center.z>.95,"symmetric alpha center preserves front normal");require(edge.x>.05&&edge.z>.1,"alpha contour generates outward facing volume");require(std::abs(dot(edge,edge)-1)<.01,"GPU generated tangent normals are unit length");}
  if(normal){const auto low=read(normal,56,32);std::vector<uint8_t>larger(128*128*4);for(unsigned y=0;y<128;++y)for(unsigned x=0;x<128;++x){const bool inside=(int(x)-64)*(int(x)-64)+(int(y)-64)*(int(y)-64)<52*52;auto*p=&larger[(y*128+x)*4];p[0]=p[1]=p[2]=inside?128:0;p[3]=inside?255:0;}const uint8_t*largerData=larger.data();auto*largeRaw=gs_texture_create(128,128,GS_RGBA,1,&largerData,0);auto*largeNormal=cache.process(1,"same-circle-large",largeRaw,1,material,640,640,0,0,1,1,effect);auto*largeStage=gs_stagesurface_create(256,256,GS_RGBA16F);gs_stage_texture(largeStage,largeNormal);uint8_t*mapped=nullptr;uint32_t stride=0;double high=0;if(gs_stagesurface_map(largeStage,&mapped,&stride)){uint16_t value;std::memcpy(&value,mapped+130*stride+226*8,2);high=half(value)*2-1;gs_stagesurface_unmap(largeStage);}std::cout<<"resolution slope comparison low="<<low.x<<" high="<<high<<'\n';require(low.x>.1&&high>.1&&std::abs(low.x-high)<.10,"same-world contour relief remains stable when source resolution doubles");gs_stagesurface_destroy(largeStage);gs_texture_destroy(largeRaw);}
  material.contour=0;material.luminance=1;normal=cache.process(0,"circle",raw,1,material,640,640,0,0,1,1,effect);if(normal){const auto edge=read(normal,56,32);require(std::abs(edge.x)<.01&&edge.z>.99,"transparent black does not become false luminance relief");}
  material.luminance=0;normal=cache.process(0,"circle",raw,1,material,640,640,0,0,1,1,effect);if(normal){const auto edge=read(normal,56,32);require(std::abs(edge.x)<.001&&edge.z>.999,"zero height information falls back to flat normal");}
  gs_stagesurface_destroy(stage);gs_texture_destroy(raw);
 }
 gs_effect_destroy(effect);gs_leave_context();gs_destroy(graphics);return failures?1:0;
}
