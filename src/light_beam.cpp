#include "light_beam.hpp"
#include <algorithm>
#include <cmath>
namespace spatial {
std::vector<LightBeamSlice> lightBeamSlices(Vec3 origin,const SpotlightFrame&f,double ax,double ay,double length,unsigned count){
 std::vector<LightBeamSlice> out;if(!std::isfinite(length)||length<=0||!count)return out;count=std::min(count,12u);out.reserve(count);
 const double tx=spotlightTangent(ax),ty=spotlightTangent(ay);
 for(unsigned i=0;i<count;++i){
  // Cross sections cover axial views; longitudinal sheets cover views along a cone's side.
  Vec3 center,right,down;
  if(i<count/2){const double z=length*(i+.5)/(count/2);center=add(origin,multiply(f.forward,z));right=multiply(f.right,2*z*tx);down=multiply(f.down,2*z*ty);}
  else {const double a=pi*(i-count/2)/std::max(1u,count-count/2);center=add(origin,multiply(f.forward,length*.5));right=add(multiply(f.right,2*length*tx*std::cos(a)),multiply(f.down,2*length*ty*std::sin(a)));down=multiply(f.forward,length*.998);}
  LightBeamSlice slice;slice.weight=1.0/count;
  slice.corners={sub(sub(center,multiply(right,.5)),multiply(down,.5)),add(sub(center,multiply(down,.5)),multiply(right,.5)),add(sub(center,multiply(right,.5)),multiply(down,.5)),add(add(center,multiply(right,.5)),multiply(down,.5))};out.push_back(slice);
 }
 return out;
}
}
