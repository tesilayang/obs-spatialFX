#pragma once
#include "core.hpp"
#include <cstdint>
#include <string>
namespace spatial {
struct MaterialNormal {
 bool enabled=false,invert=false;
 double strength=1,detail=1,smoothing=2,roughness=.6,specular=.25,contour=1,luminance=.35;
};
double* materialNormalValue(MaterialNormal&,const std::string&);
Vec3 materialWorldNormal(Vec3 tangentNormal,Vec3 right,Vec3 down,Vec3 front);
Vec3 materialGradientNormal(double dx,double dy,double stepX,double stepY,double amplitude);
double materialLinearLuminance(Vec3 premultiplied,double alpha);
uint64_t materialNormalKey(uint64_t content,const MaterialNormal&,double width,double height,double u0,double v0,double u1,double v1);
}
