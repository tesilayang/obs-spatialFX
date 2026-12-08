#pragma once
#include "spotlight.hpp"
#include <array>
#include <vector>
namespace spatial {
struct LightBeamSlice {std::array<Vec3,4> corners;double weight=1;};
std::vector<LightBeamSlice> lightBeamSlices(Vec3 origin,const SpotlightFrame&,double angleX,double angleY,double length,unsigned count=8);
}
