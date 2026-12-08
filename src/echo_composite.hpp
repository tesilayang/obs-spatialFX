#pragma once
#include "core.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
struct gs_texture;
struct gs_effect;
typedef struct gs_texture gs_texture_t;
typedef struct gs_effect gs_effect_t;
namespace spatial {
struct EchoPremultiplied {Vec3 rgb{};double alpha=0;};
// ownerVisible is the actual shaded owner premultiplied color * intervening T.
// ownerRayParameter <= 1 means owner is physically in front: use normal blend.
EchoPremultiplied echoPrioritySource(EchoPremultiplied echo,EchoPremultiplied ownerVisible,double ownerRayParameter,int blendMode=0);
// Screen mode needs this SECOND draw: ONE/ONE, REVERSE_SUBTRACT; alpha is zero.
EchoPremultiplied echoScreenSubtraction(EchoPremultiplied echo,EchoPremultiplied ownerVisible,double ownerRayParameter);
struct EchoCompositeSurface {
 std::string id;
 gs_texture_t*texture=nullptr;
 Plane plane{};
 double width=0,height=0,opacity=1;
 std::array<double,4>uv{0,0,1,1}; // u0,v0,u1,v1; opacity is applied exactly once.
};
struct EchoCompositeRequest {
 std::string id;
 EchoCompositeSurface echo,owner;
 // Match history resolution. It controls only the intervening transmittance field.
 uint32_t width=1,height=1;
};
struct EchoCompositeBinding {
 std::string id;
 gs_texture_t*transmittance=nullptr;
 // atlas origin XY + span XY; maps local echo UV onto atlas pixel centers.
 std::array<double,4>atlasUV{0,0,1,1};
 size_t blockers=0;
 bool valid=true; // false means budget/GPU failure; caller must not silently use T=1.
};
struct EchoCompositeStats {uint64_t bytes=0,allocations=0,passes=0,draws=0,failures=0;size_t activeTiles=0;};
// One cached R16F atlas, at most ONE extra render pass/frame; no current RT reads.
// All resource methods and destruction require a graphics context.
class EchoComposite {
public:
 EchoComposite();~EchoComposite();
 std::vector<EchoCompositeBinding> prepare(const std::vector<EchoCompositeRequest>&,
   const std::vector<EchoCompositeSurface>&realSurfaces,const Camera&,
   uint64_t byteBudget=32ull*1024*1024);
 EchoCompositeStats stats()const;
 void clear();
private:
 struct Impl;std::unique_ptr<Impl>impl;
};
// Append to caller's effect source; linear_sampler must already exist.
// Corrected source is premultiplied. Screen mode uses an immediate subtraction draw.
const char*echoCompositeShader();
void bindEchoComposite(gs_effect_t*,const EchoCompositeBinding&);
}
