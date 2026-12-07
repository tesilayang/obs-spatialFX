#include "camera_facing.hpp"
#include <algorithm>
#include <cmath>
namespace spatial {
namespace {
double length(Vec3 v){return std::sqrt(dot(v,v));}
bool finite(Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
Vec3 compose(Vec3 parent,Vec3 local){
 return rotationFromAxes(rotate(rotate({1,0,0},local),parent),rotate(rotate({0,1,0},local),parent),rotate(rotate({0,0,1},local),parent));
}
bool facingRotation(Vec3 center,Vec3 authored,Vec3 frame,const Camera&camera,const CameraFacing&f,Vec3&world){
 Vec3 n=inverseRotate(sub(center,camera.position),frame);const double distance=length(n);
 if(!finite(n)||distance<1e-7)return false;n=multiply(n,1/distance);
 Vec3 automatic{-std::atan2(n.y,std::hypot(n.x,n.z))*180/pi,std::atan2(n.x,n.z)*180/pi,0};
 if(!f.pitch)automatic.x=0;if(!f.yaw)automatic.y=0;
 if(f.roll){
  // Keep the atan2 heading through the rear hemisphere. Project camera-down
  // in the selected yaw/pitch frame, then twist around its local sightline.
  Vec3 down=inverseRotate(inverseRotate(rotate({0,1,0},camera.rotation),frame),automatic);
  if(std::hypot(down.x,down.y)<1e-7){down=inverseRotate({0,1,0},automatic);if(std::hypot(down.x,down.y)<1e-7)down=inverseRotate({1,0,0},automatic);}
  const double twist=std::atan2(-down.x,down.y)*180/pi;automatic=compose(automatic,{0,0,twist});
 }
 world=compose(frame,compose(automatic,authored));return finite(world);
}
}
FacingResult solveCameraFacing(Plane pose,Vec3 authored,Vec3 frame,const Camera&camera,const CameraFacing&f,bool anchored,Vec3 fixedPoint,Vec3 offset){
 FacingResult out;out.plane=pose;if(!f.enabled||(!f.pitch&&!f.yaw&&!f.roll))return out;
 if(!finite(camera.position)||!finite(camera.rotation)){out.warning="摄像机朝向无效，已保留原姿态与锚点";return out;}
 Vec3 center=anchored?sub(fixedPoint,rotate(offset,pose.rotation)):fixedPoint;
 // Fixed upper bound; every call starts from authored geometry.
 for(unsigned step=0;step<48;++step){
  Vec3 rotation;out.iterations=step+1;
  if(!facingRotation(center,authored,frame,camera,f,rotation)){out.warning="摄像机与图层中心过近，已保留原姿态与锚点";return out;}
  const Vec3 next=anchored?sub(fixedPoint,rotate(offset,rotation)):fixedPoint;
  if(!finite(next))break;
  if(!anchored||length(sub(next,center))<1e-7){
   Vec3 verified;if(!facingRotation(next,authored,frame,camera,f,verified))break;
   const auto finalCenter=anchored?sub(fixedPoint,rotate(offset,verified)):fixedPoint;
   if(length(sub(finalCenter,next))<1e-7){out.plane.rotation=verified;out.plane.position=finalCenter;return out;}
  }
  center=next;
 }
 out.warning="当前位置无法稳定满足朝向约束，已保留原姿态与锚点";return out;
}
}
