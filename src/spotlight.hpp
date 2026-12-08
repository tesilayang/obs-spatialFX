#pragma once
#include "core.hpp"
namespace spatial {
enum class LightType {Point=0,Area=1,Spot=2};
struct SpotlightFrame {Vec3 right{1,0,0},down{0,1,0},forward{0,0,1};};
SpotlightFrame spotlightFrame(Vec3 rotation,double coneRotation=0,const Vec3* direction=nullptr);
double spotlightWeight(Vec3 delta,const SpotlightFrame&,double angleX,double angleY,double softness);
double spotlightTangent(double fullAngle);
}
