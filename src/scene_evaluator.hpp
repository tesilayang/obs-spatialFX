#pragma once
#include "model.hpp"
namespace spatial {
struct EvaluatedObject {Plane plane;double opacity=1;};
struct EvaluatedScene {Camera camera;std::vector<EvaluatedObject> authoring,world;std::vector<EvaluatedSurface> surfaces;std::vector<Vec3> lights;std::vector<Light> lightStates;std::vector<FxStack> layerFx;std::vector<presets::EvaluatedGeometry> geometries;double outputScaleX=1,outputScaleY=1,outputOpacity=1;};
Plane effectivePlane(const Layer&);
EvaluatedScene evaluateSceneAt(const StageModel&,TimeUs,const std::vector<SourceSize>& layouts={},bool animation=true,double fxSeconds=-1,const Camera*liveCamera=nullptr);
// New lights use the current evaluated composition; existing lights are never relocated.
Vec3 newLightPosition(const StageModel&,TimeUs,const std::vector<SourceSize>& layouts={},bool animation=true,double fxSeconds=-1);
bool hasSpatialAnimation(const StageModel&,size_t index);
std::string attachLayer(StageModel&,size_t index,const std::string& parentId,SurfaceRole,TimeUs,const std::vector<SourceSize>& sizes={},bool clearSpatialAnimation=false);
std::string detachLayer(StageModel&,size_t index,TimeUs,const std::vector<SourceSize>& sizes={},bool clearSpatialAnimation=false);
std::string detachChildren(StageModel&,const std::string& parentId,TimeUs,const std::vector<SourceSize>& sizes={},bool clearSpatialAnimation=false);
}
