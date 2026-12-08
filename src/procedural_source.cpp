#include "procedural_source.hpp"
#include "animation_io.hpp"
#include <atomic>
#include <iomanip>
#include <random>
#include <set>
#include <sstream>
namespace spatial {
namespace {
constexpr const char*ids[]={"rain","snow","sakura","confetti","dust","ember","fireworks","fire","cloud","sea","cross_sparkle","bokeh","neon_heart"};
constexpr const char*labels[]={"落雨","落雪","樱花花瓣","七彩彩带","空间浮尘","余烬火星","烟花","独立火焰","流云","程序海面","十字闪光","散光灯","霓虹心形"};
static_assert(std::size(ids)==kGeneratorTypeCount && std::size(labels)==kGeneratorTypeCount);
int typeIndex(GeneratorType t){return std::clamp(int(t),0,kGeneratorTypeCount-1);}
std::string newId(){static std::atomic<uint64_t>sequence{0};static const uint64_t salt=[](){std::random_device random;return (uint64_t(random())<<32)^random();}();std::ostringstream s;s<<"generator-"<<std::hex<<std::setfill('0')<<std::setw(16)<<salt<<'-'<<std::setw(16)<<++sequence;return s.str();}
double finiteClamp(double value,double fallback,double low,double high){return std::clamp(std::isfinite(value)?value:fallback,low,high);}
const Parameter*meta(GeneratorType type,const std::string&key){for(const auto&p:generatorParameters(type))if(key==p.id)return &p;return nullptr;}
Vec3 unit(Vec3 p,Vec3 fallback={0,0,1}){double n=std::sqrt(dot(p,p));return std::isfinite(n)&&n>1e-10?multiply(p,1/n):fallback;}
}
const char*generatorTypeId(GeneratorType t){return ids[typeIndex(t)];}
const char*generatorTypeLabel(GeneratorType t){return labels[typeIndex(t)];}
const std::vector<Parameter>&generatorParameters(GeneratorType type){
 static const std::array<std::vector<Parameter>,kGeneratorTypeCount>table=[](){std::array<std::vector<Parameter>,kGeneratorTypeCount> result;
  for(int i=0;i<kGeneratorTypeCount;++i){auto&v=result[size_t(i)];
   v={{"x","位置 X",-100000,100000,-2000,2000},{"y","位置 Y",-100000,100000,-2000,2000},{"z","位置 Z",-100000,100000,-2000,2000},
    {"rx","俯仰 X°",-100000,100000,-360,360},{"ry","偏航 Y°",-100000,100000,-360,360},{"rz","翻滚 Z°",-100000,100000,-360,360},
    {"sx","水平缩放",-100,100,-3,3},{"sy","垂直缩放",-100,100,-3,3},
    {"width","生成范围宽度",1,100000,1,3000},{"height","生成范围高度",1,100000,1,2000},
    {"opacity","透明度",0,1,0,1},{"frontRatio","前方比例",0,1,0,1},
    {"colorR","主色 R",0,1,0,1},{"colorG","主色 G",0,1,0,1},{"colorB","主色 B",0,1,0,1},
    {"color2R","辅色 R",0,1,0,1},{"color2G","辅色 G",0,1,0,1},{"color2B","辅色 B",0,1,0,1},
    {"seed","随机种子",0,16777215,0,65535},{"speed","速度",0,3000,0,800},{"wind","风向 / 水平速度",-3000,3000,-500,500}};
   if(generatorUsesParticles(GeneratorType(i))){v.push_back({"count","粒子数量",1,512,1,512});v.push_back({"size","粒子大小",.1,500,.1,i>=10?220.:80.});v.push_back({"softness","边缘柔和度",.01,1,.01,1});v.push_back({"depthScale","远近尺寸差",0,1,0,1});
    if(i==0||i==3)v.push_back({"length","粒子长度",.1,1000,.1,200});
    if(i!=0)v.push_back({"sway","摆动 / 弯曲",0,500,0,200});
    if(i==2||i==3)v.push_back({"tumble","翻面速度",0,20,0,10});
    if(i==2||i==3||i==10||i==12)v.push_back({"spin","旋转速度",-20,20,-10,10});
    if(i==4||i==5||i>=10)v.push_back({"twinkle","明暗变化",0,1,0,1});
    if(i==10||i==12){
     v.push_back({"breathAmount","尺寸呼吸幅度",0,1,0,1});
     v.push_back({"breathPeriod","呼吸周期 / 秒",.25,12,.25,12});
    }
    if(i==6){v.push_back({"lifetime","爆发周期 / 秒",.2,20,.2,10});v.push_back({"gravity","重力",0,1000,0,500});}
   }else {v.push_back({"detail","细节尺度",.1,20,.1,12});v.push_back({"brightness","亮度",0,8,0,4});
    if(i==7)v.push_back({"turbulence","火舌扰动",0,2,0,2});
    if(i==8)v.push_back({"density","云雾密度",0,2,0,2});
    if(i==9)v.push_back({"wave","波浪高度",0,2,0,2});
   }
  }return result;}();return table[size_t(typeIndex(type))];
}
Generator makeGenerator(GeneratorType type){Generator g;g.id=newId();g.type=GeneratorType(typeIndex(type));g.label=generatorTypeLabel(g.type);
 g.values={{"seed",1},{"count",128},{"size",6},{"length",32},{"speed",120},{"wind",0},{"sway",24},{"tumble",2},{"spin",1},{"softness",.25},{"depthScale",.35},{"twinkle",.6},{"lifetime",3},{"gravity",100},{"detail",4},{"brightness",1},{"turbulence",.65},{"density",1},{"wave",.5}};
 switch(g.type){case GeneratorType::Rain:g.values["size"]=1.8;g.values["speed"]=600;g.opacity=.6;break;
 case GeneratorType::Snow:g.values["speed"]=65;g.color={1,1,1};g.color2={.7,.85,1};break;
 case GeneratorType::Sakura:g.values["size"]=18;g.values["speed"]=90;g.color={1,.45,.65};g.color2={1,.83,.88};break;
 case GeneratorType::Confetti:g.values["size"]=10;g.values["length"]=60;g.color={1,.18,.35};g.color2={.1,.65,1};break;
 case GeneratorType::Dust:g.values["size"]=3;g.values["speed"]=12;g.opacity=.65;g.color={1,.86,.55};break;
 case GeneratorType::Ember:g.values["size"]=5;g.values["speed"]=80;g.color={1,.22,.025};g.color2={1,.8,.2};break;
 case GeneratorType::Fireworks:g.values["size"]=4;g.values["speed"]=230;g.color={1,.15,.45};g.color2={.2,.65,1};break;
 case GeneratorType::Fire:g.width=360;g.height=540;g.color={1,.12,.015};g.color2={1,.9,.35};g.values["speed"]=120;g.side=GeneratorSide::Front;break;
 case GeneratorType::Cloud:g.color={.72,.8,.9};g.color2={1,1,1};g.values["speed"]=25;g.opacity=.8;g.side=GeneratorSide::Front;break;
 case GeneratorType::Sea:g.color={.01,.12,.3};g.color2={.1,.8,.85};g.values["speed"]=80;g.side=GeneratorSide::Front;break;
 case GeneratorType::CrossSparkle:
  g.color={.48,.78,1};g.color2={1,.95,.78};g.values["count"]=48;g.values["size"]=76;
  g.values["speed"]=18;g.values["spin"]=.14;g.values["twinkle"]=.72;
  g.values["depthScale"]=.90;g.values["breathAmount"]=.48;g.values["breathPeriod"]=2.8;break;
 case GeneratorType::Bokeh:
  g.color={.32,.68,1};g.color2={1,.57,.30};g.values["count"]=34;g.values["size"]=95;
  g.values["speed"]=12;g.values["softness"]=.74;g.values["depthScale"]=.93;g.opacity=.85;break;
 case GeneratorType::NeonHeart:
  g.color={1,.06,.36};g.color2={1,.72,.90};g.values["count"]=32;g.values["size"]=74;
  g.values["speed"]=42;g.values["spin"]=.24;g.values["twinkle"]=.45;
  g.values["depthScale"]=.92;g.values["breathAmount"]=.55;g.values["breathPeriod"]=3.2;break;}
 return g;
}
double generatorValue(const Generator&g,const std::string&key){
 if(key=="x")return g.plane.position.x;if(key=="y")return g.plane.position.y;if(key=="z")return g.plane.position.z;
 if(key=="rx")return g.plane.rotation.x;if(key=="ry")return g.plane.rotation.y;if(key=="rz")return g.plane.rotation.z;
 if(key=="sx")return g.plane.scaleX;if(key=="sy")return g.plane.scaleY;if(key=="width")return g.width;if(key=="height")return g.height;
 if(key=="opacity")return g.opacity;if(key=="frontRatio")return g.frontRatio;
 if(key=="colorR")return g.color.x;if(key=="colorG")return g.color.y;if(key=="colorB")return g.color.z;
 if(key=="color2R")return g.color2.x;if(key=="color2G")return g.color2.y;if(key=="color2B")return g.color2.z;
 auto it=g.values.find(key);return it==g.values.end()?0:it->second;
}
bool setGeneratorValue(Generator&g,const std::string&key,double value){const auto*p=meta(g.type,key);if(!p||!std::isfinite(value))return false;value=std::clamp(value,p->minimum,p->maximum);
 if(key=="x")g.plane.position.x=value;else if(key=="y")g.plane.position.y=value;else if(key=="z")g.plane.position.z=value;
 else if(key=="rx")g.plane.rotation.x=value;else if(key=="ry")g.plane.rotation.y=value;else if(key=="rz")g.plane.rotation.z=value;
 else if(key=="sx")g.plane.scaleX=value;else if(key=="sy")g.plane.scaleY=value;else if(key=="width")g.width=value;else if(key=="height")g.height=value;
 else if(key=="opacity")g.opacity=value;else if(key=="frontRatio")g.frontRatio=value;
 else if(key=="colorR")g.color.x=value;else if(key=="colorG")g.color.y=value;else if(key=="colorB")g.color.z=value;
 else if(key=="color2R")g.color2.x=value;else if(key=="color2G")g.color2.y=value;else if(key=="color2B")g.color2.z=value;
 else g.values[key]=value;return true;
}
Generator generatorAt(const Generator&base,TimeUs time,bool animation){Generator g=base;g.type=GeneratorType(typeIndex(base.type));
 // Defaults are data only here: do not generate identities on the render thread.
 for(const auto&p:generatorParameters(g.type)){double value=generatorValue(g,p.id);if(animation){auto it=g.animation.find(p.id);if(it!=g.animation.end())value=it->second.value(time,value);}
  const double fallback=std::string(p.id)=="width"?1280:std::string(p.id)=="height"?720:p.minimum;
  setGeneratorValue(g,p.id,finiteClamp(value,fallback,p.minimum,p.maximum));
 }return g;
}
EvaluatedGenerator evaluateGenerator(const Generator&base,TimeUs time,const std::vector<EvaluatedSurface>&surfaces,const Camera&camera,bool animation){
 EvaluatedGenerator e;e.state=generatorAt(base,time,animation);e.plane=e.state.plane;e.seconds=toSeconds(std::max<TimeUs>(0,time));
 if(!base.enabled||base.id.empty()||e.state.opacity<=0||std::abs(e.plane.scaleX)<1e-9||std::abs(e.plane.scaleY)<1e-9)return e;
 Vec3 normal=rotate({0,0,1},e.plane.rotation);
 const auto& binding=base.ownerInstanceId.empty()?base.targetInstanceId:base.ownerInstanceId;
 if(!binding.empty()){
  const auto it=std::find_if(surfaces.begin(),surfaces.end(),[&](const auto&s){return s.instanceId==binding;});if(it==surfaces.end()||!it->valid)return e;
  const auto&target=*it;e.plane.position=bindPosition(e.plane.position,target.plane);
  const Vec3 right=rotate(rotate({1,0,0},e.plane.rotation),target.plane.rotation),down=rotate(rotate({0,1,0},e.plane.rotation),target.plane.rotation),back=rotate(rotate({0,0,1},e.plane.rotation),target.plane.rotation);
  e.plane.rotation=rotationFromAxes(right,down,back);e.plane.scaleX*=target.plane.scaleX;e.plane.scaleY*=target.plane.scaleY;normal=target.normal;
 }
 e.cameraFront=unit(normal);if(dot(e.cameraFront,sub(camera.position,e.plane.position))<0)e.cameraFront=multiply(e.cameraFront,-1);
 const uint32_t count=generatorUsesParticles(e.state.type)?uint32_t(std::clamp(std::round(generatorValue(e.state,"count")),1.0,512.0)):1;
 if(base.side==GeneratorSide::Front)e.frontCount=count;else if(base.side==GeneratorSide::Back)e.backCount=count;
 else {e.frontCount=uint32_t(std::round(count*e.state.frontRatio));e.backCount=count-e.frontCount;}
 e.active=true;return e;
}
std::vector<Generator>readGenerators(obs_data_t*data){std::vector<Generator>out;std::set<std::string>identities;auto*array=obs_data_get_array(data,"generators");if(!array)return out;
 for(size_t i=0;i<std::min<size_t>(16,obs_data_array_count(array));++i){auto*row=obs_data_array_item(array,i);const std::string type=obs_data_get_string(row,"type");int index=-1;for(int n=0;n<kGeneratorTypeCount;++n)if(type==ids[n])index=n;
  const std::string id=obs_data_get_string(row,"id");if(index<0||id.empty()||id.size()>128||!identities.insert(id).second){obs_data_release(row);continue;}
  auto g=makeGenerator(GeneratorType(index));g.id=id;g.label=obs_data_get_string(row,"label");g.targetInstanceId=obs_data_get_string(row,"target_instance_id");g.enabled=obs_data_get_bool(row,"enabled");g.locked=obs_data_get_bool(row,"locked");g.side=GeneratorSide(std::clamp<int>(int(obs_data_get_int(row,"side")),0,2));
  g.ownerInstanceId=obs_data_get_string(row,"owner_instance_id");
  if(!g.ownerInstanceId.empty())g.targetInstanceId.clear();
  for(const auto&p:generatorParameters(g.type))if(obs_data_has_user_value(row,p.id))setGeneratorValue(g,p.id,obs_data_get_double(row,p.id));g.animation=readParameterAnimation(row);out.push_back(std::move(g));obs_data_release(row);
 }obs_data_array_release(array);return out;
}
void writeGenerators(obs_data_t*data,const std::vector<Generator>&items){auto*array=obs_data_array_create();for(const auto&base:items){auto g=generatorAt(base,0,false);auto*row=obs_data_create();obs_data_set_string(row,"id",g.id.c_str());obs_data_set_string(row,"label",g.label.c_str());obs_data_set_string(row,"type",generatorTypeId(g.type));if(!g.ownerInstanceId.empty())obs_data_set_string(row,"owner_instance_id",g.ownerInstanceId.c_str());obs_data_set_string(row,"target_instance_id",g.targetInstanceId.c_str());obs_data_set_bool(row,"enabled",g.enabled);obs_data_set_bool(row,"locked",g.locked);obs_data_set_int(row,"side",int(g.side));for(const auto&p:generatorParameters(g.type))obs_data_set_double(row,p.id,generatorValue(g,p.id));writeParameterAnimation(row,g.animation);obs_data_array_push_back(array,row);obs_data_release(row);}obs_data_set_array(data,"generators",array);obs_data_array_release(array);}
}
