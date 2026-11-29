#include "stage.hpp"
#include "model.hpp"
#include "fx_renderer.hpp"
#include "fx_dependencies.hpp"
#include "fx_motion.hpp"
#include "fx_stage.hpp"
#include "scene_evaluator.hpp"
#include "presets/graphics.hpp"
#include "spatial_occlusion.hpp"
#include "shadow_cube.hpp"
#include <obs-module.h>
#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <graphics/vec4.h>
#include <util/bmem.h>
#include <util/platform.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cctype>
#include <memory>
#include <string>
#include <unordered_set>
namespace spatial {
namespace {
struct WeakSource {
    obs_weak_source_t *weak=nullptr;
    std::atomic<uint64_t>revision{0};bool stableAlpha=false;
    static void changed(void*data,calldata_t*){static_cast<WeakSource*>(data)->revision.fetch_add(1,std::memory_order_relaxed);}
    explicit WeakSource(obs_source_t *source){if(source){weak=obs_source_get_weak_source(source);const std::string id=obs_source_get_unversioned_id(source);stableAlpha=id=="color_source"||id=="color_source_v3";
        if(id=="image_source"){auto*d=obs_source_get_settings(source);std::string file=obs_data_get_string(d,"file");obs_data_release(d);std::transform(file.begin(),file.end(),file.begin(),[](unsigned char c){return char(std::tolower(c));});const auto dot=file.find_last_of('.');const auto extension=dot==std::string::npos?"":file.substr(dot);stableAlpha=extension==".png"||extension==".jpg"||extension==".jpeg"||extension==".bmp"||extension==".tga";}
        signal_handler_connect(obs_source_get_signal_handler(source),"update",changed,this);
    }}
    ~WeakSource(){if(weak){auto*s=obs_weak_source_get_source(weak);if(s){signal_handler_disconnect(obs_source_get_signal_handler(s),"update",changed,this);obs_source_release(s);}obs_weak_source_release(weak);}}
    WeakSource(const WeakSource&)=delete;WeakSource&operator=(const WeakSource&)=delete;
    obs_source_t *get()const{auto *s=weak?obs_weak_source_get_source(weak):nullptr;if(s&&obs_source_removed(s)){obs_source_release(s);return nullptr;}return s;}
};
struct Snapshot {
    StageModel model;
    std::vector<std::unique_ptr<WeakSource>> sources;std::unique_ptr<WeakSource> media;
};
struct Cache {std::string uuid;gs_texrender_t *texture=nullptr;uint32_t width=0,height=0;uint64_t frame=UINT64_MAX;};
struct Stage {
    obs_source_t *owner=nullptr;
    std::atomic<Snapshot*> published{nullptr};
    std::atomic<bool> uiUpdateQueued{false};
    std::atomic<double> clockPosition{0};std::atomic<bool> clockPlaying{false},clockPreview{false};std::atomic<uint64_t> clockToken{0};
    std::atomic<uint32_t> readers{0};
    std::vector<Snapshot*> retired; // Only touched by serialized update/destroy callbacks.
    std::atomic<uint32_t> width{1920},height{1080};
    std::array<Cache,32> cache;
    std::unique_ptr<FxRenderer> fx=std::make_unique<FxRenderer>();
    std::unique_ptr<presets::GraphicsRenderer> graphics=std::make_unique<presets::GraphicsRenderer>();
    struct MotionCache {std::string instance;Projected previous{},current{};uint64_t frame=0,epoch=0;bool valid=false;};
    std::array<MotionCache,32>motion;double effectEpoch=0;FxPlaybackClock effectClock;
    gs_effect_t *effect=nullptr;gs_vertbuffer_t *vertices=nullptr;gs_texture_t *white=nullptr;gs_texrender_t *composite=nullptr;
    std::array<gs_texrender_t*,4>lightAtlases{};std::array<uint64_t,4>atlasKeys{};uint64_t atlasBuilds=0;uint32_t vertexCount=4;bool triangles=false;bool occlusionOverflowLogged=false;
    std::string effectSource;uint64_t shadowAllocations=0,shadowPasses=0,shadowFailures=0;
    bool effectAttempted=false;uint64_t lastToken=UINT64_MAX;double elapsed=0;
    std::atomic<uint64_t> renders{0},renderNanoseconds{0},textureAllocations{0},fxAllocations{0},fxPasses{0},fxFailures{0};
    std::atomic<uint32_t> missing{0};std::atomic<double> timeline{0},effectTime{0};std::atomic<bool> ready{false};
};
// Readers never wait for the writer. Sequentially consistent entry protects old snapshots
// until a later update observes a quiescent state; reclamation never waits in video_render.
struct Read {
    Stage &stage;Snapshot *value;
    explicit Read(Stage &s):stage(s){stage.readers.fetch_add(1);value=stage.published.load();}
    ~Read(){stage.readers.fetch_sub(1);}
};
void reclaim(Stage &stage){if(stage.readers.load()==0){for(auto *p:stage.retired)delete p;stage.retired.clear();}}
std::unordered_set<std::string> activeIds(const Snapshot *snapshot){
    std::unordered_set<std::string> result;
    if(snapshot){const auto required=fxCaptureLayers(snapshot->model.layers);for(size_t i=0;i<snapshot->sources.size();++i)if(required[i]&&snapshot->sources[i]->weak)result.insert(snapshot->model.layers[i].sourceUuid);}
    return result;
}
void applySettings(void *data,obs_data_t *settings){
    auto &s=*static_cast<Stage*>(data);
    try {
        auto next=std::make_unique<Snapshot>();next->model=readModel(settings);
        if(!next->model.documentError.empty())blog(LOG_WARNING,"[SpatialFX] stage state rejected: %s",next->model.documentError.c_str());
#if SPATIAL_PHASE < 3
        next->model.playing=false;
#endif
#if SPATIAL_PHASE < 4
        next->model.light.enabled=false;next->model.fx={};
#endif
        if(next->model.mediaLinked){auto*media=obs_get_source_by_uuid(next->model.mediaUuid.c_str());next->media=std::make_unique<WeakSource>(media);obs_source_release(media);}
        auto *old=s.published.load();const auto oldIds=activeIds(old);std::unordered_set<std::string> activated,rejected;
        const auto required=fxCaptureLayers(next->model.layers);size_t layerIndex=0;
        for(auto &layer:next->model.layers){
            auto *source=obs_get_source_by_uuid(layer.sourceUuid.c_str());
            const char *id=source?obs_source_get_unversioned_id(source):"";
            bool allowed=source&&!obs_source_removed(source)&&source!=s.owner&&obs_source_get_type(source)==OBS_SOURCE_TYPE_INPUT&&std::string(id)!="scene"&&std::string(id)!="group"&&std::string(id)!=stageId;
            if(allowed&&required[layerIndex]&&!oldIds.count(layer.sourceUuid)){
                if(rejected.count(layer.sourceUuid))allowed=false;
                else if(!activated.count(layer.sourceUuid)){
                    allowed=obs_source_add_active_child(s.owner,source);
                    (allowed?activated:rejected).insert(layer.sourceUuid);
                }
            }
            next->sources.push_back(std::make_unique<WeakSource>(allowed?source:nullptr));
            obs_source_release(source);
            ++layerIndex;
        }
        const auto newIds=activeIds(next.get());
        if(old)for(const auto &id:oldIds)if(!newIds.count(id)){auto *source=obs_get_source_by_uuid(id.c_str());if(source){obs_source_remove_active_child(s.owner,source);obs_source_release(source);}}
        s.clockPosition.store(next->model.timelinePosition);s.clockPlaying.store(next->model.playing);s.clockPreview.store(next->model.timelinePreview);s.clockToken.store(next->model.playToken);s.width.store(next->model.width);s.height.store(next->model.height);
        old=s.published.exchange(next.release());if(old)s.retired.push_back(old);reclaim(s);
    } catch(const std::exception &error){blog(LOG_ERROR,"[SpatialFX] update rejected: %s",error.what());}
}
void update(void *data,obs_data_t*){
    auto &s=*static_cast<Stage*>(data);
    // OBS mutates public settings before calling this on the video thread.
    // Do not read that shared hash/arrays. Native edits and owned proc requests
    // use the private UI model; generic settings are creation/legacy data only.
    if(!s.uiUpdateQueued.exchange(true))blog(LOG_WARNING,"[SpatialFX] generic live settings update ignored; use native Dock or spatial_fx_set_state proc API");
}
void procSetState(void *data,calldata_t *request){
    auto &s=*static_cast<Stage*>(data);auto *settings=static_cast<obs_data_t*>(calldata_ptr(request,"settings"));if(!settings)return;
    struct Pending{obs_weak_source_t *weak;obs_data_t *settings;};
    auto *copy=obs_data_create();obs_data_apply(copy,settings);auto *pending=new Pending{obs_source_get_weak_source(s.owner),copy};
    obs_queue_task(OBS_TASK_UI,[](void *opaque){auto *p=static_cast<Pending*>(opaque);auto *source=obs_weak_source_get_source(p->weak);if(source&&!obs_source_removed(source))stageApplySettings(source,p->settings);obs_source_release(source);obs_weak_source_release(p->weak);obs_data_release(p->settings);delete p;},pending,false);
}
void procGetState(void *data,calldata_t *request){auto &s=*static_cast<Stage*>(data);calldata_set_ptr(request,"settings",stageGetSettings(s.owner));}
void procMetrics(void *data,calldata_t*request){auto&s=*static_cast<Stage*>(data);calldata_set_int(request,"fx_allocations",int64_t(s.fxAllocations.load()));calldata_set_int(request,"fx_passes",int64_t(s.fxPasses.load()));calldata_set_int(request,"fx_failures",int64_t(s.fxFailures.load()));calldata_set_int(request,"renders",int64_t(s.renders.load()));calldata_set_float(request,"render_ms",s.renders.load()?double(s.renderNanoseconds.load())/s.renders.load()/1e6:0);}

void enumerate(void *data,obs_source_enum_proc_t callback,void *param,bool all){
    auto &s=*static_cast<Stage*>(data);Read read(s);if(!read.value)return;
    // A source referenced by several planes is enumerated once to balance activation counts.
    const auto required=fxCaptureLayers(read.value->model.layers);
    for(size_t i=0;i<read.value->sources.size();++i){
        if(!all&&!required[i])continue;
        bool duplicate=false;
        for(size_t j=0;j<i;++j)if((all||required[j])&&read.value->model.layers[j].sourceUuid==read.value->model.layers[i].sourceUuid){duplicate=true;break;}
        if(duplicate)continue;
        auto *source=read.value->sources[i]->get();if(source){callback(s.owner,source,param);obs_source_release(source);}
    }
}
void tick(void *data,float seconds){
    auto &s=*static_cast<Stage*>(data);Read read(s);if(!read.value)return;
    const auto token=s.clockToken.load();if(s.lastToken!=token){s.lastToken=token;s.elapsed=0;}
    if(s.clockPlaying.load()&&std::isfinite(seconds))s.elapsed+=std::clamp(double(seconds),0.0,1.0);
    // Evaluated timeline is published by render(), never the raw elapsed clock.
}
void vec3param(gs_effect_t *e,const char *name,Vec3 value){struct vec3 v;vec3_set(&v,float(value.x),float(value.y),float(value.z));gs_effect_set_vec3(gs_effect_get_param_by_name(e,name),&v);}
void scalar(gs_effect_t *e,const char *name,double value){gs_effect_set_float(gs_effect_get_param_by_name(e,name),float(value));}
bool resources(Stage &s){
    if(s.effectAttempted)return s.effect&&s.vertices;
    s.effectAttempted=true;
    char *error=nullptr;
    if(!s.effectSource.empty())s.effect=gs_effect_create(s.effectSource.c_str(),"spatial-world-effect",&error);
    if(!s.effect)blog(LOG_ERROR,"[SpatialFX] effect compilation failed: %s",error?error:"effect file missing");
    bfree(error);if(!s.effect)return false;
    auto *vb=gs_vbdata_create();vb->num=384;vb->points=static_cast<vec3*>(bzalloc(384*sizeof(vec3)));
    vb->num_tex=1;vb->tvarray=static_cast<gs_tvertarray*>(bzalloc(sizeof(gs_tvertarray)));vb->tvarray[0].width=2;vb->tvarray[0].array=bzalloc(384*sizeof(vec2));
    auto *uv=static_cast<vec2*>(vb->tvarray[0].array);vec2_set(&uv[0],0,0);vec2_set(&uv[1],1,0);vec2_set(&uv[2],0,1);vec2_set(&uv[3],1,1);
    s.vertices=gs_vertexbuffer_create(vb,GS_DYNAMIC);
    const uint8_t pixel[4]={255,255,255,255};const uint8_t *pixels=pixel;s.white=gs_texture_create(1,1,GS_RGBA,1,&pixels,0);
    s.composite=gs_texrender_create(GS_RGBA,GS_Z32F);
    s.ready.store(s.vertices&&s.white&&s.composite);blog(LOG_INFO,"[SpatialFX] reusable GPU effect and quad created in video_render");
    return s.vertices&&s.white;
}
bool fragmentGeometry(Stage &s,const SurfacePolygon&piece,const Camera &camera,uint32_t w,uint32_t h,double nearDistance=10){
    if(piece.vertices.size()<3||piece.vertices.size()>130)return false;
    auto *vb=gs_vertexbuffer_get_data(s.vertices);auto*uv=static_cast<vec2*>(vb->tvarray[0].array);size_t out=0;const double focal=h/(2*std::tan(camera.fov*pi/360));
    for(size_t i=1;i+1<piece.vertices.size();++i)for(size_t k:{size_t(0),i,i+1}){
        const auto&v=piece.vertices[k];const auto p=inverseRotate(sub(v.world,camera.position),camera.rotation);if(p.z<nearDistance-1e-6)return false;
        vec3_set(&vb->points[out],float(w*.5+p.x*focal/p.z),float(h*.5+p.y*focal/p.z),float(p.z));vec2_set(&uv[out],float(v.u),float(v.v));++out;
    }
    s.vertexCount=uint32_t(out);s.triangles=true;
    gs_vertexbuffer_flush(s.vertices);gs_load_vertexbuffer(s.vertices);gs_load_indexbuffer(nullptr);
    gs_effect_set_int(gs_effect_get_param_by_name(s.effect,"world_geometry"),1);scalar(s.effect,"clip_near",nearDistance);
    return true;
}
bool geometry(Stage &s,const std::array<Vec3,4>&points,const Camera &camera,const StageModel &m){return fragmentGeometry(s,clipSurfaceNear(surfaceQuad(0,0,0,points),camera),camera,m.width,m.height);}
void draw(Stage &s,gs_texture_t *texture,int mode){
    gs_effect_set_texture(gs_effect_get_param_by_name(s.effect,"image"),texture);
    gs_effect_set_int(gs_effect_get_param_by_name(s.effect,"pass_mode"),mode);
    while(gs_effect_loop(s.effect,"Draw"))gs_draw(s.triangles?GS_TRIS:GS_TRISTRIP,0,s.vertexCount);
}
void vec4param(gs_effect_t *e,const char*name,double x,double y,double z,double w){struct vec4 v;vec4_set(&v,float(x),float(y),float(z),float(w));gs_effect_set_vec4(gs_effect_get_param_by_name(e,name),&v);}
void cropParam(Stage &s,const char*name,const Layer&l,uint32_t w,uint32_t h){
    const double left=std::clamp(double(l.cropLeft)/std::max(1u,w),0.0,.999),top=std::clamp(double(l.cropTop)/std::max(1u,h),0.0,.999);
    const double right=std::clamp(double(l.cropRight)/std::max(1u,w),0.0,.999-left),bottom=std::clamp(double(l.cropBottom)/std::max(1u,h),0.0,.999-top);
    vec4param(s.effect,name,left,top,1-left-right,1-top-bottom);
}
void planeParams(Stage&s,const char*prefix,const Plane&p,double w,double h){
    const std::string root=prefix;
    vec3param(s.effect,(root+"center").c_str(),p.position);
    vec3param(s.effect,(root+"right").c_str(),multiply(rotate({1,0,0},p.rotation),w*p.scaleX));
    vec3param(s.effect,(root+"down").c_str(),multiply(rotate({0,1,0},p.rotation),h*p.scaleY));
    vec3param(s.effect,(root+"normal").c_str(),rotate({0,0,-1},p.rotation));
}
void flatGeometry(Stage&s,uint32_t w,uint32_t h){
    auto*vb=gs_vertexbuffer_get_data(s.vertices);vec3_set(&vb->points[0],0,0,0);vec3_set(&vb->points[1],float(w),0,0);vec3_set(&vb->points[2],0,float(h),0);vec3_set(&vb->points[3],float(w),float(h),0);
    auto*uv=static_cast<vec2*>(vb->tvarray[0].array);for(size_t i=0;i<4;++i)vec2_set(&uv[i],float(i%2),float(i/2));s.vertexCount=4;s.triangles=false;
    gs_vertexbuffer_flush(s.vertices);gs_load_vertexbuffer(s.vertices);gs_load_indexbuffer(nullptr);vec4param(s.effect,"depths",1,1,1,1);gs_effect_set_int(gs_effect_get_param_by_name(s.effect,"world_geometry"),0);scalar(s.effect,"clip_near",10);
}
void render(void *data,gs_effect_t*){
    auto &s=*static_cast<Stage*>(data);Read read(s);if(!read.value||!read.value->model.documentError.empty()||!resources(s))return;
    const auto started=std::chrono::steady_clock::now();const auto &m=read.value->model;
    const double start=s.clockPosition.load();double time=s.clockPlaying.load()?timelineTime(s.elapsed,start,m.animationSpeed,playbackEnd(m),m.loop):start;
    if(m.mediaLinked&&s.clockPreview.load()&&read.value->media){auto*media=read.value->media->get();if(media){auto state=obs_source_media_get_state(media);if(state!=OBS_MEDIA_STATE_NONE&&state!=OBS_MEDIA_STATE_STOPPED)time=std::clamp(obs_source_media_get_time(media)/1000.0+m.mediaOffset,0.0,playbackEnd(m));else time=start;obs_source_release(media);}}
    s.timeline.store(time);
    const bool evaluate=s.clockPlaying.load()||s.clockPreview.load();
    std::vector<SourceSize> sourceSizes;sourceSizes.reserve(m.layers.size());
    for(auto&weak:read.value->sources){auto*source=weak->get();sourceSizes.push_back({source?double(obs_source_get_width(source)):0,source?double(obs_source_get_height(source)):0});obs_source_release(source);}
    const uint64_t frame=obs_get_video_frame_time();
    const double frameTime=double(frame)/1e9;if(s.effectEpoch==0)s.effectEpoch=frameTime;
    const auto effectClock=s.effectClock.update(frame,std::max(0.0,frameTime-s.effectEpoch),time,evaluate,s.clockPlaying.load(),m.animationSpeed,s.clockToken.load(),start);
    const double fxTime=effectClock.elapsed;
    s.effectTime.store(fxTime);
    const auto evaluated=evaluateSceneAt(m,toTime(time),sourceSizes,evaluate,fxTime);const auto camera=evaluated.camera;
    const auto widescreen=stageWidescreen(m,&evaluated);
    const bool composite=true; // Own depth attachment; never clear or write the host scene depth.
    if(composite){gs_texrender_reset(s.composite);if(!gs_texrender_begin(s.composite,m.width,m.height))return;struct vec4 clear;vec4_zero(&clear);gs_clear(GS_CLEAR_COLOR|GS_CLEAR_DEPTH,&clear,1,0);gs_ortho(0,float(m.width),0,float(m.height),-100,100);}
    uint32_t missing=0;
    gs_blend_state_push();gs_enable_blending(true);gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
    const auto cull=gs_get_cull_mode();gs_set_cull_mode(GS_NEITHER);
    std::array<size_t,32> order{};std::array<uint64_t,32>contentKeys{};std::array<double,32> widths{},heights{};std::array<uint32_t,32> sourceWidths{},sourceHeights{};std::array<Plane,32> planes{};size_t count=0;std::array<Layer,32> drawLayers{};
    auto evaluatedLayers=m.layers;for(size_t i=0;i<evaluatedLayers.size();++i)evaluatedLayers[i].fx=evaluated.layerFx[i];
    const auto required=fxCaptureLayers(evaluatedLayers);std::vector<gs_texture_t*>raw(m.layers.size(),nullptr);
    for(size_t i=0;i<m.layers.size();++i){
        Layer l=evaluatedLayers[i];l.plane=evaluated.authoring[i].plane;l.opacity=evaluated.authoring[i].opacity;planes[i]=evaluated.world[i].plane;if(!required[i])continue;
        auto *source=read.value->sources[i]->get();if(!source){++missing;continue;}
        const uint32_t w=obs_source_get_width(source),h=obs_source_get_height(source);
        const auto&weak=*read.value->sources[i];const auto revision=weak.revision.load(std::memory_order_relaxed);
        // OBS exposes no texture revision for live inputs. Dynamic/filtered sources stay frame-dirty;
        // static image files also refresh once a second for the image source's silent disk reload.
        contentKeys[i]=(weak.stableAlpha&&revision==0&&obs_source_filter_count(source)==0)?frame/1000000000ULL:frame;
        contentKeys[i]^=revision*0x9e3779b97f4a7c15ULL;
        if(!w||!h){obs_source_release(source);++missing;continue;}
        auto &cache=s.cache[i];
        if(cache.uuid!=l.sourceUuid){
            if(cache.texture)gs_texrender_destroy(cache.texture);cache={};cache.uuid=l.sourceUuid;cache.texture=gs_texrender_create(GS_RGBA,GS_ZS_NONE);
            const double ratio=std::min(1.0,2048.0/std::max(w,h));cache.width=std::max(1u,uint32_t(w*ratio));cache.height=std::max(1u,uint32_t(h*ratio));s.textureAllocations.fetch_add(1);
        }
        if(!cache.texture){obs_source_release(source);++missing;continue;}
        const double ratio=std::min(1.0,2048.0/std::max(w,h));
        const uint32_t captureW=std::max(1u,uint32_t(w*ratio)),captureH=std::max(1u,uint32_t(h*ratio));
        if(cache.width!=captureW||cache.height!=captureH){cache.width=captureW;cache.height=captureH;cache.frame=UINT64_MAX;}
        if(cache.frame!=frame){
            gs_texrender_reset(cache.texture);
            if(gs_texrender_begin(cache.texture,cache.width,cache.height)){
                struct vec4 clear;vec4_zero(&clear);gs_clear(GS_CLEAR_COLOR,&clear,0,0);gs_ortho(0,float(w),0,float(h),-100,100);
                // Sources inherit OBS's straight-RGB/separate-alpha default; sources
                // emitting premultiplied pixels override it locally. The cache is premultiplied.
                gs_blend_state_push();gs_reset_blend_state();obs_source_video_render(source);gs_blend_state_pop();gs_texrender_end(cache.texture);cache.frame=frame;
            }
        }
        obs_source_release(source);if(!gs_texrender_get_texture(cache.texture)){++missing;continue;}
        raw[i]=gs_texrender_get_texture(cache.texture);
        if(!l.visible||!l.enabled||l.opacity<=0)continue;
        drawLayers[i]=l;
        const auto&surface=evaluated.surfaces[i];if(!surface.valid)continue;
        auto&dl=drawLayers[i];dl.cropLeft=int(std::lround(surface.u0*w));dl.cropTop=int(std::lround(surface.v0*h));
        dl.cropRight=int(std::lround((1-surface.u1)*w));dl.cropBottom=int(std::lround((1-surface.v1)*h));
        sourceWidths[i]=w;sourceHeights[i]=h;widths[i]=(surface.u1-surface.u0)*w;heights[i]=(surface.v1-surface.v0)*h;planes[i]=surface.plane;
        // Cover fitting changes the sampled source rectangle, while world corners stay exact.
        planes[i].scaleX*=surface.width/widths[i];planes[i].scaleY*=surface.height/heights[i];order[count++]=i;
    }
    // Capture every input before resolving references; forward references never read stale surfaces.
    std::vector<gs_texture_t*>textures(m.layers.size(),nullptr),casterTextures(m.layers.size(),nullptr);
    std::array<double,32>paddingX{},paddingY{};
    s.fx->beginFrame(evaluatedLayers);
    std::array<bool,32> drawn{};for(size_t n=0;n<count;++n)drawn[order[n]]=true;
    // Hidden/missing frames break the motion history; reappearing is not motion.
    for(size_t i=0;i<s.motion.size();++i)if(!drawn[i])s.motion[i]={};
    for(size_t n=0;n<count;++n){const auto i=order[n];auto&motion=s.motion[i];auto center=project(planes[i].position,camera,m.width,m.height);
      if(motion.instance!=m.layers[i].instanceId){motion={};motion.instance=m.layers[i].instanceId;}
      if(motion.frame!=frame){motion.previous=motion.current;motion.valid=motion.frame!=0&&motion.epoch==effectClock.epoch;motion.current=center;motion.frame=frame;motion.epoch=effectClock.epoch;}
      FxRenderContext context;context.frame=frame;context.elapsed=fxTime;context.width=s.cache[i].width;context.height=s.cache[i].height;context.position=planes[i].position;
      context.historyEpoch=effectClock.epoch;context.advanceHistory=effectClock.advance;context.timelineClock=evaluate;
      context.sourceWidth=sourceWidths[i];context.sourceHeight=sourceHeights[i];
      context.right=multiply(rotate({1,0,0},planes[i].rotation),sourceWidths[i]*planes[i].scaleX);context.down=multiply(rotate({0,1,0},planes[i].rotation),sourceHeights[i]*planes[i].scaleY);context.normal=rotate({0,0,-1},planes[i].rotation);
      context.cameraPosition=camera.position;context.uvCenterX=.5+double(drawLayers[i].cropLeft-drawLayers[i].cropRight)/(2*sourceWidths[i]);context.uvCenterY=.5+double(drawLayers[i].cropTop-drawLayers[i].cropBottom)/(2*sourceHeights[i]);
      context.uvSpanX=double(widths[i])/sourceWidths[i];context.uvSpanY=double(heights[i])/sourceHeights[i];
      if(motion.valid&&center.visible&&motion.previous.visible){const auto uv=motionUvFromScreen(planes[i].position,context.right,context.down,camera,m.width,m.height,center.x-motion.previous.x,center.y-motion.previous.y);context.motionX=uv.x;context.motionY=uv.y;}
      context.cropLeft=double(drawLayers[i].cropLeft)/sourceWidths[i];context.cropRight=double(drawLayers[i].cropRight)/sourceWidths[i];
      context.cropTop=double(drawLayers[i].cropTop)/sourceHeights[i];context.cropBottom=double(drawLayers[i].cropBottom)/sourceHeights[i];
      const auto result=s.fx->process(drawLayers[i],raw[i],context,raw);
      textures[i]=result.texture;casterTextures[i]=result.caster;paddingX[i]=result.paddingX;paddingY[i]=result.paddingY;
    }
    // Apply all receiver masks after FX capture; referenced source inputs stay raw.
    // Every mask multiplies premultiplied RGB and alpha, with multiple masks intersecting.
    for(size_t n=0;n<count;++n){const auto i=order[n];const auto&l=drawLayers[i];
        presets::Receiver receiver;receiver.instanceId=l.instanceId;receiver.plane=planes[i];receiver.sourceWidth=sourceWidths[i]+2*paddingX[i];receiver.sourceHeight=sourceHeights[i]+2*paddingY[i];
        receiver.width=widths[i];receiver.height=heights[i];receiver.left=l.cropLeft+paddingX[i];receiver.top=l.cropTop+paddingY[i];
        const bool separateCaster=casterTextures[i]&&casterTextures[i]!=textures[i];
        textures[i]=s.graphics->mask(i,textures[i]?textures[i]:raw[i],receiver,evaluated.geometries,camera,m.width,m.height);
        if(separateCaster){
            receiver.sourceWidth=sourceWidths[i];receiver.sourceHeight=sourceHeights[i];receiver.left=l.cropLeft;receiver.top=l.cropTop;
            casterTextures[i]=s.graphics->mask(i+32,casterTextures[i],receiver,evaluated.geometries,camera,m.width,m.height);
        }else casterTextures[i]=textures[i];
    }
    std::array<Light,4> lights{};size_t lightCount=0;
    auto resolveLight=[&](Light&light){if(light.bindUuid.empty()&&light.bindInstanceId.empty())return true;for(size_t i=0;i<m.layers.size();++i)if(lightMatchesLayer(light,m.layers[i])&&evaluated.surfaces[i].valid){light.position=bindPosition(light.position,evaluated.world[i].plane);return true;}return false;};
    auto addLight=[&](Light light){
        if(!m.fx.enabled||!light.enabled)return;
        if(!resolveLight(light))return;
        lights[lightCount++]=std::move(light);
    };
    for(const auto&light:evaluated.lightStates)if(lightCount<4)addLight(light);
    const double ambient=lightCount?0:1;
    double ambientSum=0;for(size_t i=0;i<lightCount;++i)ambientSum+=lights[i].ambient;
    const double ambientScale=ambientSum>2?2/ambientSum:1; // Preserve the previous total-fill ceiling.
    // Initialize all effect uniforms, including inactive branches. No stale D3D constants.
    scalar(s.effect,"opacity",1);scalar(s.effect,"ambient",ambient);scalar(s.effect,"shadow_opacity",0);scalar(s.effect,"light_intensity",0);scalar(s.effect,"light_range",1);scalar(s.effect,"light_falloff",2);scalar(s.effect,"soft_radius",0);scalar(s.effect,"light_extent",0);scalar(s.effect,"caster_opacity",1);scalar(s.effect,"rim_strength",0);scalar(s.effect,"rim_width",8);scalar(s.effect,"rim_softness",.65);scalar(s.effect,"dof_radius",0);
    scalar(s.effect,"exposure",m.fx.enabled?m.fx.exposure:0);scalar(s.effect,"saturation",m.fx.enabled?m.fx.saturation:1);scalar(s.effect,"vignette",m.fx.enabled?m.fx.vignette:0);
    vec4param(s.effect,"output_transform",1,1,1,0);scalar(s.effect,"widescreen_amount",0);
    vec3param(s.effect,"light_position",{});vec3param(s.effect,"light_color",{1,1,1});vec3param(s.effect,"shadow_color",{});planeParams(s,"plane_",{},1,1);planeParams(s,"caster_",{},1,1);
    vec4param(s.effect,"uv_rect",0,0,1,1);vec4param(s.effect,"caster_crop",0,0,1,1);vec4param(s.effect,"receiver_shadow_rect",0,0,1,1);vec4param(s.effect,"depths",1,1,1,1);
    struct vec2 texel;vec2_set(&texel,1,1);gs_effect_set_vec2(gs_effect_get_param_by_name(s.effect,"texel_size"),&texel);
    gs_effect_set_texture(gs_effect_get_param_by_name(s.effect,"shadow_map"),s.white);gs_effect_set_texture(gs_effect_get_param_by_name(s.effect,"caster_image"),s.white);
    gs_effect_set_texture(gs_effect_get_param_by_name(s.effect,"rim_image"),s.white);
    vec4param(s.effect,"rim_rect",0,0,1,1);gs_effect_set_vec2(gs_effect_get_param_by_name(s.effect,"rim_texel_size"),&texel);
    vec4param(s.effect,"rim_crop",0,0,1,1);
    scalar(s.effect,"shadow_bias",.8);scalar(s.effect,"shadow_resolution",512);scalar(s.effect,"caster_id",0);scalar(s.effect,"receiver_id",0);scalar(s.effect,"clip_near",10);gs_effect_set_int(gs_effect_get_param_by_name(s.effect,"world_geometry"),0);
    std::array<bool,4>atlasReady{};
    uint64_t casterKey=1469598103934665603ULL;auto hash=[&](uint64_t&key,double v){uint64_t bits=0;std::memcpy(&bits,&v,sizeof(v));key=(key^bits)*1099511628211ULL;};
    for(size_t n=0;n<count;++n){const auto i=order[n];if(!drawLayers[i].castShadow)continue;hash(casterKey,double(i+1));for(unsigned char c:drawLayers[i].sourceUuid)casterKey=(casterKey^c)*1099511628211ULL;hash(casterKey,double(contentKeys[i]));hash(casterKey,drawLayers[i].opacity);
        const auto&surface=evaluated.surfaces[i];for(const auto&p:surface.corners){hash(casterKey,p.x);hash(casterKey,p.y);hash(casterKey,p.z);}for(double x:{surface.u0,surface.v0,surface.u1,surface.v1})hash(casterKey,x);
        bool masked=false;for(const auto&g:evaluated.geometries)if(g.active&&g.geometry.enabled&&g.geometry.mode!=presets::Mode::Decoration&&std::find(g.geometry.receivers.begin(),g.geometry.receivers.end(),drawLayers[i].instanceId)!=g.geometry.receivers.end()){masked=true;break;}
        if(hasActiveFx(drawLayers[i].fx)||masked)hash(casterKey,double(frame));
    }
    for(size_t j=0;j<lightCount;++j){
        const auto&light=lights[j];if(!light.shadows)continue;
        uint64_t key=casterKey;hash(key,light.position.x);hash(key,light.position.y);hash(key,light.position.z);hash(key,light.range);
        if(s.lightAtlases[j]&&s.atlasKeys[j]==key&&gs_texrender_get_texture(s.lightAtlases[j])){atlasReady[j]=true;continue;}
        auto*&atlas=s.lightAtlases[j];if(!atlas){atlas=gs_texrender_create(GS_RG32F,GS_Z32F);++s.shadowAllocations;}
        if(!atlas){++s.shadowFailures;continue;}gs_texrender_reset(atlas);
        if(!gs_texrender_begin(atlas,1536,1024)){++s.shadowFailures;continue;}
        vec4 clear;vec4_set(&clear,1,0,0,0);gs_clear(GS_CLEAR_COLOR|GS_CLEAR_DEPTH,&clear,1,0);
        gs_enable_depth_test(true);gs_depth_function(GS_LESS);gs_enable_blending(false);
        vec3param(s.effect,"light_position",light.position);scalar(s.effect,"light_range",light.range);
        for(int face=0;face<6;++face){
            const auto view=shadowCamera(light.position,face);gs_set_viewport((face%3)*512,(face/3)*512,512,512);gs_ortho(0,512,0,512,-100,100);
            for(size_t n=0;n<count;++n){const auto i=order[n];const auto&layer=drawLayers[i];if(!layer.castShadow)continue;
                const auto piece=clipSurfaceNear(surfaceQuad(i,0,0,evaluated.surfaces[i].corners),view,.251);
                if(!fragmentGeometry(s,piece,view,512,512,.25))continue;
                planeParams(s,"plane_",planes[i],widths[i],heights[i]);
                const auto&surface=evaluated.surfaces[i];vec4param(s.effect,"uv_rect",surface.u0,surface.v0,surface.u1-surface.u0,surface.v1-surface.v0);
                scalar(s.effect,"caster_id",double(i+1));scalar(s.effect,"opacity",layer.opacity);draw(s,casterTextures[i]?casterTextures[i]:raw[i],6);++s.shadowPasses;
            }
        }
        gs_enable_depth_test(false);gs_enable_blending(true);gs_texrender_end(atlas);atlasReady[j]=gs_texrender_get_texture(atlas)!=nullptr;if(atlasReady[j]){s.atlasKeys[j]=key;++s.atlasBuilds;}
    }
    gs_ortho(0,float(m.width),0,float(m.height),-100,100);gs_enable_depth_test(true);gs_depth_function(GS_LEQUAL);
    std::vector<SurfacePolygon>polygons;polygons.reserve(count+evaluated.geometries.size()+4);
    for(size_t n=0;n<count;++n){const auto i=order[n];polygons.push_back(surfaceQuad(i,0,drawLayers[i].depthOrder,corners(planes[i],widths[i]+2*paddingX[i],heights[i]+2*paddingY[i])));}
    for(size_t i=0;i<evaluated.geometries.size();++i){const auto&g=evaluated.geometries[i];if(!g.active||!g.geometry.enabled||!g.geometry.visible||g.opacity<=0||g.geometry.mode==presets::Mode::Mask||g.geometry.screenFixed)continue;
        const double w=g.geometry.width*(g.geometry.shape==presets::Shape::Parallelogram?1+std::abs(g.geometry.shear):1);polygons.push_back(surfaceQuad(i,1,g.geometry.depthOrder,corners(g.plane,w,g.geometry.height)));
    }
    std::vector<Light>markers;
    for(auto light:evaluated.lightStates)if(m.fx.enabled&&light.visible&&resolveLight(light)){const size_t i=markers.size();markers.push_back(light);Plane p;p.position=light.position;p.rotation=camera.rotation;polygons.push_back(surfaceQuad(i,2,0,corners(p,std::max(8.0,light.size),std::max(8.0,light.size))));}
    const auto sorted=orderSurfaces(polygons,camera);
    if(sorted.overflow){++s.shadowFailures;if(!s.occlusionOverflowLogged){s.occlusionOverflowLogged=true;blog(LOG_ERROR,"[SpatialFX] spatial polygon budget exceeded (4096); precise composite stopped");}}
    else s.occlusionOverflowLogged=false;
    for(const auto&piece:sorted.fragments){
        if(piece.kind==1){s.graphics->drawFragment(evaluated.geometries[piece.index],piece,camera,m.width,m.height);continue;}
        if(!fragmentGeometry(s,piece,camera,m.width,m.height))continue;
        if(piece.kind==2){const auto&light=markers[piece.index];vec3param(s.effect,"light_color",light.color);scalar(s.effect,"light_intensity",light.intensity);scalar(s.effect,"light_extent",light.type?1:0);gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);draw(s,s.white,3);continue;}
        const size_t i=piece.index;const auto&l=drawLayers[i];const auto&p=planes[i];auto*texture=textures[i]?textures[i]:raw[i];
        planeParams(s,"plane_",p,widths[i]+2*paddingX[i],heights[i]+2*paddingY[i]);
        vec4param(s.effect,"uv_rect",double(l.cropLeft)/(sourceWidths[i]+2*paddingX[i]),double(l.cropTop)/(sourceHeights[i]+2*paddingY[i]),
                  (widths[i]+2*paddingX[i])/(sourceWidths[i]+2*paddingX[i]),(heights[i]+2*paddingY[i])/(sourceHeights[i]+2*paddingY[i]));
        vec2_set(&texel,1.0f/gs_texture_get_width(texture),1.0f/gs_texture_get_height(texture));gs_effect_set_vec2(gs_effect_get_param_by_name(s.effect,"texel_size"),&texel);
        const double distance=inverseRotate(sub(p.position,camera.position),camera.rotation).z;
        scalar(s.effect,"dof_radius",std::min(20.0,std::abs(distance-m.focusDistance)/std::max(distance,10.0)*(m.fx.enabled?m.aperture:0)*l.focusBlur));
        scalar(s.effect,"receiver_id",double(i+1));scalar(s.effect,"opacity",l.opacity);scalar(s.effect,"ambient",l.receiveLight?ambient:1);
        gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);draw(s,texture,0);
        if(!l.receiveLight)continue;
        for(size_t j=0;j<lightCount;++j){
            const auto&light=lights[j];vec3param(s.effect,"light_position",light.position);vec3param(s.effect,"light_color",light.color);vec3param(s.effect,"shadow_color",light.shadowColor);
            scalar(s.effect,"ambient",light.ambient*ambientScale);scalar(s.effect,"light_intensity",light.intensity);scalar(s.effect,"light_range",light.range);scalar(s.effect,"light_falloff",light.falloff);scalar(s.effect,"light_extent",light.type?light.size*.5:0);
            scalar(s.effect,"soft_radius",light.softness+(light.type?light.size*.5:light.size*.05));
            const bool receives=light.receiverInstances.empty()||std::find(light.receiverInstances.begin(),light.receiverInstances.end(),l.instanceId)!=light.receiverInstances.end();
            const bool hasMask=l.receiveShadow&&light.shadows&&receives&&atlasReady[j];
            scalar(s.effect,"shadow_opacity",hasMask?light.shadowOpacity:0);scalar(s.effect,"shadow_bias",std::max(.5,light.range/65536));
            gs_effect_set_texture(gs_effect_get_param_by_name(s.effect,"shadow_map"),hasMask?gs_texrender_get_texture(s.lightAtlases[j]):s.white);
            scalar(s.effect,"rim_strength",l.rimLight?light.rim:0);scalar(s.effect,"rim_width",light.rimWidth);scalar(s.effect,"rim_softness",light.rimSoftness);
            auto*rimSurface=casterTextures[i]?casterTextures[i]:raw[i];gs_effect_set_texture(gs_effect_get_param_by_name(s.effect,"rim_image"),rimSurface);
            cropParam(s,"rim_crop",l,sourceWidths[i],sourceHeights[i]);
            vec4param(s.effect,"rim_rect",paddingX[i]/(sourceWidths[i]+2*paddingX[i]),paddingY[i]/(sourceHeights[i]+2*paddingY[i]),sourceWidths[i]/(sourceWidths[i]+2*paddingX[i]),sourceHeights[i]/(sourceHeights[i]+2*paddingY[i]));
            struct vec2 rimTexel;vec2_set(&rimTexel,1.0f/gs_texture_get_width(rimSurface),1.0f/gs_texture_get_height(rimSurface));gs_effect_set_vec2(gs_effect_get_param_by_name(s.effect,"rim_texel_size"),&rimTexel);
            gs_blend_function(GS_BLEND_ONE,GS_BLEND_ONE);draw(s,texture,2);
        }
    }
    gs_enable_depth_test(false);
    for(const auto&g:evaluated.geometries)if(g.geometry.screenFixed)s.graphics->draw(g,camera,m.width,m.height);
    gs_load_vertexbuffer(nullptr);gs_set_cull_mode(cull);gs_blend_state_pop();
    if(composite){
        gs_texrender_end(s.composite);gs_blend_state_push();gs_enable_blending(true);gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);flatGeometry(s,m.width,m.height);
        if(!widescreen.enabled){
            auto*vb=gs_vertexbuffer_get_data(s.vertices);for(size_t i=0;i<4;++i){vb->points[i].x=float(m.width*.5+(vb->points[i].x-m.width*.5)*evaluated.outputScaleX);vb->points[i].y=float(m.height*.5+(vb->points[i].y-m.height*.5)*evaluated.outputScaleY);}gs_vertexbuffer_flush(s.vertices);
        }
        vec4param(s.effect,"output_transform",widescreen.enabled?evaluated.outputScaleX:1,widescreen.enabled?evaluated.outputScaleY:1,widescreen.enabled?widescreen.visibleFraction:1,widescreen.transparent?1:0);
        scalar(s.effect,"widescreen_amount",widescreen.enabled?widescreen.amount:0);scalar(s.effect,"opacity",evaluated.outputOpacity);
        draw(s,gs_texrender_get_texture(s.composite),4);gs_load_vertexbuffer(nullptr);gs_blend_state_pop();
    }
    s.fxAllocations.store(s.fx->allocations()+s.graphics->allocations()+s.shadowAllocations);s.fxPasses.store(s.fx->passes()+s.graphics->passes()+s.shadowPasses);s.fxFailures.store(s.fx->failures()+s.graphics->failures()+s.shadowFailures);s.missing.store(missing);s.renders.fetch_add(1);s.renderNanoseconds.fetch_add(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-started).count()));
}

void destroy(void *data){
    auto *s=static_cast<Stage*>(data);auto *snapshot=s->published.exchange(nullptr);
    // OBS has detached this source before destroy; callbacks/readers have completed.
    obs_enter_graphics();for(auto*atlas:s->lightAtlases)gs_texrender_destroy(atlas);s->fx.reset();s->graphics.reset();for(auto &cache:s->cache)gs_texrender_destroy(cache.texture);gs_vertexbuffer_destroy(s->vertices);gs_effect_destroy(s->effect);gs_texture_destroy(s->white);gs_texrender_destroy(s->composite);obs_leave_graphics();
    delete snapshot;for(auto *old:s->retired)delete old;
    blog(LOG_INFO,"[SpatialFX] stage destroyed; renders=%llu cached_texture_allocations=%llu",(unsigned long long)s->renders.load(),(unsigned long long)s->textureAllocations.load());delete s;
}
void loaded(void *data,obs_data_t*){
    auto &s=*static_cast<Stage*>(data);auto *weak=obs_source_get_weak_source(s.owner);
    obs_queue_task(OBS_TASK_UI,[](void *opaque){auto *weak=static_cast<obs_weak_source_t*>(opaque);auto *source=obs_weak_source_get_source(weak);
        if(source&&!obs_source_removed(source)){
            auto *privateSettings=obs_source_get_private_settings(source);auto *saved=obs_data_get_obj(privateSettings,"spatial_fx_model");
            auto *upgraded=saved?modelData(readModel(saved)):stageGetSettings(source);const auto restored=readModel(upgraded);stageApplySettings(source,upgraded);
            obs_data_release(upgraded);obs_data_release(saved);obs_data_release(privateSettings);
            if(restored.documentError.empty())blog(LOG_INFO,"[SpatialFX] private schema7 scene model restored");else blog(LOG_WARNING,"[SpatialFX] saved scene rejected: %s",restored.documentError.c_str());
        }obs_source_release(source);obs_weak_source_release(weak);
    },weak,false);
}
void *create(obs_data_t *settings,obs_source_t *source){
    auto *s=new Stage;
    // Load source text during creation; video_render only compiles cached text.
    char*path=obs_module_file("effects/spatial.effect");char*code=path?os_quick_read_utf8_file(path):nullptr;
    if(code)s->effectSource=code;bfree(code);bfree(path);
    s->owner=source;applySettings(s,settings);auto *privateSettings=obs_source_get_private_settings(source);auto *copy=modelData(readModel(settings));obs_data_set_obj(privateSettings,"spatial_fx_model",copy);obs_data_release(copy);obs_data_release(privateSettings);
    auto *handler=obs_source_get_proc_handler(source);proc_handler_add(handler,"void spatial_fx_get_metrics(out int fx_allocations, out int fx_passes, out int fx_failures, out int renders, out float render_ms)",procMetrics,s);proc_handler_add(handler,"void spatial_fx_set_state(in ptr settings)",procSetState,s);proc_handler_add(handler,"void spatial_fx_get_state(out ptr settings)",procGetState,s);return s;
}
}
obs_data_t *stageGetSettings(obs_source_t *source){
    if(!source||obs_source_removed(source))return obs_data_create();auto *stage=static_cast<Stage*>(obs_obj_get_data(source));if(!stage)return obs_data_create();
    Read read(*stage);if(!read.value)return obs_data_create();auto m=read.value->model;m.timelinePosition=stage->clockPosition.load();m.playing=stage->clockPlaying.load();m.timelinePreview=stage->clockPreview.load();m.playToken=stage->clockToken.load();return modelData(m);
}
void stageApplyClock(obs_source_t*source,double time,bool playing,bool preview,uint64_t token){
    if(!source||obs_source_removed(source)||std::string(obs_source_get_unversioned_id(source))!=stageId)return;auto*s=static_cast<Stage*>(obs_obj_get_data(source));if(!s)return;
    s->clockPosition.store(time);s->clockPlaying.store(playing);s->clockPreview.store(preview);s->clockToken.store(token);
    auto*privateData=obs_source_get_private_settings(source);auto*d=obs_data_get_obj(privateData,"spatial_fx_model");if(d){obs_data_set_double(d,"timeline_position",time);obs_data_set_string(d,"timeline_position_us",std::to_string(toTime(time)).c_str());obs_data_set_bool(d,"timeline_preview",preview);obs_data_set_bool(d,"playing",playing);obs_data_set_int(d,"play_token",int64_t(token));}obs_data_release(d);obs_data_release(privateData);
}
void stageApplySettings(obs_source_t *source,obs_data_t *settings){
    if(!source||obs_source_removed(source)||std::string(obs_source_get_unversioned_id(source))!=stageId)return;
    auto *stage=static_cast<Stage*>(obs_obj_get_data(source));if(!stage)return;
    // Native edits never mutate public context.settings. OBS/WebSocket can traverse
    // that object on worker/video threads without taking the plugin's UI lock.
    // The private model is saved by OBS frontend on UI, then rendered through RCU.
    auto *privateSettings=obs_source_get_private_settings(source);auto *copy=obs_data_create();obs_data_apply(copy,settings);
    obs_data_set_obj(privateSettings,"spatial_fx_model",copy);applySettings(stage,copy);obs_data_release(copy);obs_data_release(privateSettings);
}
void stagePreviewSettings(obs_source_t *source,obs_data_t *settings){
    if(!source||!settings||obs_source_removed(source)||std::string(obs_source_get_unversioned_id(source))!=stageId)return;
    auto*stage=static_cast<Stage*>(obs_obj_get_data(source));if(stage)applySettings(stage,settings);
}
StageStats stageStats(obs_source_t *source){
    if(!source||std::string(obs_source_get_unversioned_id(source))!=stageId)return {};
    auto *s=static_cast<Stage*>(obs_obj_get_data(source));if(!s)return {};
    return {s->renders.load(),s->renderNanoseconds.load(),s->textureAllocations.load(),s->missing.load(),s->timeline.load(),s->ready.load(),s->fxAllocations.load(),s->fxPasses.load(),s->fxFailures.load(),s->effectTime.load()};
}
}
void register_spatial_stage(){
    obs_source_info info{};info.id=spatial::stageId;info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_CUSTOM_DRAW|OBS_SOURCE_CAP_DONT_SHOW_PROPERTIES;
    info.get_name=[](void*){return "Spatial FX Stage · 空间舞台";};info.create=spatial::create;info.destroy=spatial::destroy;info.update=spatial::update;info.load=spatial::loaded;
    info.get_width=[](void *d){return static_cast<spatial::Stage*>(d)->width.load();};info.get_height=[](void *d){return static_cast<spatial::Stage*>(d)->height.load();};info.video_tick=spatial::tick;info.video_render=spatial::render;
    info.enum_active_sources=[](void*d,obs_source_enum_proc_t c,void*p){spatial::enumerate(d,c,p,false);};info.enum_all_sources=[](void*d,obs_source_enum_proc_t c,void*p){spatial::enumerate(d,c,p,true);};
    info.get_properties=[](void*){auto*p=obs_properties_create();obs_properties_add_text(p,"help","请在 OBS Spatial FX 停靠面板管理图层、摄像机、灯光和预设。",OBS_TEXT_INFO);obs_properties_add_int(p,"width","舞台宽度",16,8192,16);obs_properties_add_int(p,"height","舞台高度",16,8192,16);return p;};
    info.get_defaults=[](obs_data_t*d){obs_data_set_default_int(d,"width",1920);obs_data_set_default_int(d,"height",1080);};
    obs_register_source(&info);
}
