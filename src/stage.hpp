#pragma once
#include <obs.h>
#include <cstdint>
#include <string>
namespace spatial {
struct Camera;
// UI thread only. A null camera releases the temporary render override.
void stagePreviewCamera(obs_source_t*,const Camera*);
struct StageStats { uint64_t renders=0,renderNanoseconds=0,textureAllocations=0; uint32_t missing=0;double timeline=0;bool effectReady=false;uint64_t fxAllocations=0,fxPasses=0,fxFailures=0;double fxSeconds=0;uint32_t cameraId=1,nextCamera=0;double cameraTime=0,remaining=0;bool waiting=false; };
StageStats stageStats(obs_source_t *source);
// UI-thread API: return a detached authoritative model settings copy.
obs_data_t *stageGetSettings(obs_source_t *source,std::string *loadNotice=nullptr);
void stageApplyClock(obs_source_t*,double time,bool playing,bool preview,uint64_t token);
void stageApplySettings(obs_source_t *source,obs_data_t *settings);
// Temporary immutable render snapshot; never writes the persisted private model.
void stagePreviewSettings(obs_source_t *source,obs_data_t *settings);
}

