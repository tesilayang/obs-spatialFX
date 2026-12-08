#include "fx_catalog.hpp"
#include "temporal_echo.hpp"
#include <algorithm>
#include <QUuid>
namespace spatial {
#include "fx_families.inc"
const std::vector<FxDefinition>&fxCatalog(){
 static const auto catalog=[](){std::vector<FxDefinition>result;auto add=[&](FxDefinition d){result.push_back(std::move(d));};
#include "fx_catalog_a.inc"
#include "fx_catalog_b.inc"
#include "fx_catalog_c.inc"

 result.erase(std::remove_if(result.begin(),result.end(),[](const auto&d){return d.id=="FX05.3"||d.id=="FX07.0";}),result.end());
 auto clone=[&](const char*from,const char*to,const char*name){for(const auto&d:result)if(d.id==from){auto copy=d;copy.id=to;copy.name=name;result.push_back(std::move(copy));break;}};
 clone("FX07.2","FX07.20","程序海面");clone("FX08.9","FX08.90","数字字符雨");
 result.push_back({"FX14.0","定格降帧","只改变选中素材显示节奏，不改变OBS输出帧率和音频。",14,0,{{"fps","显示帧率","选中图层每秒更新的次数。",12,1,60,{}},{"animation","同步量化运动","同时让图层空间动画按相同节奏更新。",0,0,1,{"关闭","开启"}}}});
 result.push_back({"FX15.0","解析转场遮罩","与预设共用22种解析遮罩。",15,0,{{"shape","遮罩样式","选择遮罩。",0,0,21,{"水平擦除","柔边擦除","斜向擦除","中心展开","圆形展开","椭圆展开","方形展开","菱形展开","六边形展开","星形展开","时钟展开","百叶窗","逐列展开","斜百叶","逐行展开","棋盘格","随机方格","中心图块","对角图块","波浪擦除","水滴汇聚","网点扩张"}},{"progress","显示进度","零隐藏，一完整显示；可打关键帧。",1,0,1,{}},{"reverse","反向","反转显示区域。",0,0,1,{"关闭","开启"}},{"detail","随机种子","改变图块排列。",1,0,1000,{}}}});
 result.push_back({"FX15.1","图层切入与缩放","通过显式进度控制入场；与对象基础位姿叠加。",15,1,{{"mode","入场方式","选择平移或缩放入场。",0,0,4,{"从左切入","从右切入","从上切入","从下切入","缩放入场"}},{"progress","入场进度","零未入场，一恢复原位。",1,0,1,{}},{"distance","切入距离","世界坐标单位。",1000,0,10000,{}}},FxAsset::None,false,false,false,true});
 for(auto&d:result){if(d.id=="FX07.2")d.name="水波折射";if(d.id=="FX08.9")d.name="全息屏幕";d.displayGroup=fxDisplayGroup(d.id);d.family=fxFamilyId(d.id);
  if(d.id=="FX01.7"){d.name="多重残像";d.color=true;d.parameters.insert(d.parameters.end(),{{"mode","残像模式","彩色分层保存真实历史像素和世界位置。",0,0,1,{"彩色分层残像","普通反馈拖尾"}},{"count","残像数量","单对象最多8层，全舞台最多32层。",3,1,8,{}},{"spacing","间隔帧数","按 OBS 输出帧率计算，最多 600 帧；时间比例可进一步拉长间隔。",2,1,echoMaxSpacingFrames,{}},{"ratio","时间比例 %","200%使间隔翻倍。",100,25,400,{}},{"tint","叠加染色","历史图像向效果颜色靠拢。",1,0,1,{}},{"fade","逐层衰减","每层保留的透明度比例。",.7,0,1,{}},{"soften","柔化","残像柔化程度。",0,0,1,{}},{"blend_mode","残像混合","正常、滤色或相加。",0,0,2,{"正常","滤色","相加"}}});}
  if(d.id=="FX15.0")d.parameters.insert(d.parameters.end(),{{"center_x","中心 X","归一化中心。",.5,0,1,{}},{"center_y","中心 Y","归一化中心。",.5,0,1,{}},{"angle","方向角度","旋转遮罩方向，单位度。",0,-360,360,{}},{"feather","边缘羽化","显隐边缘的柔化宽度。",.003,0,.3,{}},{"grid_x","横向网格","棋格类的列数。",12,1,64,{}},{"grid_y","纵向网格","棋格类的行数。",8,1,64,{}},{"direction","过程","进度从0到1时显示或隐藏。",0,0,1,{"进入","退出"}}});
  if(d.id=="FX06.0")d.parameters.insert(d.parameters.end(),{{"gradient_mode","颜色方式","选择纯色或多色渐变。",0,0,2,{"纯色","线性渐变","径向渐变"}},{"center_x","中心 X","归一化中心。",.5,0,1,{}},{"center_y","中心 Y","归一化中心。",.5,0,1,{}},{"angle","渐变角度","度。",0,-360,360,{}},{"range","渐变范围","短边倍数。",1,.01,4,{}},{"scale_x","横向比例","径向渐变横向比例。",1,.01,4,{}},{"scale_y","纵向比例","径向渐变纵向比例。",1,.01,4,{}},{"reverse","反向","反转渐变。",0,0,1,{"关闭","开启"}}});
  if(d.id=="FX12.9")d.parameters.insert(d.parameters.end(),{{"blend_mode","叠加混合","渐变与原图的混合方式。",0,0,3,{"正常","相加","相乘","滤色"}},{"mix_strength","颜色混合","渐变覆盖比例。",1,0,1,{}}});
 }
 return result;}();return catalog;
}
const FxDefinition*fxDefinition(const std::string&id){for(auto&d:fxCatalog())if(d.id==id)return &d;return nullptr;}
FxInstance makeFx(const FxDefinition&d){FxInstance f;f.id=d.id;f.instanceId=d.id;const auto count=std::min(d.parameters.size(),f.values.size());for(size_t i=0;i<count;++i)f.values[i]=d.parameters[i].initial;if(d.id=="FX04.0"||d.id=="FX04.1"){f.color={1,1,1};f.color2={1,1,1};}return f;}
FxInstance*findFx(FxStack&s,const std::string&id){for(auto&f:s.effects)if(f.instanceId==id)return &f;for(auto&f:s.effects)if(f.id==id)return &f;return nullptr;}
const FxInstance*findFx(const FxStack&s,const std::string&id){return findFx(const_cast<FxStack&>(s),id);}
std::string addFxInstance(FxStack&s,const std::string&id){const auto*d=fxDefinition(id);if(!d||s.effects.size()>=256)return {};if(id=="FX14.0")if(auto*f=findFx(s,id)){f->enabled=true;return f->instanceId;}auto f=makeFx(*d);if(findFx(s,id))f.instanceId=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();f.enabled=true;auto key=f.instanceId;s.effects.push_back(std::move(f));s.attached=true;s.groups[size_t(d->displayGroup-1)]=true;return key;}
bool fxEnabled(const FxStack&s,const FxInstance&f){const auto*d=fxDefinition(f.id);if(!d||!s.attached||!s.groups[size_t(d->displayGroup-1)]||!f.enabled||f.strength<=0)return false;if(f.id=="FX02.3")for(const auto&other:s.effects)if(other.id=="FX02.2"&&other.enabled&&other.strength>0)return false;return true;}
const FxInstance*activeFx(const FxStack&s,const FxDefinition&d){for(const auto&f:s.effects)if(f.id==d.id&&fxEnabled(s,f))return &f;return nullptr;}
bool hasActiveFx(const FxStack&s){for(const auto&f:s.effects)if(fxEnabled(s,f))return true;return false;}
}
