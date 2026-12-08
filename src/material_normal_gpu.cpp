#include "material_normal_gpu.hpp"
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace spatial {
namespace {
void vector(gs_effect_t*e,const char*n,double x,double y,double z,double w){vec4 v;vec4_set(&v,float(x),float(y),float(z),float(w));gs_effect_set_vec4(gs_effect_get_param_by_name(e,n),&v);}
void initializeMissing(gs_effect_t*effect,gs_texture_t*fallback){
 // The first material preprocessing pass runs before the stage lighting pass. OBS
 // requires every shader binding, including inactive dynamic branches, to be set.
 const float zero[16]{};
 for(size_t i=0;i<gs_effect_get_num_params(effect);++i){auto*p=gs_effect_get_param_by_idx(effect,i);if(gs_effect_get_val_size(p))continue;gs_effect_param_info info{};gs_effect_get_param_info(p,&info);size_t bytes=0;
  switch(info.type){case GS_SHADER_PARAM_TEXTURE:gs_effect_set_texture(p,fallback);continue;case GS_SHADER_PARAM_FLOAT:case GS_SHADER_PARAM_INT:case GS_SHADER_PARAM_BOOL:bytes=4;break;case GS_SHADER_PARAM_VEC2:case GS_SHADER_PARAM_INT2:bytes=8;break;case GS_SHADER_PARAM_VEC3:case GS_SHADER_PARAM_INT3:bytes=12;break;case GS_SHADER_PARAM_VEC4:case GS_SHADER_PARAM_INT4:bytes=16;break;case GS_SHADER_PARAM_MATRIX4X4:bytes=64;break;default:break;}if(bytes)gs_effect_set_val(p,zero,bytes);
 }
}
}
MaterialNormalGpu::~MaterialNormalGpu(){for(auto&e:entries){gs_texrender_destroy(e.height);gs_texrender_destroy(e.normal);}}
gs_texture_t* MaterialNormalGpu::process(size_t i,const std::string&id,gs_texture_t*raw,uint64_t content,const MaterialNormal&m,double ww,double wh,double u0,double v0,double u1,double v1,gs_effect_t*effect){
 if(i>=entries.size()||!m.enabled||!raw||!effect||ww<=1e-6||wh<=1e-6||u1<=u0||v1<=v0)return nullptr;
 const auto rw=gs_texture_get_width(raw),rh=gs_texture_get_height(raw);
 auto&e=entries[i];const auto key=materialNormalKey(content^(uint64_t(rw)<<32)^uint64_t(rh),m,ww,wh,u0,v0,u1,v1);
 if(e.valid&&e.instance==id&&e.key==key)return gs_texrender_get_texture(e.normal);
 // A fixed UV sampling lattice keeps relief stable when a live source changes
 // resolution. Small inputs are resampled onto the same cached height field.
 const double ratio=256.0/std::max(rw,rh);const auto w=std::max(1u,uint32_t(rw*ratio)),h=std::max(1u,uint32_t(rh*ratio));
 if(!e.height)e.height=gs_texrender_create(GS_RGBA16F,GS_ZS_NONE);if(!e.normal)e.normal=gs_texrender_create(GS_RGBA16F,GS_ZS_NONE);if(!e.height||!e.normal){++errors;return nullptr;}
 e.valid=false;gs_blend_state_push();gs_enable_blending(false);gs_enable_depth_test(false);gs_projection_push();
 initializeMissing(effect,raw);
 gs_effect_set_texture(gs_effect_get_param_by_name(effect,"caster_image"),raw);
 gs_effect_set_int(gs_effect_get_param_by_name(effect,"world_geometry"),0);vector(effect,"depths",1,1,1,1);
 vector(effect,"material_crop",u0,v0,u1-u0,v1-v0);vector(effect,"material_generate",m.contour,m.luminance*m.detail,m.smoothing,m.invert?-1:1);
 vector(effect,"material_dimensions",ww,wh,.08*std::min(ww*(u1-u0),wh*(v1-v0))*m.strength,0);
 vec2 step;vec2_set(&step,1.0f/w,1.0f/h);gs_effect_set_vec2(gs_effect_get_param_by_name(effect,"normal_texel"),&step);
 bool ok=true;
 for(int pass:{7,20,21,8}){
  auto*target=pass==7||pass==21?e.height:e.normal;auto*input=pass==7?raw:gs_texrender_get_texture(target==e.height?e.normal:e.height);auto*previous=gs_texrender_get_texture(target);const bool resize=!previous||gs_texture_get_width(previous)!=w||gs_texture_get_height(previous)!=h;
  gs_texrender_reset(target);if(!input||!gs_texrender_begin(target,w,h)){++errors;ok=false;break;}if(resize)++allocated;
  gs_ortho(0,float(w),0,float(h),-100,100);gs_effect_set_int(gs_effect_get_param_by_name(effect,"pass_mode"),pass);gs_effect_set_texture(gs_effect_get_param_by_name(effect,"image"),input);gs_effect_set_texture(gs_effect_get_param_by_name(effect,"caster_image"),raw);bool drawn=false;
  while(gs_effect_loop(effect,"Draw")){gs_draw_sprite(input,0,w,h);drawn=true;}gs_texrender_end(target);if(drawn)++draws;else{++errors;ok=false;break;}
 }
 gs_projection_pop();gs_blend_state_pop();if(!ok)return nullptr;e.instance=id;e.key=key;e.width=w;e.heightPixels=h;e.valid=true;return gs_texrender_get_texture(e.normal);
}
}
