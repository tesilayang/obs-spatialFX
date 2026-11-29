#include "spatial_occlusion.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
using namespace spatial;
void check(bool ok,const char*message){if(!ok){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
int main(){
 Camera camera;camera.position={0,0,-10};
 Plane a;a.position={0,0,100};a.rotation.y=45;
 Plane b;b.position={0,0,100};b.rotation.y=-45;
 auto first=surfaceQuad(0,0,0,corners(a,100,100)),second=surfaceQuad(1,0,0,corners(b,100,100));
 const auto sorted=orderSurfaces({first,second},camera);
 check(!sorted.overflow&&sorted.fragments.size()==3,"intersecting cards split at actual crossing");
 for(const auto&piece:sorted.fragments)for(const auto&v:piece.vertices){
  const auto local=inverseRotate(sub(v.world,piece.index?a.position:b.position),piece.index?b.rotation:a.rotation);
  check(std::abs(v.u-(local.x/100+.5))<1e-8&&std::abs(v.v-(local.y/100+.5))<1e-8,"split UV remains on original surface");
 }
 // At either side of the intersection the first visible fragment changes.
 for(double x:{-20.0,20.0}){
  double previous=-1e30;size_t intersections=0;
  for(const auto&piece:sorted.fragments){
   const auto&vertices=piece.vertices;const Vec3 n=cross(sub(vertices[1].world,vertices[0].world),sub(vertices[2].world,vertices[0].world));
   if(std::abs(n.z)<1e-9)continue;
   const double z=vertices[0].world.z-(n.x*(x-vertices[0].world.x)+n.y*(0-vertices[0].world.y))/n.z;
   const Vec3 hit{x,0,z};bool inside=true;double sign=0;
   for(size_t i=0;i<vertices.size();++i){const double side=dot(cross(sub(vertices[(i+1)%vertices.size()].world,vertices[i].world),sub(hit,vertices[i].world)),n);if(std::abs(side)<1e-7)continue;if(sign&&side*sign<0)inside=false;sign=side;}
   if(inside){check(z<=previous||intersections==0,"per-pixel back-to-front ordering");previous=z;++intersections;}
  }check(intersections==2,"both cards cover test ray");
 }
 Plane near;near.position={0,0,5};near.rotation.y=60;
 auto clipped=clipSurfaceNear(surfaceQuad(0,0,0,corners(near,100,100)),camera);
 check(clipped.vertices.size()>=3,"near-plane crossing preserves visible polygon");
 for(const auto&v:clipped.vertices)check(inverseRotate(sub(v.world,camera.position),camera.rotation).z>=10.001-1e-8,"near clipping uses view depth");
 check(orderSurfaces({first,second},camera,1).overflow,"fragment limit reports explicit failure");
 first.depthOrder=2;second=first;second.index=9;second.depthOrder=1;
 const auto coplanar=orderSurfaces({first,second},camera);
 check(coplanar.fragments.size()==2&&coplanar.fragments[0].index==9,"coplanar order is stable and deterministic");
 Plane collapsed;collapsed.scaleX=0;collapsed.position.z=100;const auto degenerate=surfaceQuad(99,0,-99,corners(collapsed,100,100));
 const auto withZero=orderSurfaces({degenerate,first,second},camera);check(withZero.fragments.size()==2&&withZero.fragments[0].index==9,"zero-area animated surfaces cannot become a BSP partition");
 std::cout<<"PASS spatial occlusion: split / UV / ray order / near clip / budget / coplanar\n";
}
