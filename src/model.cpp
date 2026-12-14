#include "model.hpp"
#include "animation_io.hpp"
#include "timeline_object.hpp"
#include "scene_evaluator.hpp"
#include "presets/presets.hpp"
#include <algorithm>
#include <cmath>
namespace spatial {
const Layer* generatorOwner(const StageModel& model,const Generator& generator) {
    if(generator.ownerInstanceId.empty())return nullptr;
    const auto it=std::find_if(model.layers.begin(),model.layers.end(),[&](const Layer& layer){return layer.instanceId==generator.ownerInstanceId;});
    return it==model.layers.end()?nullptr:&*it;
}
namespace {
Orbit readOrbit(obs_data_t*d){Orbit o;o.enabled=obs_data_get_bool(d,"orbit_enabled");o.x=obs_data_get_double(d,"orbit_x");o.y=obs_data_get_double(d,"orbit_y");o.z=obs_data_get_double(d,"orbit_z");o.radius=obs_data_has_user_value(d,"orbit_radius")?obs_data_get_double(d,"orbit_radius"):1500;o.yaw=obs_data_get_double(d,"orbit_yaw");o.pitch=obs_data_get_double(d,"orbit_pitch");for(auto*p:{&o.x,&o.y,&o.z,&o.radius,&o.yaw,&o.pitch})if(!std::isfinite(*p))*p=0;o.radius=std::clamp(o.radius,0.0,100000.0);return o;}
void writeOrbit(obs_data_t*d,const Orbit&o){obs_data_set_bool(d,"orbit_enabled",o.enabled);obs_data_set_double(d,"orbit_x",o.x);obs_data_set_double(d,"orbit_y",o.y);obs_data_set_double(d,"orbit_z",o.z);obs_data_set_double(d,"orbit_radius",o.radius);obs_data_set_double(d,"orbit_yaw",o.yaw);obs_data_set_double(d,"orbit_pitch",o.pitch);}
bool has(obs_data_t *d,const char *k){return d&&(obs_data_has_user_value(d,k)||obs_data_has_default_value(d,k));}
double number(obs_data_t *d,const char *k,double fallback,double low,double high){
    const double value=has(d,k)?obs_data_get_double(d,k):fallback;
    return std::isfinite(value)?std::clamp(value,low,high):fallback;
}
bool boolean(obs_data_t *d,const char *k,bool fallback){return has(d,k)?obs_data_get_bool(d,k):fallback;}
Vec3 readVec(obs_data_t *d,const std::string &prefix,Vec3 fallback){
    return {number(d,(prefix+"x").c_str(),fallback.x,-100000,100000),number(d,(prefix+"y").c_str(),fallback.y,-100000,100000),number(d,(prefix+"z").c_str(),fallback.z,-100000,100000)};
}
void writeVec(obs_data_t *d,const std::string &prefix,Vec3 p){
    obs_data_set_double(d,(prefix+"x").c_str(),p.x);obs_data_set_double(d,(prefix+"y").c_str(),p.y);obs_data_set_double(d,(prefix+"z").c_str(),p.z);
}
Camera readCamera(obs_data_t *d){Camera c;c.position=readVec(d,"camera_",c.position);c.rotation=readVec(d,"camera_r",c.rotation);c.fov=number(d,"camera_fov",c.fov,10,140);return c;}
void writeCamera(obs_data_t *d,const Camera &c){writeVec(d,"camera_",c.position);writeVec(d,"camera_r",c.rotation);obs_data_set_double(d,"camera_fov",c.fov);}
}
#include "camera_program_io.inc"
bool lightMatchesLayer(const Light&light,const Layer&layer,bool receiver){
    if(receiver&&!light.receiverInstances.empty())return std::find(light.receiverInstances.begin(),light.receiverInstances.end(),layer.instanceId)!=light.receiverInstances.end();
    const auto&uuid=receiver?light.receiverUuid:light.bindUuid;const auto&scene=receiver?light.receiverSceneUuid:light.bindSceneUuid;const auto item=receiver?light.receiverItemId:light.bindItemId;
    const auto&instance=receiver?light.receiverInstanceId:light.bindInstanceId;
    if(!instance.empty())return instance==layer.instanceId&&(uuid.empty()||uuid==layer.sourceUuid);
    return uuid==layer.sourceUuid&&(scene.empty()||scene==layer.sceneUuid)&&(item==0||item==layer.itemId)&&layer.instanceNumber==1;
}
bool sameSourceItem(const Layer&a,const Layer&b){return a.sourceUuid==b.sourceUuid&&a.sceneUuid==b.sceneUuid&&a.itemId==b.itemId;}
bool sameLayerInstance(const Layer&a,const Layer&b){return sameSourceItem(a,b)&&a.instanceId==b.instanceId;}
std::string layerDisplayName(const Layer&l){return l.label+(l.instanceNumber>1?" · 实例 "+std::to_string(l.instanceNumber):"");}
StageModel readModel(obs_data_t *d){
    StageModel m;
    m.documentVersion=int(obs_data_get_int(d,"schema_version"));
    if(m.documentVersion!=7&&m.documentVersion!=8){
        bool state=false;auto*item=obs_data_first(d);while(item){if(obs_data_item_has_user_value(item)){state=true;obs_data_item_release(&item);break;}obs_data_item_next(&item);}
        if(state){m.documentError=m.documentVersion>8?"工程版本高于当前版本，无法载入":"旧版工程不支持，请重新创建";return m;}m.documentVersion=8;
    }
    if(obs_data_has_user_value(d,"document_error")&&*obs_data_get_string(d,"document_error")){m.documentError=obs_data_get_string(d,"document_error");return m;}
    if(obs_data_has_user_value(d,"keyframes")){m.documentError="旧版动画不支持，请重新创建";return m;}
    const bool migrated=m.documentVersion==7;m.documentVersion=8;
    m.generators=readGenerators(d);m.widescreenEnabled=boolean(d,"widescreen_enabled",false);m.widescreenProgress=number(d,"widescreen_progress",1,0,1);
    if(migrated)m.migrationNotice="已升级到 v3.8.0；移除旧聚光灯FX与雨窗水滴，世界坐标与动画保留。";
    m.width=uint32_t(number(d,"width",m.width,16,8192));m.height=uint32_t(number(d,"height",m.height,16,8192));
    readProgram(d,m.program,m.migrationNotice);
    m.flatImport=boolean(d,"flat_import",false);
    m.camera=readCamera(d);
    m.target=readVec(d,"camera_target_",{});m.lookAtTarget=boolean(d,"camera_look_at",false);m.preview=boolean(d,"preview",true);
    m.animationSpeed=number(d,"animation_speed",1,.05,10);m.animationDuration=number(d,"animation_duration",6,0,9e12);
    m.focusDistance=number(d,"focus_distance",1500,10,100000);m.aperture=number(d,"aperture",0,0,20);
    m.timelinePosition=number(d,"timeline_position",0,0,9e12);m.timelinePreview=boolean(d,"timeline_preview",false);
    m.playing=boolean(d,"playing",false);m.loop=boolean(d,"loop",false);
    m.playToken=uint64_t(number(d,"play_token",0,0,9007199254740991.0));
    m.light.enabled=boolean(d,"light_enabled",m.light.enabled);m.light.shadows=boolean(d,"shadows_enabled",m.light.shadows);
    m.light.position=readVec(d,"light_",m.light.position);
    m.light.color={number(d,"light_red",1,0,1),number(d,"light_green",.9,0,1),number(d,"light_blue",.8,0,1)};
    m.light.shadowColor={number(d,"shadow_red",0,0,1),number(d,"shadow_green",0,0,1),number(d,"shadow_blue",0,0,1)};
    m.light.intensity=number(d,"light_intensity",m.light.intensity,0,10);m.light.range=number(d,"light_range",m.light.range,10,100000);
    m.light.ambient=number(d,"light_ambient",m.light.ambient,0,2);m.light.shadowOpacity=number(d,"shadow_opacity",m.light.shadowOpacity,0,1);m.light.receiverZ=number(d,"receiver_z",m.light.receiverZ,-100000,100000);
    m.light.type=int(number(d,"light_type",0,0,2));m.light.size=number(d,"light_size",60,0,2000);m.light.falloff=number(d,"light_falloff",2,.1,8);m.light.softness=number(d,"light_softness",15,0,300);m.light.rim=number(d,"light_rim",1,0,5);
    m.light.rotation=readVec(d,"light_rotation_",{});m.light.target=readVec(d,"light_target_",{});m.light.beamColor=readVec(d,"beam_color_",m.light.beamColor);for(double*p:{&m.light.beamColor.x,&m.light.beamColor.y,&m.light.beamColor.z})*p=std::clamp(*p,0.,1.);
    m.light.targetInstanceId=obs_data_get_string(d,"light_target_instance");m.light.targetEnabled=boolean(d,"light_target_enabled",false);m.light.coneLinked=boolean(d,"light_cone_linked",true);m.light.beamEnabled=boolean(d,"light_beam_enabled",false);
    m.light.coneX=number(d,"light_cone_x",35,1,178);m.light.coneY=number(d,"light_cone_y",35,1,178);m.light.coneRotation=number(d,"light_cone_rotation",0,-36000,36000);m.light.coneSoftness=number(d,"light_cone_softness",.25,0,1);
    m.light.beamDensity=number(d,"light_beam_density",.12,0,4);m.light.beamSoftness=number(d,"light_beam_softness",.5,0,1);m.light.beamLength=number(d,"light_beam_length",1800,0,100000);
    m.light.rimWidth=number(d,"light_rim_width",8,.01,100);m.light.rimSoftness=number(d,"light_rim_softness",.65,0,1);
    m.light.visible=boolean(d,"light_visible",false);m.light.bindUuid=obs_data_get_string(d,"light_bind");m.light.receiverUuid=obs_data_get_string(d,"receiver_uuid");
    m.light.bindSceneUuid=obs_data_get_string(d,"light_bind_scene");m.light.receiverSceneUuid=obs_data_get_string(d,"receiver_scene");m.light.bindItemId=obs_data_get_int(d,"light_bind_item");m.light.receiverItemId=obs_data_get_int(d,"receiver_item");
    m.light.bindInstanceId=obs_data_get_string(d,"light_bind_instance");m.light.receiverInstanceId=obs_data_get_string(d,"receiver_instance");
    auto*receivers=obs_data_get_array(d,"receiver_instances");if(receivers)for(size_t i=0;i<obs_data_array_count(receivers);++i){auto*entry=obs_data_array_item(receivers,i);std::string id=obs_data_get_string(entry,"instance_id");if(!id.empty()&&std::find(m.light.receiverInstances.begin(),m.light.receiverInstances.end(),id)==m.light.receiverInstances.end())m.light.receiverInstances.push_back(id);obs_data_release(entry);}obs_data_array_release(receivers);
    if(has(d,"light_label"))m.light.label=obs_data_get_string(d,"light_label");
    m.light.instanceId=obs_data_get_string(d,"light_instance_id");if(m.light.instanceId.empty())m.light.instanceId="main-light";
    m.light.present=boolean(d,"light_present",m.light.enabled||m.light.visible);
    m.light.locked=boolean(d,"light_locked",false);auto*lightAnimation=obs_data_get_obj(d,"light_animation");m.light.animation=readParameterAnimation(lightAnimation);obs_data_release(lightAnimation);
    auto *extra=obs_data_get_array(d,"extra_lights");
    if(extra)for(size_t n=0;n<std::min(size_t(3),obs_data_array_count(extra));++n){auto*entry=obs_data_array_item(extra,n);
        // Additional emitter objects do not recurse through nested emitter arrays.
        auto*clean=obs_data_create();obs_data_apply(clean,entry);obs_data_erase(clean,"extra_lights");m.extraLights.push_back(readModel(clean).light);obs_data_release(clean);obs_data_release(entry);}
    obs_data_array_release(extra);
    for(size_t i=0;i<m.extraLights.size();++i){auto&l=m.extraLights[i];l.present=true;if(l.instanceId==m.light.instanceId||std::any_of(m.extraLights.begin(),m.extraLights.begin()+i,[&](const Light&a){return a.instanceId==l.instanceId;}))m.documentError="灯光实例 ID 重复";}

    m.fx.enabled=boolean(d,"fx_enabled",false);m.fx.exposure=number(d,"fx_exposure",0,-5,5);m.fx.saturation=number(d,"fx_saturation",1,0,3);m.fx.vignette=number(d,"fx_vignette",0,0,1);
    auto *layers=obs_data_get_array(d,"layers");
    if(layers)for(size_t i=0;i<std::min(size_t(32),obs_data_array_count(layers));++i){
        obs_data_t *item=obs_data_array_item(layers,i);Layer l;
        if(obs_data_has_user_value(item,"motion"))m.documentError="旧版动画不支持，请重新创建";
        l.sourceUuid=obs_data_get_string(item,"uuid");l.sceneUuid=obs_data_get_string(item,"scene_uuid");l.label=obs_data_get_string(item,"label");l.itemId=obs_data_get_int(item,"item_id");l.fx=readFxStack(item);
        l.instanceId=obs_data_get_string(item,"instance_id");l.instanceNumber=int(number(item,"instance_number",1,1,1000000));
        if(l.instanceId.empty()||std::any_of(m.layers.begin(),m.layers.end(),[&](const Layer&prior){return prior.instanceId==l.instanceId;})){
            m.documentError="图层实例 ID 为空或重复";
        }
        auto&a=l.assembly;const int role=int(obs_data_get_int(item,"surface_role"));if(role<0||role>int(SurfaceRole::Insert))m.documentError="装配用途无效";else a.role=SurfaceRole(role);
        a.parentInstanceId=obs_data_get_string(item,"parent_instance_id");a.maintainConnection=boolean(item,"maintain_connection",true);a.coverTexture=boolean(item,"cover_texture",true);
        a.facing.enabled=boolean(item,"camera_facing",false);a.facing.pitch=boolean(item,"facing_pitch",true);a.facing.yaw=boolean(item,"facing_yaw",true);a.facing.roll=boolean(item,"facing_roll",false);
        auto raw=[&](const char*key,double fallback){return has(item,key)?obs_data_get_double(item,key):fallback;};a.anchorU=raw("anchor_u",.5);a.anchorV=raw("anchor_v",1);a.depth=raw("assembly_depth",0);a.worldWidth=raw("world_width",0);a.worldHeight=raw("world_height",0);
        if(!a.maintainConnection&&!a.parentInstanceId.empty())m.documentError="一次对齐关系不能保存持续父级绑定";
        const char*space=obs_data_get_string(item,"animation_space");const std::string expected=a.role==SurfaceRole::Insert&&!a.parentInstanceId.empty()?"floor_local":"world";if(*space&&expected!=space)m.documentError="动画坐标空间与装配关系不一致";
        l.plane.position=readVec(item,"",{});l.plane.rotation=readVec(item,"r",{});
        l.plane.scaleX=number(item,"sx",1,-100,100);l.plane.scaleY=number(item,"sy",1,-100,100);
        if(std::abs(l.plane.scaleX)<.001)l.plane.scaleX=.001;if(std::abs(l.plane.scaleY)<.001)l.plane.scaleY=.001;
        l.enabled=boolean(item,"enabled",true);l.receiveLight=boolean(item,"receive_light",true);l.castShadow=boolean(item,"cast_shadow",true);l.receiveShadow=boolean(item,"receive_shadow",true);l.rimLight=boolean(item,"rim_light",true);
        l.material.enabled=boolean(item,"material_enabled",false);l.material.invert=boolean(item,"material_invert",false);
        l.material.strength=number(item,"material_strength",1,0,5);l.material.detail=number(item,"material_detail",1,0,4);l.material.smoothing=number(item,"material_smoothing",2,0,16);l.material.roughness=number(item,"material_roughness",.6,.02,1);l.material.specular=number(item,"material_specular",.25,0,4);l.material.contour=number(item,"material_contour",1,0,4);l.material.luminance=number(item,"material_luminance",.35,0,4);
        l.perspective=1;l.focusBlur=number(item,"focus_blur",1,0,4);l.depthOrder=int(number(item,"depth_order",0,-1000,1000));
        l.cropLeft=int(number(item,"crop_left",0,0,8192));l.cropRight=int(number(item,"crop_right",0,0,8192));l.cropTop=int(number(item,"crop_top",0,0,8192));l.cropBottom=int(number(item,"crop_bottom",0,0,8192));
        l.boundsWidth=number(item,"bounds_width",0,0,100000);l.boundsHeight=number(item,"bounds_height",0,0,100000);l.boundsType=int(number(item,"bounds_type",0,0,6));
        l.followSourceSize=boolean(item,"follow_source_size",false);l.importWidth=number(item,"import_width",0,0,100000);l.importHeight=number(item,"import_height",0,0,100000);
        auto&t=l.importTransform;t.scaleX=number(item,"source_sx",1,-100,100);t.scaleY=number(item,"source_sy",1,-100,100);t.alignment=int(number(item,"source_alignment",5,0,15));t.boundsAlignment=int(number(item,"bounds_alignment",0,0,15));t.cropToBounds=boolean(item,"crop_to_bounds",false);t.boundsWidth=l.boundsWidth;t.boundsHeight=l.boundsHeight;t.boundsType=l.boundsType;t.left=l.cropLeft;t.right=l.cropRight;t.top=l.cropTop;t.bottom=l.cropBottom;
        l.hasDefault=boolean(item,"has_default",false);l.defaultPlane.position=readVec(item,"default_",l.plane.position);l.defaultPlane.rotation=readVec(item,"default_r",l.plane.rotation);l.defaultPlane.scaleX=number(item,"default_sx",l.plane.scaleX,-100,100);l.defaultPlane.scaleY=number(item,"default_sy",l.plane.scaleY,-100,100);
        l.animation=readParameterAnimation(item);l.orbit=readOrbit(item);l.locked=boolean(item,"animation_locked",false);l.defaultOpacity=number(item,"default_opacity",number(item,"opacity",1,0,1),0,1);l.opacity=number(item,"opacity",1,0,1);l.visible=boolean(item,"visible",true);l.originalVisible=boolean(item,"original_visible",true);
        if(!l.sourceUuid.empty())m.layers.push_back(std::move(l));obs_data_release(item);
    }
    obs_data_array_release(layers);
    m.generators.erase(std::remove_if(m.generators.begin(),m.generators.end(),[&](const Generator& g){
        return !g.ownerInstanceId.empty()&&!generatorOwner(m,g);
    }),m.generators.end());
    m.mediaUuid=obs_data_get_string(d,"media_uuid");m.mediaLinked=boolean(d,"media_linked",false);m.mediaOffset=number(d,"media_offset",0,-100000,100000);m.cameraAnimation=readParameterAnimation(d);m.cameraOrbit=readOrbit(d);m.cameraLocked=boolean(d,"animation_locked",false);
    auto*composite=obs_data_get_obj(d,"composite");m.compositeAnimation=readParameterAnimation(composite);m.compositeLocked=boolean(composite,"animation_locked",false);m.outputScaleX=number(composite,"sx",1,-100,100);m.outputScaleY=number(composite,"sy",1,-100,100);m.outputOpacity=number(composite,"opacity",1,0,1);obs_data_release(composite);
    m.widescreenGroup=boolean(d,"widescreen_group",true);
    m.widescreenAttached=boolean(d,"widescreen_attached",m.widescreenEnabled);
    m.widescreenLocked=boolean(d,"widescreen_locked",m.compositeLocked&&m.widescreenAttached);
    if(auto key=m.compositeAnimation.extract("widescreenProgress");!key.empty()){
        m.widescreenAttached=true;m.widescreenAnimation.insert(std::move(key));
    }
    m.autoKey=boolean(d,"auto_key",false);m.keyPositionsLocked=boolean(d,"key_positions_locked",false);
    if(has(d,"timeline_position_us")){try{m.timelinePosition=toSeconds(std::max(int64_t(0),std::stoll(obs_data_get_string(d,"timeline_position_us"))));}catch(...){}}
    presets::readPresets(m,d);
    if(!m.motionBlocks.empty())m.documentError="旧版动画不支持，请重新创建";
    std::vector<AssemblyInput> bindings;for(const auto&l:m.layers){AssemblyInput a;a.instanceId=l.instanceId;a.binding=l.assembly;bindings.push_back(a);}if(auto error=validateAssembly(bindings);!error.empty())m.documentError=error;
    for(const auto&s:evaluateSceneAt(m,0,{},false).surfaces)if(!s.valid){m.documentError=s.error;break;}
    m.animationDuration=toSeconds(contentEnd(m));
    sanitizeObjectAnimations(m);
    if(migrated){
      const auto migrationScene=evaluateSceneAt(m,0,{},false);bool filmMigrated=false;
      for(size_t layerIndex=0;layerIndex<m.layers.size();++layerIndex){auto&layer=m.layers[layerIndex];
        const double localWidth=layerIndex<migrationScene.surfaces.size()?migrationScene.surfaces[layerIndex].width:std::max(1.0,layer.importWidth);
        const double localHeight=layerIndex<migrationScene.surfaces.size()?migrationScene.surfaces[layerIndex].height:std::max(1.0,layer.importHeight);
        for(auto&f:layer.fx.effects){
          if(f.id=="FX13.1"&&fxEnabled(layer.fx,f)&&!filmMigrated){m.widescreenEnabled=true;m.widescreenProgress=1;filmMigrated=true;if(f.values[0]>.5)m.migrationNotice+=" 旧透明裁切已改为黑边。";if(!f.animation.empty()||std::abs(f.strength-1)>1e-8)m.migrationNotice+=" 旧21:9混合与透明模式动画不能等价为几何切入，已采用完整黑边。";}
          GeneratorType type=GeneratorType::Rain;bool generated=true;if(f.id=="FX07.1")type=GeneratorType::Cloud;else if(f.id=="FX07.20")type=GeneratorType::Sea;else if(f.id=="FX07.4")type=GeneratorType::Fire;else if(f.id=="FX07.5")type=GeneratorType::Ember;else if(f.id=="FX07.6")type=GeneratorType::Fireworks;else generated=false;if(!generated)continue;
          if(m.generators.size()>=16){m.migrationNotice+=" 生成器数量达到16，"+f.id+"未创建；请保留升级前备份。";continue;}
          auto g=makeGenerator(type);g.id="migrated-"+layer.instanceId+"-"+f.instanceId;g.targetInstanceId=layer.instanceId;g.enabled=fxEnabled(layer.fx,f);g.locked=f.locked||layer.locked;g.side=GeneratorSide::Front;g.width=localWidth;g.height=localHeight;g.color=f.color;g.color2=f.color2;
          const auto*definition=fxDefinition(f.id);auto oldValue=[&](const std::string&key,double fallback){for(size_t n=0;definition&&n<definition->parameters.size()&&n<f.values.size();++n)if(definition->parameters[n].key==key)return f.values[n];return fallback;};
          struct Mapping {std::string target;double factor=1,offset=0;};std::map<std::string,Mapping>mapping={
            {"color.r",{"colorR"}},{"color.g",{"colorG"}},{"color.b",{"colorB"}},{"color2.r",{"color2R"}},{"color2.g",{"color2G"}},{"color2.b",{"color2B"}}};
          if(type==GeneratorType::Cloud){mapping["scale"]={"detail"};mapping["coverage"]={"density",2};mapping["speed"]={"speed",1250};m.migrationNotice+=" 流云算法已更新，云量与速度按新单位近似换算；旧云边柔和度没有等价项。";}
          if(type==GeneratorType::Sea){mapping["frequency"]={"detail",.08};mapping["amplitude"]={"wave",.035};mapping["speed"]={"speed",100};m.migrationNotice+=" 海面波纹与速度按新单位近似换算；旧海平线、天空和独立反光没有等价项。";}
          if(type==GeneratorType::Fire){mapping["detail"]={"detail"};mapping["speed"]={"speed",100};mapping["intensity"]={"brightness"};mapping["height"]={"height",localHeight};
            // Old fx07 used tint for the inner core and tint2 for the outer flame.
            g.color=f.color2;g.color2=f.color;mapping["color.r"]={"color2R"};mapping["color.g"]={"color2G"};mapping["color.b"]={"color2B"};mapping["color2.r"]={"colorR"};mapping["color2.g"]={"colorG"};mapping["color2.b"]={"colorB"};g.plane.position.y=localHeight*(1-oldValue("height",1))*.5;m.migrationNotice+=" 火焰高度保持底部对齐，速度按新单位近似换算。";}
          if(type==GeneratorType::Ember){mapping["count"]={"count"};mapping["size"]={"size"};mapping["seed"]={"seed"};mapping["speed"]={"speed",localHeight*1.2};mapping["drift"]={"sway",localWidth};m.migrationNotice+=" 余烬速度与飘动按范围近似换算；旧光晕强度没有等价项。";}
          if(type==GeneratorType::Fireworks){const double rate=std::max(.05,oldValue("speed",.4));mapping["size"]={"size"};mapping["seed"]={"seed"};mapping["radius"]={"speed",localHeight*rate};mapping["gravity"]={"gravity",2*localHeight*rate*rate};g.values["count"]=24;g.values["lifetime"]=1/rate;m.migrationNotice+=" 烟花周期与飞散范围按初值近似换算；旧彩色比例与循环速度动画没有等价项。";}
          for(const auto&entry:mapping){if(entry.first.rfind("color",0)==0)continue;const double value=oldValue(entry.first,0);setGeneratorValue(g,entry.second.target,value*entry.second.factor+entry.second.offset);}
          const double oldOpacity=oldValue("opacity",1);g.opacity=std::clamp(f.strength*oldOpacity,0.0,1.0);
          auto animated=[&](const char*key){auto it=f.animation.find(key);return it!=f.animation.end()&&it->second.enabled&&!it->second.keys().empty();};
          mapping["strength"]={"opacity",oldOpacity};mapping["opacity"]={"opacity",f.strength};
          auto transfer=[&](const Curve&source,const Mapping&entry){Curve result=source;const Parameter*meta=nullptr;for(const auto&p:generatorParameters(g.type))if(entry.target==p.id){meta=&p;break;}if(!meta)return;for(auto key:source.keys()){key.value=std::clamp(key.value*entry.factor+entry.offset,meta->minimum,meta->maximum);if(key.outAbsolute)key.outY=key.outY*entry.factor+entry.offset;if(key.inAbsolute)key.inY=key.inY*entry.factor+entry.offset;result.put(key);}g.animation[entry.target]=std::move(result);};
          for(const auto&track:f.animation){const auto it=mapping.find(track.first);if(it==mapping.end()){m.migrationNotice+=" "+f.id+" 的 "+track.first+" 动画没有等价项。";continue;}if(track.first=="strength"&&animated("opacity")){m.migrationNotice+=" "+f.id+" 的混合与透明度叠乘动画未等价合并，保留透明度轨。";continue;}transfer(track.second,it->second);if(type==GeneratorType::Fire&&track.first=="height")transfer(track.second,{"y",-localHeight*.5,localHeight*.5});}
          m.generators.push_back(std::move(g));
        }
        layer.fx.effects.erase(std::remove_if(layer.fx.effects.begin(),layer.fx.effects.end(),[](const auto&f){return f.id=="FX13.1"||f.id=="FX07.1"||f.id=="FX07.20"||f.id=="FX07.4"||f.id=="FX07.5"||f.id=="FX07.6";}),layer.fx.effects.end());
      }
    }
    m.animationDuration=toSeconds(contentEnd(m));
    // Preserve an old short camera move over the entire original stage. Do not
    // turn a static scene into a timed show or change the flat-import policy.
    if(!has(d,"camera_program")&&obs_data_has_user_value(d,"schema_version")){
        auto&p=m.program;p.shots.front().cycle=0;
        const auto originalEnd=contentEnd(m);
        if(lastTime(m.cameraAnimation)>0&&originalEnd>=1000&&originalEnd<=86400000000LL){
            p.legacyTrack=p.place({1,0,originalEnd});p.cursor=std::min(originalEnd,toTime(m.timelinePosition));
            p.playing=m.playing;m.animationDuration=toSeconds(contentEnd(m));
        }
        m.migrationNotice+=" 已保留原单机位构图和空间层序。建议另存为 v3.9.0 工程。";
    }
    if(m.flatImport)m.syncRowPriorities();
    return m;
}
void writeModel(const StageModel &input,obs_data_t *d){
    const StageModel &m=input;
    writeProgram(d,m.program);
    obs_data_set_bool(d,"flat_import",m.flatImport);
    presets::writePresets(m,d);
    for(const char *name:{"legacy_playback_end","use_legacy_playback_range","keyframes","legacy_motion_backup","motion_migration_error","motion_migration_failed","perspective"})obs_data_erase(d,name);
    if(m.documentError.empty())obs_data_erase(d,"document_error");else obs_data_set_string(d,"document_error",m.documentError.c_str());
    obs_data_set_bool(d,"auto_key",m.autoKey);obs_data_set_bool(d,"key_positions_locked",m.keyPositionsLocked);
    writeGenerators(d,m.generators);obs_data_set_bool(d,"widescreen_group",m.widescreenGroup);obs_data_set_bool(d,"widescreen_attached",m.hasWidescreen());obs_data_set_bool(d,"widescreen_locked",m.widescreenLocked);obs_data_set_bool(d,"widescreen_enabled",m.widescreenEnabled);obs_data_set_double(d,"widescreen_progress",m.widescreenProgress);
    obs_data_set_string(d,"media_uuid",m.mediaUuid.c_str());obs_data_set_bool(d,"media_linked",m.mediaLinked);obs_data_set_double(d,"media_offset",m.mediaOffset);obs_data_set_int(d,"schema_version",8);obs_data_set_bool(d,"fx_enabled",m.fx.enabled);
    writeParameterAnimation(d,m.cameraAnimation);writeOrbit(d,m.cameraOrbit);obs_data_set_bool(d,"animation_locked",m.cameraLocked);
    auto*composite=obs_data_create();auto tracks=m.compositeAnimation;tracks.insert(m.widescreenAnimation.begin(),m.widescreenAnimation.end());writeParameterAnimation(composite,tracks);obs_data_set_bool(composite,"animation_locked",m.compositeLocked);obs_data_set_double(composite,"sx",m.outputScaleX);obs_data_set_double(composite,"sy",m.outputScaleY);obs_data_set_double(composite,"opacity",m.outputOpacity);obs_data_set_obj(d,"composite",composite);obs_data_release(composite);
    obs_data_set_string(d,"timeline_position_us",std::to_string(toTime(m.timelinePosition)).c_str());obs_data_set_double(d,"timeline_position",m.timelinePosition);obs_data_set_bool(d,"timeline_preview",m.timelinePreview);
    obs_data_set_double(d,"light_rim_width",m.light.rimWidth);obs_data_set_double(d,"light_rim_softness",m.light.rimSoftness);
    writeVec(d,"camera_target_",m.target);obs_data_set_bool(d,"camera_look_at",m.lookAtTarget);obs_data_set_bool(d,"preview",m.preview);
    obs_data_set_double(d,"animation_speed",m.animationSpeed);obs_data_set_double(d,"animation_duration",m.animationDuration);obs_data_set_double(d,"focus_distance",m.focusDistance);obs_data_set_double(d,"aperture",m.aperture);
    obs_data_set_int(d,"light_type",m.light.type);obs_data_set_double(d,"light_size",m.light.size);obs_data_set_double(d,"light_falloff",m.light.falloff);obs_data_set_double(d,"light_softness",m.light.softness);obs_data_set_double(d,"light_rim",m.light.rim);
    writeVec(d,"light_rotation_",m.light.rotation);writeVec(d,"light_target_",m.light.target);writeVec(d,"beam_color_",m.light.beamColor);obs_data_set_string(d,"light_target_instance",m.light.targetInstanceId.c_str());obs_data_set_bool(d,"light_target_enabled",m.light.targetEnabled);obs_data_set_bool(d,"light_cone_linked",m.light.coneLinked);obs_data_set_bool(d,"light_beam_enabled",m.light.beamEnabled);
    obs_data_set_double(d,"light_cone_x",m.light.coneX);obs_data_set_double(d,"light_cone_y",m.light.coneY);obs_data_set_double(d,"light_cone_rotation",m.light.coneRotation);obs_data_set_double(d,"light_cone_softness",m.light.coneSoftness);obs_data_set_double(d,"light_beam_density",m.light.beamDensity);obs_data_set_double(d,"light_beam_softness",m.light.beamSoftness);obs_data_set_double(d,"light_beam_length",m.light.beamLength);
    obs_data_set_bool(d,"light_visible",m.light.visible);obs_data_set_string(d,"light_bind",m.light.bindUuid.c_str());obs_data_set_string(d,"receiver_uuid",m.light.receiverUuid.c_str());obs_data_set_string(d,"light_label",m.light.label.c_str());
    obs_data_set_string(d,"light_bind_scene",m.light.bindSceneUuid.c_str());obs_data_set_string(d,"receiver_scene",m.light.receiverSceneUuid.c_str());obs_data_set_int(d,"light_bind_item",m.light.bindItemId);obs_data_set_int(d,"receiver_item",m.light.receiverItemId);
    obs_data_set_string(d,"light_bind_instance",m.light.bindInstanceId.c_str());obs_data_set_string(d,"receiver_instance",m.light.receiverInstanceId.c_str());
    auto*receivers=obs_data_array_create();for(const auto&id:m.light.receiverInstances){auto*entry=obs_data_create();obs_data_set_string(entry,"instance_id",id.c_str());obs_data_array_push_back(receivers,entry);obs_data_release(entry);}obs_data_set_array(d,"receiver_instances",receivers);obs_data_array_release(receivers);
    obs_data_set_string(d,"light_instance_id",m.light.instanceId.c_str());obs_data_set_bool(d,"light_present",m.light.present);obs_data_set_bool(d,"light_locked",m.light.locked);
    auto*lightAnimation=obs_data_create();writeParameterAnimation(lightAnimation,m.light.animation);obs_data_set_obj(d,"light_animation",lightAnimation);obs_data_release(lightAnimation);
    auto*extra=obs_data_array_create();for(const auto&light:m.extraLights){StageModel single;single.light=light;auto*item=modelData(single);obs_data_erase(item,"extra_lights");obs_data_array_push_back(extra,item);obs_data_release(item);}obs_data_set_array(d,"extra_lights",extra);obs_data_array_release(extra);obs_data_set_int(d,"width",m.width);obs_data_set_int(d,"height",m.height);writeCamera(d,m.camera);
    obs_data_set_bool(d,"playing",m.playing);obs_data_set_bool(d,"loop",m.loop);obs_data_set_int(d,"play_token",int64_t(m.playToken));
    obs_data_set_bool(d,"light_enabled",m.light.enabled);obs_data_set_bool(d,"shadows_enabled",m.light.shadows);writeVec(d,"light_",m.light.position);
    obs_data_set_double(d,"light_red",m.light.color.x);obs_data_set_double(d,"light_green",m.light.color.y);obs_data_set_double(d,"light_blue",m.light.color.z);
    obs_data_set_double(d,"light_intensity",m.light.intensity);obs_data_set_double(d,"light_range",m.light.range);obs_data_set_double(d,"light_ambient",m.light.ambient);obs_data_set_double(d,"shadow_opacity",m.light.shadowOpacity);obs_data_set_double(d,"receiver_z",m.light.receiverZ);
    obs_data_set_double(d,"shadow_red",m.light.shadowColor.x);obs_data_set_double(d,"shadow_green",m.light.shadowColor.y);obs_data_set_double(d,"shadow_blue",m.light.shadowColor.z);
    obs_data_set_double(d,"fx_exposure",m.fx.exposure);obs_data_set_double(d,"fx_saturation",m.fx.saturation);obs_data_set_double(d,"fx_vignette",m.fx.vignette);
    auto *layers=obs_data_array_create();
    for(size_t row=0;row<m.layers.size();++row){const auto &l=m.layers[row];auto *item=obs_data_create();obs_data_set_string(item,"uuid",l.sourceUuid.c_str());obs_data_set_string(item,"scene_uuid",l.sceneUuid.c_str());obs_data_set_string(item,"label",l.label.c_str());obs_data_set_int(item,"item_id",l.itemId);writeVec(item,"",l.plane.position);writeVec(item,"r",l.plane.rotation);obs_data_set_double(item,"sx",l.plane.scaleX);obs_data_set_double(item,"sy",l.plane.scaleY);obs_data_set_double(item,"opacity",l.opacity);obs_data_set_bool(item,"visible",l.visible);obs_data_set_bool(item,"original_visible",l.originalVisible);obs_data_set_bool(item,"enabled",l.enabled);obs_data_set_bool(item,"receive_light",l.receiveLight);obs_data_set_bool(item,"cast_shadow",l.castShadow);obs_data_set_bool(item,"receive_shadow",l.receiveShadow);obs_data_set_bool(item,"rim_light",l.rimLight);
        obs_data_set_bool(item,"material_enabled",l.material.enabled);obs_data_set_bool(item,"material_invert",l.material.invert);obs_data_set_double(item,"material_strength",l.material.strength);obs_data_set_double(item,"material_detail",l.material.detail);obs_data_set_double(item,"material_smoothing",l.material.smoothing);obs_data_set_double(item,"material_roughness",l.material.roughness);obs_data_set_double(item,"material_specular",l.material.specular);obs_data_set_double(item,"material_contour",l.material.contour);obs_data_set_double(item,"material_luminance",l.material.luminance);
        const auto&a=l.assembly;obs_data_set_int(item,"surface_role",int(a.role));obs_data_set_string(item,"parent_instance_id",a.parentInstanceId.c_str());obs_data_set_bool(item,"maintain_connection",a.maintainConnection);obs_data_set_bool(item,"cover_texture",a.coverTexture);obs_data_set_double(item,"anchor_u",a.anchorU);obs_data_set_double(item,"anchor_v",a.anchorV);obs_data_set_double(item,"assembly_depth",a.depth);obs_data_set_double(item,"world_width",a.worldWidth);obs_data_set_double(item,"world_height",a.worldHeight);obs_data_set_string(item,"animation_space",a.role==SurfaceRole::Insert&&!a.parentInstanceId.empty()?"floor_local":"world");
        obs_data_set_bool(item,"camera_facing",a.facing.enabled);obs_data_set_bool(item,"facing_pitch",a.facing.pitch);obs_data_set_bool(item,"facing_yaw",a.facing.yaw);obs_data_set_bool(item,"facing_roll",a.facing.roll);
        obs_data_set_double(item,"focus_blur",l.focusBlur);obs_data_set_int(item,"depth_order",m.flatImport?m.rowPriority(row):l.depthOrder);obs_data_set_int(item,"crop_left",l.cropLeft);obs_data_set_int(item,"crop_right",l.cropRight);obs_data_set_int(item,"crop_top",l.cropTop);obs_data_set_int(item,"crop_bottom",l.cropBottom);
        obs_data_set_double(item,"bounds_width",l.boundsWidth);obs_data_set_double(item,"bounds_height",l.boundsHeight);obs_data_set_int(item,"bounds_type",l.boundsType);
        obs_data_set_bool(item,"follow_source_size",l.followSourceSize);obs_data_set_double(item,"import_width",l.importWidth);obs_data_set_double(item,"import_height",l.importHeight);obs_data_set_double(item,"source_sx",l.importTransform.scaleX);obs_data_set_double(item,"source_sy",l.importTransform.scaleY);obs_data_set_int(item,"source_alignment",l.importTransform.alignment);obs_data_set_int(item,"bounds_alignment",l.importTransform.boundsAlignment);obs_data_set_bool(item,"crop_to_bounds",l.importTransform.cropToBounds);
        obs_data_set_bool(item,"has_default",l.hasDefault);writeVec(item,"default_",l.defaultPlane.position);writeVec(item,"default_r",l.defaultPlane.rotation);obs_data_set_double(item,"default_sx",l.defaultPlane.scaleX);obs_data_set_double(item,"default_sy",l.defaultPlane.scaleY);
        writeFxStack(item,l.fx);obs_data_set_string(item,"instance_id",l.instanceId.c_str());obs_data_set_int(item,"instance_number",l.instanceNumber);writeParameterAnimation(item,l.animation);writeOrbit(item,l.orbit);obs_data_set_bool(item,"animation_locked",l.locked);obs_data_set_double(item,"default_opacity",l.defaultOpacity);obs_data_array_push_back(layers,item);obs_data_release(item);}obs_data_set_array(d,"layers",layers);obs_data_array_release(layers);
}
obs_data_t *modelData(const StageModel &m){auto *d=obs_data_create();writeModel(m,d);return d;}
}

