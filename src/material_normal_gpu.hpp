#pragma once
#include "material_normal.hpp"
#include <graphics/graphics.h>
#include <array>
namespace spatial {
// Render-thread owned. The caller supplies its already-cached spatial effect.
class MaterialNormalGpu {
 struct Entry {std::string instance;gs_texrender_t*height=nullptr,*normal=nullptr;uint64_t key=0;uint32_t width=0,heightPixels=0;bool valid=false;};
 std::array<Entry,32> entries{};
 uint64_t allocated=0,draws=0,errors=0;
public:
 ~MaterialNormalGpu();
 uint64_t allocations()const{return allocated;}
 uint64_t passes()const{return draws;}
 uint64_t failures()const{return errors;}
 gs_texture_t* process(size_t,const std::string&,gs_texture_t*raw,uint64_t content,const MaterialNormal&,double worldWidth,double worldHeight,double u0,double v0,double u1,double v1,gs_effect_t*);
};
}
