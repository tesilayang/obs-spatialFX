#include "material_normal.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace spatial {
namespace {
Vec3 unit(Vec3 p,Vec3 fallback){const double n=dot(p,p);return std::isfinite(n)&&n>1e-12?multiply(p,1/std::sqrt(n)):fallback;}
}
double* materialNormalValue(MaterialNormal&m,const std::string&id){
 const std::pair<const char*,double*> fields[]={{"material.strength",&m.strength},{"material.detail",&m.detail},{"material.smoothing",&m.smoothing},{"material.roughness",&m.roughness},{"material.specular",&m.specular},{"material.contour",&m.contour},{"material.luminance",&m.luminance}};
 for(const auto&f:fields)if(id==f.first)return f.second;return nullptr;
}
Vec3 materialWorldNormal(Vec3 n,Vec3 right,Vec3 down,Vec3 front){
 front=unit(front,{0,0,-1});
 if(dot(right,right)<1e-12||dot(down,down)<1e-12)return front;
 return unit(add(add(multiply(unit(right,{1,0,0}),n.x),multiply(unit(down,{0,1,0}),n.y)),multiply(front,n.z)),front);
}
Vec3 materialGradientNormal(double dx,double dy,double stepX,double stepY,double amplitude){
 if(!std::isfinite(amplitude)||stepX<=0||stepY<=0)return {0,0,1};
 return unit({-dx*amplitude/(2*stepX),-dy*amplitude/(2*stepY),1},{0,0,1});
}
double materialLinearLuminance(Vec3 rgb,double a){
 if(!std::isfinite(a)||a<1e-5)return 0;
 const auto linear=[&](double v){v=std::clamp(v/a,0.0,1.0);return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};
 return .2126*linear(rgb.x)+.7152*linear(rgb.y)+.0722*linear(rgb.z);
}
uint64_t materialNormalKey(uint64_t content,const MaterialNormal&m,double w,double h,double u0,double v0,double u1,double v1){
 uint64_t key=content^1469598103934665603ULL;
 for(double v:{m.strength,m.detail,m.smoothing,m.contour,m.luminance,double(m.invert),w,h,u0,v0,u1,v1}){uint64_t bits=0;std::memcpy(&bits,&v,sizeof(v));key=(key^bits)*1099511628211ULL;}
 return key;
}
}
