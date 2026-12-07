#include "camera_facing.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
using namespace spatial;
void check(bool v,const char*m){if(!v){std::cerr<<"FAIL "<<m<<'\n';std::exit(1);}}
double norm(Vec3 v){return std::sqrt(dot(v,v));}
bool near(Vec3 a,Vec3 b){return norm(sub(a,b))<1e-6;}
int main(){
 Camera camera;camera.position={600,-400,-1500};Plane p;p.position={120,80,300};CameraFacing facing;facing.enabled=true;
 auto evaluate=[&](Camera c,CameraFacing f,Vec3 author=Vec3{}){Plane pose=p;pose.rotation=author;return solveCameraFacing(pose,author,{},c,f,false,p.position,{});};
 auto r=evaluate(camera,facing);check(r.warning.empty(),"free facing solves");auto ray=sub(p.position,camera.position);check(dot(rotate({0,0,1},r.plane.rotation),multiply(ray,1/norm(ray)))>1-1e-12,"normal is final center-to-eye ray");check(near(r.plane.position,p.position),"free center stays fixed");
 auto rotated=camera;rotated.rotation={30,-70,0};check(near(rotate({0,0,1},r.plane.rotation),rotate({0,0,1},evaluate(rotated,facing).plane.rotation)),"camera rotation alone does not steer pitch/yaw");
 for(int mask=0;mask<8;++mask){auto f=facing;f.pitch=mask&1;f.yaw=mask&2;f.roll=mask&4;auto result=evaluate(camera,f);check(result.warning.empty(),"all axis masks solve");if(mask==0)check(near(result.plane.rotation,{}),"all axes off keeps original rotation");if(mask==2)check(std::abs(result.plane.rotation.x)<1e-8&&std::abs(result.plane.rotation.z)<1e-8,"yaw only stays upright");}
 auto offset=evaluate(camera,facing,{20,-15,30});check(norm(sub(rotate({0,0,1},offset.plane.rotation),rotate({0,0,1},r.plane.rotation)))>.1,"authored offsets visibly tilt automatic facing");
 facing.roll=true;camera.rotation={0,0,45};r=evaluate(camera,facing);auto n=rotate({0,0,1},r.plane.rotation),down=rotate({0,1,0},camera.rotation);down=sub(down,multiply(n,dot(down,n)));down=multiply(down,1/norm(down));check(dot(down,rotate({0,1,0},r.plane.rotation))>1-1e-10,"roll aligns projected camera down");
 // Anchored iteration must aim from the centre after rotation, not the old centre.
 for(Vec3 frame:std::vector<Vec3>{{0,0,0},{17,33,-12},{-50,120,28}})for(double sx:{-1.7,1.3})for(double sy:{-.8,1.6})for(Vec3 author:std::vector<Vec3>{{},{12,-8,17}}){
  Vec3 fixed{250,320,500},a{35*sx,250*sy,0};Plane pose;pose.rotation=frame;pose.position=sub(fixed,rotate(a,frame));pose.scaleX=sx;pose.scaleY=sy;
  for(int mask=0;mask<8;++mask){auto f=facing;f.pitch=mask&1;f.yaw=mask&2;f.roll=mask&4;
   auto q=solveCameraFacing(pose,author,frame,camera,f,true,fixed,a);check(q.warning.empty(),"rotated frame and signed anchor solve all axes");check(near(add(q.plane.position,rotate(a,q.plane.rotation)),fixed),"anchor remains exact with signed scale");
   if((mask&3)==3&&norm(author)==0){auto d=sub(q.plane.position,camera.position);check(dot(rotate({0,0,1},q.plane.rotation),multiply(d,1/norm(d)))>1-1e-10,"anchored final centre is perpendicular");}
   auto again=solveCameraFacing(pose,author,frame,camera,f,true,fixed,a);check(near(again.plane.position,q.plane.position)&&near(again.plane.rotation,q.plane.rotation),"random seek deterministic");
  }
 }
 for(double x:{-100.,0.,100.}){Camera rear;rear.position={x,0,1500};rear.rotation={0,180,25};Plane pose;CameraFacing f;f.enabled=true;f.pitch=false;f.yaw=true;f.roll=true;auto rearResult=solveCameraFacing(pose,{}, {},rear,f,false,{},{});auto d=multiply(rear.position,-1);check(dot(rotate({0,0,1},rearResult.plane.rotation),multiply(d,1/norm(d)))>1-1e-10,"yaw plus roll faces rear camera with pitch disabled");}
 camera.position=p.position;r=evaluate(camera,facing);check(!r.warning.empty()&&near(r.plane.position,p.position),"coincident camera reports finite fallback");
 camera.position={0,-1500,0};camera.rotation={};p.position={};r=evaluate(camera,facing);check(r.warning.empty()&&std::isfinite(r.plane.rotation.x),"up vector pole finite");
 // Impossible anchored case: camera at anchor, nonzero in-plane anchor offset.
 Plane impossible;Vec3 a{0,300,0},fixed{};impossible.position={0,-300,0};camera.position={};r=solveCameraFacing(impossible,{}, {},camera,facing,true,fixed,a);check(!r.warning.empty()&&near(add(r.plane.position,rotate(a,r.plane.rotation)),fixed),"unsolvable configuration preserves authored anchor and reports warning");
 std::cout<<"PASS camera facing geometry, masks, anchors and degeneracy\n";
}
