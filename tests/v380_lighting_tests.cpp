#include "material_normal.hpp"
#include "spotlight.hpp"
#include "light_beam.hpp"
#include <cmath>
#include <iostream>
#include <limits>
using namespace spatial;
int failures=0;
void require(bool ok,const char*name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';++failures;}}
bool close(double a,double b){return std::abs(a-b)<1e-6;}
int main(){
 // A wrong cone axis/elliptical denominator illuminates the wrong world surface.
 const auto frame=spotlightFrame({});
 require(close(spotlightWeight({0,0,100},frame,90,30,.2),1),"spot central axis receives full light");
 require(close(spotlightWeight({0,0,-100},frame,90,30,.2),0),"spot rejects points behind emitter");
 require(spotlightWeight({50,0,100},frame,90,30,.2)>.99,"wide horizontal cone admits side point");
 require(close(spotlightWeight({0,50,100},frame,90,30,.2),0),"narrow vertical cone rejects same radius");
 require(close(spotlightWeight({0,0,0},frame,90,30,0),0),"spot emitter singularity is dark");
 const auto rolled=spotlightFrame({},90);
 require(close(spotlightWeight({50,0,100},rolled,90,30,.2),0),"cone roll rotates ellipse in world space");
 const Vec3 target{100,0,0};const auto aimed=spotlightFrame({},0,&target);
 require(close(spotlightWeight({100,0,0},aimed,30,30,.2),1),"target aiming uses world direction");
 require(close(spotlightWeight({10,0,100},frame,90,90,0),1),"zero softness uses finite hard cone");
 require(std::isfinite(spotlightTangent(std::numeric_limits<double>::quiet_NaN())),"invalid cone angle remains finite");
 // Crossing UV handedness must not replace the authored front with cross(T,B).
 auto n=materialWorldNormal({0,0,1},{-1,0,0},{0,1,0},{0,0,-1});
 require(close(n.z,-1),"flat normal stays front under one-axis mirror");
 n=materialWorldNormal({.6,0,.8},{-2,0,0},{0,3,0},{0,0,-1});
 require(close(n.x,-.6)&&close(n.z,-.8),"normal slope follows mirrored UV with normalized basis");
 const auto slope=materialGradientNormal(2,0,1,1,1);
 require(slope.x<-.7&&slope.z>.7,"height derivative creates unit slope normal");
 require(close(materialLinearLuminance({.25,.25,.25},.5),.21404114048223255),"luminance unpremultiplies before linear decoding");
 require(close(materialLinearLuminance({0,0,0},0),0),"transparent black cannot create unbounded luminance");
 MaterialNormal material;const auto key=materialNormalKey(7,material,200,100,0,0,1,1);
 require(key!=materialNormalKey(8,material,200,100,0,0,1,1),"new source frame invalidates normal cache");
 require(key!=materialNormalKey(7,material,200,100,.1,0,1,1),"crop derivative change invalidates normal cache");
 material.strength=2;require(key!=materialNormalKey(7,material,200,100,0,0,1,1),"material amplitude invalidates normal cache");
 const auto slices=lightBeamSlices({1,2,3},frame,90,60,100,8);
 require(slices.size()==8,"visible beam builds bounded slice budget");
 if(!slices.empty()){require(slices.front().corners[0].z>3&&slices.back().corners[0].z<103,"beam slices stay strictly within finite cone length");require(slices.front().corners[1].x>slices.front().corners[0].x,"beam slices have real elliptical area");}
 require(lightBeamSlices({},frame,90,60,0,8).empty(),"zero length beam generates no geometry");
 if(!failures)std::cout<<"PASS v380 lighting numerical contracts\n";
 return failures?1:0;
}
