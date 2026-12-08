#pragma once
#include "core.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
struct gs_texture;
typedef struct gs_texture gs_texture_t;
namespace spatial {
struct FxInstance;
constexpr uint64_t echoBudgetBytes=128ull*1024*1024;
constexpr double echoMaxSpacingFrames=600;
constexpr size_t echoObjectLimit=8,echoStageLimit=32;
struct EchoStoragePlan {uint32_t width=0,height=0;uint64_t bytesPerSample=0;size_t capacity=0;};
EchoStoragePlan planEchoStorage(uint32_t sourceWidth,uint32_t sourceHeight,bool fullResolution,size_t requested,uint64_t available=echoBudgetBytes);
double echoInterval(double spacingFrames,double ratioPercent,double fps);
// Select distinct nearest recorded ages. -1 denotes a history layer still warming.
std::vector<int> selectEchoSamples(const std::vector<double>&sampleTimes,double now,double interval,size_t count);
struct EchoCapture {
 std::string instanceId,sourceId;
 gs_texture_t*texture=nullptr;
 Plane plane{};
 double width=0,height=0,opacity=1;
 // Texture-space u0,v0,u1,v1. World width/height describe the visible quad.
 std::array<double,4>uv{0,0,1,1};
 const FxInstance*effect=nullptr;
 bool fullResolution=false;
};
struct EchoDrawable {
 std::string instanceId;
 gs_texture_t*texture=nullptr;
 Plane plane{};
 double width=0,height=0,opacity=1;
 std::array<double,4>uv{0,0,1,1};
 Vec3 color{1,1,1};
 double tint=1,soften=0;
 int blendMode=0;
 double ageSeconds=0,targetAge=0,sampleError=0;
};
struct EchoStats {
 uint64_t bytes=0,allocations=0,copies=0,failures=0,budgetDenied=0;
 size_t capacity=0,recorded=0,visible=0,warming=0;
 double maximumSampleError=0;
};
// All resource methods run on the OBS render thread inside a graphics context.
// Call history for each object, DRAW all returned textures, then submit captures.
// Returned textures remain valid through submit only when callers obey that order.
class EchoRenderer {
public:
 EchoRenderer();~EchoRenderer();
 void beginFrame(uint64_t frame,uint64_t epoch,bool advance,double elapsed,double fps=60);
 std::vector<EchoDrawable> history(const EchoCapture&);
 bool submit(const EchoCapture&);
 void endFrame();
 void clear();
 EchoStats stats()const;
private:
 struct Impl;std::unique_ptr<Impl>impl;
};
}
