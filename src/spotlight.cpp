#include "spotlight.hpp"
#include <algorithm>
#include <cmath>
namespace spatial {
namespace {Vec3 unit(Vec3 v,Vec3 fallback){const double n=dot(v,v);return std::isfinite(n)&&n>1e-12?multiply(v,1/std::sqrt(n)):fallback;}}
SpotlightFrame spotlightFrame(Vec3 rotation,double coneRotation,const Vec3*direction){
 SpotlightFrame out;out.forward=unit(rotate({0,0,1},rotation),{0,0,1});out.right=unit(rotate({1,0,0},rotation),{1,0,0});out.down=unit(rotate({0,1,0},rotation),{0,1,0});
 if(direction&&dot(*direction,*direction)>1e-12){out.forward=unit(*direction,out.forward);const Vec3 up=std::abs(out.forward.y)<.999?Vec3{0,1,0}:Vec3{0,0,1};out.right=unit(cross(up,out.forward),{1,0,0});out.down=unit(cross(out.forward,out.right),{0,1,0});}
 const double a=(std::isfinite(coneRotation)?coneRotation:0)*pi/180;const auto r=out.right,d=out.down;
 out.right=add(multiply(r,std::cos(a)),multiply(d,std::sin(a)));out.down=add(multiply(d,std::cos(a)),multiply(r,-std::sin(a)));return out;
}
double spotlightTangent(double angle){return std::tan(std::clamp(std::isfinite(angle)?angle:35.0,1.0,178.0)*pi/360);}
double spotlightWeight(Vec3 delta,const SpotlightFrame&frame,double x,double y,double softness){
 const double z=dot(delta,frame.forward);if(!std::isfinite(z)||z<=1e-6)return 0;
 const double u=dot(delta,frame.right)/(z*spotlightTangent(x)),v=dot(delta,frame.down)/(z*spotlightTangent(y));const double rho=std::sqrt(u*u+v*v);
 if(!std::isfinite(rho)||rho>=1)return 0;const double inner=1-std::clamp(std::isfinite(softness)?softness:.25,0.0,1.0);if(rho<=inner||inner>=1)return 1;const double t=(rho-inner)/(1-inner);return 1-t*t*(3-2*t);
}
}
