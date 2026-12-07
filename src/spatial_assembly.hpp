#pragma once
#include "core.hpp"
#include "camera_facing.hpp"
#include <string>
#include <vector>
namespace spatial {
enum class SurfaceRole {Free,Background,Floor,Ceiling,LeftWall,RightWall,Insert};
struct AssemblyBinding {
 CameraFacing facing{};
 SurfaceRole role=SurfaceRole::Free;
 std::string parentInstanceId;
 bool maintainConnection=true,coverTexture=true;
 double anchorU=.5,anchorV=1,depth=0,worldWidth=0,worldHeight=0;
};
struct SourceSize {double width=0,height=0;};
struct EvaluatedSurface {
 std::string instanceId,error,warning;
 Plane plane{};
 std::array<Vec3,4> corners{}; // TL, TR, BL, BR, matching source UV order.
 Vec3 right{1,0,0},down{0,1,0},normal{0,0,1},anchor{},contact{};
 double width=1,height=1,worldWidth=1,worldHeight=1;
 int cropLeft=0,cropRight=0,cropTop=0,cropBottom=0;
 double u0=0,v0=0,u1=1,v1=1;
 bool valid=true;
};
struct AssemblyInput {
 std::string instanceId;
 AssemblyBinding binding{};
 Plane plane{};
 double width=1,height=1,u0=0,v0=0,u1=1,v1=1;
 int cropLeft=0,cropRight=0,cropTop=0,cropBottom=0;
};
// Rigid frames compose before Euler extraction; parent scale never stretches an insert.
std::vector<EvaluatedSurface> resolveAssembly(const std::vector<AssemblyInput>&,const Camera* camera=nullptr);
std::string validateAssembly(const std::vector<AssemblyInput>&);
}
