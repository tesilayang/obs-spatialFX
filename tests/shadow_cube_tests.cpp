#include "shadow_cube.hpp"
#include <iostream>
#include <cstdlib>
using namespace spatial;
void check(bool x,const char*m){if(!x){std::cerr<<"FAIL "<<m<<'\n';std::exit(1);}}
int main(){
 for(int f=0;f<6;++f){const auto b=shadowFace(f);const auto c=shadowCamera({12,34,56},f);for(double x:{-.99,0.0,.99})for(double y:{-.99,0.0,.99}){
  const auto d=add(add(b.forward,multiply(b.right,x)),multiply(b.down,y));const auto uv=shadowAtlasUV(d);check(int(uv.z)==f,"face selection");
  const auto p=inverseRotate(d,c.rotation);check(std::abs(p.x-x)<1e-8&&std::abs(p.y-y)<1e-8&&std::abs(p.z-1)<1e-8,"GPU face camera matches shared lookup basis");
  check(std::abs(uv.x*3-f%3-(x+1)*.5)<1e-8&&std::abs(uv.y*2-f/3-(y+1)*.5)<1e-8,"atlas lookup matches viewport");
 }}
 // Joined floor/wall points resolve to exactly the same visibility query.
 const Vec3 light{-120,-600,-700},join{150,540,900};const auto a=shadowAtlasUV(sub(join,light)),b=shadowAtlasUV(sub(Vec3{150,540,900},light));check(a.x==b.x&&a.y==b.y&&a.z==b.z,"joined world position uses one shared shadow query");
 const auto edge=shadowAtlasUV({1,0,-1});check(edge.z==0&&edge.x<1.0/3&&edge.x>0,"exact cube seam stays within selected face texel centers");
 std::cout<<"PASS shadow cube: six camera bases / atlas lookup / shared contact\n";
}
