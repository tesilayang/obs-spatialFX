#pragma once
#include "fx_catalog.hpp"
#include <algorithm>
#include <cmath>

namespace spatial {
// These layer-local optical composites run after surface processing. They do
// not provide occluders or lights to the world-space lighting solver.
inline bool isLocalOptic(const FxDefinition& d) {
 return d.id=="FX04.0"||d.id=="FX04.1"||d.id=="FX04.5"||d.id=="FX04.6"||d.id=="FX05.5";
}
struct OpticalPadding { unsigned x,y; bool compressX,compressY; };
inline OpticalPadding opticalPadding(const FxStack& stack,unsigned width,unsigned height) {
 double radius=0,scatterX=0,scatterY=0;
 for(const auto& instance:stack.effects)if(fxEnabled(stack,instance)){const auto&d=*fxDefinition(instance.id);const auto*f=&instance;
  if(d.id=="FX04.0"&&f->values[3]>0)radius+=f->values[1];
  if(d.id=="FX04.1"&&f->values[4]>0)radius+=f->values[0]+2;
  if(d.id=="FX05.5"&&f->values[3]>0)
   radius+=f->values[1]+f->values[2]+f->values[5];
  if(d.id=="FX04.5"&&f->values[5]>0&&f->values[2]>0){
   // The furthest sample is a dilation about the user's light center.
   const auto extent=[&](double center,unsigned pixels){
    return f->values[2]*std::max(std::abs(center),std::abs(1-center))*pixels+24;
   };
   scatterX=std::max(scatterX,extent(f->values[0],width));
   scatterY=std::max(scatterY,extent(f->values[1],height));
  }
  if(d.id=="FX04.6"&&f->values[3]>0){
   const double scale=.4+std::round(f->values[4])*f->values[1];
   const auto extent=[&](unsigned pixels){return std::max(0.,(scale-1)*pixels*.5+scale*(f->values[2]+2));};
   scatterX=std::max(scatterX,extent(width));scatterY=std::max(scatterY,extent(height));
  }
 }
 // Quantized extents limit reallocations while dragging small slider changes.
 const auto quantize=[](double size){return size>0?unsigned(std::ceil((std::min(size,1024.)+2)/32))*32:0u;};
 // Keep full-resolution subject detail. Compress long lens trails in the
 // exterior guard instead of allocating up to six magnified image copies.
 constexpr double lensGuard=256;
 return {quantize(radius+std::min(scatterX,lensGuard)),quantize(radius+std::min(scatterY,lensGuard)),
         scatterX>lensGuard,scatterY>lensGuard};
}
inline int starRayCount(int choice) {
 constexpr int rays[]={2,4,5,6};return rays[std::clamp(choice,0,3)];
}
}
