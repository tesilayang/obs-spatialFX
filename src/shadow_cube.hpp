#pragma once
#include "core.hpp"
#include <algorithm>
#include <cmath>
namespace spatial {
struct CubeFace {Vec3 right,down,forward;};
inline CubeFace shadowFace(int face){
 switch(face){
 case 0:return {{0,0,-1},{0,1,0},{1,0,0}};
 case 1:return {{0,0,1},{0,1,0},{-1,0,0}};
 case 2:return {{1,0,0},{0,0,-1},{0,1,0}};
 case 3:return {{1,0,0},{0,0,1},{0,-1,0}};
 case 4:return {{1,0,0},{0,1,0},{0,0,1}};
 default:return {{-1,0,0},{0,1,0},{0,0,-1}};
 }
}
inline int shadowFaceIndex(Vec3 d){const double x=std::abs(d.x),y=std::abs(d.y),z=std::abs(d.z);if(x>=y&&x>=z)return d.x>=0?0:1;if(y>=z)return d.y>=0?2:3;return d.z>=0?4:5;}
inline Vec3 shadowAtlasUV(Vec3 d,double resolution=512){const int face=shadowFaceIndex(d);const auto b=shadowFace(face);const double z=std::max(1e-12,dot(d,b.forward)),edge=.5/resolution;return {(face%3+std::clamp((dot(d,b.right)/z+1)*.5,edge,1-edge))/3,(face/3+std::clamp((dot(d,b.down)/z+1)*.5,edge,1-edge))/2,double(face)};}
inline Camera shadowCamera(Vec3 light,int face){const auto b=shadowFace(face);Camera camera;camera.position=light;camera.fov=90;camera.rotation=rotationFromAxes(b.right,b.down,b.forward);return camera;}
}
