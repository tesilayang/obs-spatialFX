#pragma once
#include "core.hpp"
#include "camera_program.hpp"
#include "material_normal.hpp"
#include "spotlight.hpp"
#include "spatial_assembly.hpp"
#include "animation.hpp"
#include "fx_catalog.hpp"
#include "presets/types.hpp"
#include "procedural_source.hpp"
#include <obs.h>
#include <cstdint>
#include <string>
namespace spatial {
inline constexpr const char *stageId="obs_spatial_fx_stage";
struct Layer {
    MaterialNormal material{};
    AssemblyBinding assembly{};
    FxStack fx;
    std::string sourceUuid,sceneUuid,label,instanceId;
    int instanceNumber=1;
    int64_t itemId=0;
    Plane plane{},defaultPlane{};
    Animation animation;Orbit orbit;bool locked=false;double defaultOpacity=1;
    SourceTransform importTransform{};double importWidth=0,importHeight=0;bool followSourceSize=false;
    double opacity=1,perspective=1,focusBlur=1;
    double boundsWidth=0,boundsHeight=0;
    int boundsType=0,depthOrder=0,cropLeft=0,cropRight=0,cropTop=0,cropBottom=0;
    bool visible=true,originalVisible=true,enabled=true,receiveLight=true,castShadow=true,receiveShadow=true,rimLight=true;
    bool hasDefault=false;
};
struct Light {
    Vec3 rotation{},target{},beamColor{1,.9,.8};
    std::string targetInstanceId;
    bool targetEnabled=false,coneLinked=true,beamEnabled=false;
    double coneX=35,coneY=35,coneRotation=0,coneSoftness=.25,beamDensity=.12,beamSoftness=.5,beamLength=1800;
    std::vector<std::string> receiverInstances;
    std::string instanceId;Animation animation;bool locked=false,present=false;
    bool enabled=false,shadows=true,visible=false;
    int type=0;
    std::string label="点光源 1",bindUuid,receiverUuid,bindSceneUuid,receiverSceneUuid,bindInstanceId,receiverInstanceId;int64_t bindItemId=0,receiverItemId=0;
    Vec3 position{-500,-300,-700},color{1,.9,.8},shadowColor{};
    double intensity=1.5,range=2500,ambient=.6,shadowOpacity=.35,receiverZ=500;
    double size=60,falloff=2,softness=15,rim=1,rimWidth=8,rimSoftness=.65;
};
struct Fx {bool enabled=false;double exposure=0,saturation=1,vignette=0;};
struct StageModel : CameraRig {
    CameraProgram program;
    // Only ordinary stages created from 3.9 onward opt in. Older projects keep authored depths.
    bool flatImport=false;
    int rowPriority(size_t index)const{return int(layers.size()-index-1);}
    void syncRowPriorities(){for(size_t i=0;i<layers.size();++i)layers[i].depthOrder=rowPriority(i);}
    std::string documentError;
    int documentVersion=8;
    std::string migrationNotice;
    std::vector<Generator> generators;
    bool widescreenAttached=false,widescreenEnabled=false,widescreenLocked=false,widescreenGroup=true;
    double widescreenProgress=1;
    Animation widescreenAnimation;
    bool widescreenActive()const{return widescreenGroup&&widescreenEnabled;}
    bool hasWidescreen()const{return widescreenAttached||widescreenEnabled||!widescreenAnimation.empty();}
    std::string legacyMotionBackup,motionMigrationError;bool motionMigrationFailed=false;
    uint32_t width=1920,height=1080;
    std::string mediaUuid;bool mediaLinked=false;double mediaOffset=0;
    Animation compositeAnimation;bool compositeLocked=false;
    double outputScaleX=1,outputScaleY=1,outputOpacity=1;
    bool preview=true;
    double animationSpeed=1,animationDuration=6,focusDistance=1500,aperture=0;
    bool autoKey=false,keyPositionsLocked=false;
    Light light{};
    std::vector<Light> extraLights;
    Fx fx{};
    std::vector<Layer> layers;
    std::vector<presets::Geometry> geometries;
    std::vector<presets::MotionBlock> motionBlocks;
    std::vector<presets::PresetInstance> presetInstances;
    double timelinePosition=0;bool timelinePreview=false;
    bool playing=false,loop=false;
    uint64_t playToken=0;
};
bool lightMatchesLayer(const Light& light,const Layer& layer,bool receiver=false);
bool sameSourceItem(const Layer&,const Layer&);
bool sameLayerInstance(const Layer&,const Layer&);
const Layer* generatorOwner(const StageModel&,const Generator&);
inline bool layerGeneratorsEnabled(const Layer& owner) {
    return owner.enabled && owner.visible && owner.fx.attached && owner.fx.groups[7];
}
std::string layerDisplayName(const Layer&);
StageModel readModel(obs_data_t *settings);
void writeModel(const StageModel &model,obs_data_t *settings);
obs_data_t *modelData(const StageModel &model);
Animation &objectAnimation(StageModel&,int object);
const Animation &objectAnimation(const StageModel&,int object);
bool objectLocked(const StageModel&,int object);
double baseValue(const StageModel&,int object,const std::string& parameter);
void setBaseValue(StageModel&,int object,const std::string& parameter,double value);

TimeUs contentEnd(const StageModel&);
inline double playbackEnd(const StageModel&m){return toSeconds(contentEnd(m));}
}
