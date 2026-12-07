#pragma once
#include "core.hpp"
#include <string>
namespace spatial {
struct CameraFacing { bool enabled=false,pitch=true,yaw=true,roll=false; };
struct FacingResult { Plane plane{};std::string warning;unsigned iterations=0; };
// referenceRotation is a rigid world frame; authored rotation stays in that frame.
FacingResult solveCameraFacing(Plane worldPose,Vec3 authoredRotation,Vec3 referenceRotation,
 const Camera&,const CameraFacing&,bool anchored,Vec3 fixedPoint,Vec3 anchorOffset);
}
