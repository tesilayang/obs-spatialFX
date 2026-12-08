#include "temporal_echo.hpp"
#include "fx_catalog.hpp"
#include "gradient.hpp"
#include <obs.h>
#include <graphics/vec4.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <limits>
#include <set>
namespace spatial {
namespace {
double safe(double v,double fallback){return std::isfinite(v)?v:fallback;}
double unit(double v){return std::clamp(safe(v,0),0.0,1.0);}
size_t desiredCount(const FxInstance&f){return size_t(std::clamp(std::round(safe(f.values[5],3)),1.0,double(echoObjectLimit)));}
bool enabled(const EchoCapture&c){return c.effect&&c.effect->enabled&&c.effect->strength>0&&c.effect->values[4]<.5&&c.texture&&!c.instanceId.empty()&&c.width>0&&c.height>0&&std::isfinite(c.width)&&std::isfinite(c.height);}
}
EchoStoragePlan planEchoStorage(uint32_t w,uint32_t h,bool full,size_t requested,uint64_t available){
 EchoStoragePlan p;if(!w||!h||w>16384||h>16384)return p;
 p.width=full?w:(w+1)/2;p.height=full?h:(h+1)/2;p.bytesPerSample=uint64_t(p.width)*p.height*8;
 p.capacity=size_t(std::min(uint64_t(std::min(requested,echoObjectLimit)),available/p.bytesPerSample));return p;
}
double echoInterval(double spacing,double ratio,double fps){return std::clamp(safe(spacing,2),1.0,echoMaxSpacingFrames)*std::clamp(safe(ratio,100),25.0,400.0)/100/std::clamp(safe(fps,60),1.0,240.0);}
std::vector<int> selectEchoSamples(const std::vector<double>&times,double now,double interval,size_t count){
 count=std::min(count,echoObjectLimit);std::vector<int> selected(count,-1);if(!std::isfinite(now)||!std::isfinite(interval)||interval<=0)return selected;
 double newerTime=now;
 for(size_t layer=0;layer<count;++layer){double target=now-double(layer+1)*interval,best=1e300;int candidate=-1;
  for(size_t i=0;i<times.size();++i){if(!std::isfinite(times[i])||times[i]>=newerTime-1e-8)continue;
   double error=std::abs(times[i]-target);if(error<best-1e-10||(std::abs(error-best)<1e-10&&candidate>=0&&times[i]<times[size_t(candidate)])){best=error;candidate=int(i);}}
  selected[layer]=candidate;if(candidate>=0)newerTime=times[size_t(candidate)];
 }return selected;
}
struct EchoRenderer::Impl {
 struct Slot {
  gs_texrender_t*target=nullptr;bool valid=false;double time=0;uint64_t frame=0;Plane plane{};double width=0,height=0,opacity=1;std::array<double,4>uv{0,0,1,1};
  ~Slot(){if(target)gs_texrender_destroy(target);}
 };
 struct History {
  std::string sourceId;uint32_t sourceWidth=0,sourceHeight=0;bool full=false;EchoStoragePlan plan;
  std::vector<std::unique_ptr<Slot>>slots;double lastTime=-1e30,lastInterval=0;uint64_t submittedFrame=UINT64_MAX;
 };
 std::map<std::string,std::unique_ptr<History>>objects;std::set<std::string>seen;
 uint64_t frame=UINT64_MAX,epoch=UINT64_MAX;bool advance=false;double elapsed=0,fps=60;
 EchoStats counters;
 uint64_t reserved()const{uint64_t bytes=0;for(const auto&o:objects)bytes+=o.second->plan.bytesPerSample*o.second->slots.size();return bytes;}
 uint64_t resident(const History&h)const{uint64_t result=0;for(const auto&s:h.slots)if(s->target)result+=h.plan.bytesPerSample;return result;}
 void invalidate(){for(auto&o:objects){o.second->lastTime=-1e30;o.second->submittedFrame=UINT64_MAX;for(auto&s:o.second->slots)s->valid=false;}}
 History*prepare(const EchoCapture&c){
  if(!enabled(c))return nullptr;seen.insert(c.instanceId);uint32_t w=gs_texture_get_width(c.texture),h=gs_texture_get_height(c.texture);
  auto&holder=objects[c.instanceId];if(!holder)holder=std::make_unique<History>();auto&history=*holder;
  if(history.sourceId!=c.sourceId||history.sourceWidth!=w||history.sourceHeight!=h||history.full!=c.fullResolution){
   counters.bytes-=resident(history);history.slots.clear();history.plan={};history.sourceId=c.sourceId;history.sourceWidth=w;history.sourceHeight=h;history.full=c.fullResolution;history.lastTime=-1e30;history.submittedFrame=UINT64_MAX;
  }
  const uint64_t ownReservation=history.plan.bytesPerSample*history.slots.size();const uint64_t otherReservation=reserved()-ownReservation;
  auto plan=planEchoStorage(w,h,c.fullResolution,desiredCount(*c.effect),otherReservation>=echoBudgetBytes?0:echoBudgetBytes-otherReservation);
  if(plan.capacity<desiredCount(*c.effect))++counters.budgetDenied;
  if(plan.width!=history.plan.width||plan.height!=history.plan.height){counters.bytes-=resident(history);history.slots.clear();history.lastTime=-1e30;}
  while(history.slots.size()>plan.capacity){if(history.slots.back()->target)counters.bytes-=history.plan.bytesPerSample;history.slots.pop_back();}
  history.plan=plan;
  while(history.slots.size()<plan.capacity)history.slots.push_back(std::make_unique<Slot>());
  return &history;
 }
};
EchoRenderer::EchoRenderer():impl(std::make_unique<Impl>()){}
EchoRenderer::~EchoRenderer()=default;
void EchoRenderer::beginFrame(uint64_t frame,uint64_t epoch,bool advance,double elapsed,double fps){
 auto&i=*impl;
 elapsed=safe(elapsed,0);if(i.epoch!=epoch||elapsed<i.elapsed-1e-7)i.invalidate();
 i.frame=frame;i.epoch=epoch;i.advance=advance;i.elapsed=elapsed;i.fps=std::clamp(safe(fps,60),1.0,240.0);i.seen.clear();i.counters.visible=0;i.counters.warming=0;i.counters.maximumSampleError=0;
}
std::vector<EchoDrawable> EchoRenderer::history(const EchoCapture&c){
 auto&i=*impl;std::vector<EchoDrawable> result;auto*h=i.prepare(c);if(!h)return result;
 const size_t count=desiredCount(*c.effect);const double interval=echoInterval(c.effect->values[6],c.effect->values[7],i.fps);
 std::vector<double>times;for(const auto&slot:h->slots)times.push_back(slot->valid?slot->time:std::numeric_limits<double>::quiet_NaN());
 // On a steady cadence keep the newest captured pose until its successor arrives.
 // Sliding nearest-age targets through a fixed ring drops a layer between captures.
 const double sampleClock=(h->lastInterval==interval&&h->lastTime<i.elapsed)?
      std::max(i.elapsed,h->lastTime+interval):i.elapsed;
 auto selected=selectEchoSamples(times,sampleClock,interval,count);
 // Reserve youngest first when the global stage limit is reached.
 for(size_t layer=0;layer<selected.size();++layer){
  if(selected[layer]<0){++i.counters.warming;continue;}if(i.counters.visible>=echoStageLimit)break;
  const auto&s=*h->slots[size_t(selected[layer])];if(!s.target)continue;
  const double progress=count>1?double(layer)/double(count-1):0;auto ramp=sampleGradient(c.effect->gradient,progress);
  EchoDrawable d;d.instanceId=c.instanceId;d.texture=gs_texrender_get_texture(s.target);d.plane=s.plane;d.width=s.width;d.height=s.height;d.uv=s.uv;
  d.color={ramp.color.x*c.effect->color.x,ramp.color.y*c.effect->color.y,ramp.color.z*c.effect->color.z};
  d.tint=unit(c.effect->values[8]);d.soften=unit(c.effect->values[10])*progress;
  d.blendMode=int(std::clamp(std::round(safe(c.effect->values[11],0)),0.0,2.0));
  d.opacity=unit(s.opacity)*unit(c.effect->strength)*unit(c.effect->values[0])*std::pow(unit(c.effect->values[9]),double(layer))*ramp.alpha;
  if(d.opacity<=1e-8)continue;
  d.ageSeconds=i.elapsed-s.time;d.targetAge=double(layer+1)*interval;d.sampleError=std::abs(d.ageSeconds-d.targetAge);
  i.counters.maximumSampleError=std::max(i.counters.maximumSampleError,d.sampleError);result.push_back(d);++i.counters.visible;
 }
 std::reverse(result.begin(),result.end());return result;
}
bool EchoRenderer::submit(const EchoCapture&c){
 auto&i=*impl;if(!i.advance)return false;auto*h=i.prepare(c);if(!h||h->slots.empty()||h->submittedFrame==i.frame)return false;
 const double interval=echoInterval(c.effect->values[6],c.effect->values[7],i.fps);if(i.elapsed-h->lastTime<interval-1e-7)return false;
 auto it=std::min_element(h->slots.begin(),h->slots.end(),[](const auto&a,const auto&b){if(a->valid!=b->valid)return !a->valid;return a->time<b->time;});auto&s=**it;
 if(!s.target){s.target=gs_texrender_create(GS_RGBA16F,GS_ZS_NONE);if(!s.target){++i.counters.failures;return false;}i.counters.bytes+=h->plan.bytesPerSample;++i.counters.allocations;}
 gs_texrender_reset(s.target);if(!gs_texrender_begin(s.target,h->plan.width,h->plan.height)){++i.counters.failures;s.valid=false;return false;}
 gs_blend_state_push();gs_blend_function(GS_BLEND_ONE,GS_BLEND_ZERO);gs_matrix_push();gs_matrix_identity();gs_projection_push();gs_ortho(0,float(h->plan.width),0,float(h->plan.height),-100,100);
 vec4 clear;vec4_zero(&clear);gs_clear(GS_CLEAR_COLOR,&clear,0,0);
 auto*effect=obs_get_base_effect(OBS_EFFECT_DEFAULT);bool copied=false;
 if(effect){gs_effect_set_texture(gs_effect_get_param_by_name(effect,"image"),c.texture);while(gs_effect_loop(effect,"Draw"))gs_draw_sprite(c.texture,0,h->plan.width,h->plan.height);copied=true;}
 gs_projection_pop();gs_matrix_pop();gs_blend_state_pop();gs_texrender_end(s.target);
 if(!copied){++i.counters.failures;s.valid=false;return false;}
 s.time=i.elapsed;s.frame=i.frame;s.plane=c.plane;s.width=c.width;s.height=c.height;s.opacity=unit(c.opacity);s.uv=c.uv;s.valid=true;
 h->lastTime=i.elapsed;h->lastInterval=interval;h->submittedFrame=i.frame;++i.counters.copies;return true;
}
void EchoRenderer::endFrame(){auto&i=*impl;for(auto it=i.objects.begin();it!=i.objects.end();)if(!i.seen.count(it->first)){i.counters.bytes-=i.resident(*it->second);it=i.objects.erase(it);}else ++it;}
void EchoRenderer::clear(){auto&i=*impl;i.objects.clear();i.seen.clear();i.counters.bytes=0;i.counters.visible=i.counters.warming=0;}
EchoStats EchoRenderer::stats()const{auto result=impl->counters;result.capacity=result.recorded=0;for(const auto&o:impl->objects){result.capacity+=o.second->slots.size();for(const auto&s:o.second->slots)if(s->valid)++result.recorded;}return result;}
}
