#pragma once
#include "scene_evaluator.hpp"
#include "timeline_object.hpp"
namespace spatial {
struct StageWidescreen {bool enabled=false,transparent=false;double amount=1,visibleFraction=1;};
inline StageWidescreen stageWidescreen(const StageModel&m,const EvaluatedScene* =nullptr,TimeUs time=-1){const double p=evaluatedValue(m,widescreenHandle,"widescreenProgress",time<0?toTime(m.timelinePosition):time,m.playing||m.timelinePreview);const double fraction=std::clamp(double(m.width)*9/(21.*std::max(1u,m.height)),0.,1.);return {m.widescreenActive(),false,1,1-(1-fraction)*p};}
}
