#include "gradient.hpp"
#include <obs-data.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <set>
namespace spatial {
namespace {
double unit(double v,double fallback=0){return std::isfinite(v)?std::clamp(v,0.0,1.0):fallback;}
double linear(double v){v=unit(v);return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);}
double srgb(double v){v=unit(v);return v<=.0031308?v*12.92:1.055*std::pow(v,1.0/2.4)-.055;}
std::string nextId(){static std::atomic<uint64_t> serial{0};static const auto prefix=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());return "s"+prefix+"_"+std::to_string(++serial);}
using Rgba=std::array<double,4>;
Rgba premul(const GradientStop&s){const double a=unit(s.alpha,1);return {linear(s.color.x)*a,linear(s.color.y)*a,linear(s.color.z)*a,a};}
Rgba sampleNormalized(const Gradient&g,double p){
 p=unit(p);const auto&stops=g.stops;
 // upper_bound makes the last coincident color own the exact hard edge.
 auto right=std::upper_bound(stops.begin(),stops.end(),p,[](double v,const GradientStop&s){return v<s.position;});
 if(right==stops.begin())return premul(*right);
 if(right==stops.end())return premul(stops.back());
 const auto&left=*(right-1);double t=(p-left.position)/(right->position-left.position);
 auto a=premul(left),b=premul(*right);for(size_t i=0;i<4;++i)a[i]+=(b[i]-a[i])*t;return a;
}
}
bool operator==(const GradientStop&a,const GradientStop&b){return a.id==b.id&&a.position==b.position&&a.color.x==b.color.x&&a.color.y==b.color.y&&a.color.z==b.color.z&&a.alpha==b.alpha;}
bool operator==(const Gradient&a,const Gradient&b){return a.stops==b.stops;}
bool operator!=(const Gradient&a,const Gradient&b){return !(a==b);}
void normalizeGradient(Gradient&g){
 if(g.stops.empty())g=Gradient{};
 if(g.stops.size()==1){auto end=g.stops.front();end.id=nextId();end.position=end.position<.5?1:0;g.stops.push_back(end);}
 if(g.stops.size()>8)g.stops.resize(8);
 std::set<std::string> ids;
 for(auto&s:g.stops){
  if(s.id.empty()||ids.count(s.id))s.id=nextId();ids.insert(s.id);
  s.position=unit(s.position);s.alpha=unit(s.alpha,1);
  s.color={unit(s.color.x),unit(s.color.y),unit(s.color.z)};
 }
 std::stable_sort(g.stops.begin(),g.stops.end(),[](const auto&a,const auto&b){return a.position<b.position;});
}
Gradient makeGradient(Vec3 a,Vec3 b){Gradient g;g.stops[0].color=a;g.stops[1].color=b;normalizeGradient(g);return g;}
GradientColor sampleGradient(const Gradient&input,double p){Gradient g=input;normalizeGradient(g);auto c=sampleNormalized(g,p);return {{c[3]>1e-10?srgb(c[0]/c[3]):0,c[3]>1e-10?srgb(c[1]/c[3]):0,c[3]>1e-10?srgb(c[2]/c[3]):0},c[3]};}
std::array<float,256*4> gradientTexture(const Gradient&input){
 Gradient g=input;normalizeGradient(g);std::array<float,256*4> pixels{};
 for(size_t i=0;i<256;++i){auto c=sampleNormalized(g,double(i)/255);for(size_t channel=0;channel<4;++channel)pixels[i*4+channel]=float(c[channel]);}
 return pixels;
}
std::string addGradientStop(Gradient&g,double p){normalizeGradient(g);if(g.stops.size()>=8)return {};auto c=sampleGradient(g,p);auto id=nextId();g.stops.push_back({id,unit(p),c.color,c.alpha});normalizeGradient(g);return id;}
bool removeGradientStop(Gradient&g,const std::string&id){if(g.stops.size()<=2)return false;auto it=std::find_if(g.stops.begin(),g.stops.end(),[&](const auto&s){return s.id==id;});if(it==g.stops.end())return false;g.stops.erase(it);return true;}
void reverseGradient(Gradient&g){normalizeGradient(g);for(auto&s:g.stops)s.position=1-s.position;std::reverse(g.stops.begin(),g.stops.end());normalizeGradient(g);}
const double* gradientValue(const Gradient&g,const std::string&key){
 if(key.compare(0,5,"stop.")!=0)return nullptr;auto last=key.rfind('.');if(last==std::string::npos||last<=5)return nullptr;
 const auto id=key.substr(5,last-5),field=key.substr(last+1);
 for(const auto&s:g.stops)if(s.id==id){if(field=="position")return &s.position;if(field=="r")return &s.color.x;if(field=="g")return &s.color.y;if(field=="b")return &s.color.z;if(field=="alpha")return &s.alpha;}
 return nullptr;
}
double* gradientValue(Gradient&g,const std::string&key){return const_cast<double*>(gradientValue(static_cast<const Gradient&>(g),key));}
Gradient readGradient(obs_data_t*data,Vec3 first,Vec3 second){
 Gradient g=makeGradient(first,second);if(!data)return g;
 obs_data_array_t*array=obs_data_get_array(data,"stops");if(!array)return g;
 if(obs_data_array_count(array)>=2){g.stops.clear();const size_t count=std::min(size_t(8),obs_data_array_count(array));for(size_t i=0;i<count;++i){
  obs_data_t*entry=obs_data_array_item(array,i);GradientStop s;s.id=obs_data_get_string(entry,"id");s.position=obs_data_get_double(entry,"position");
  s.color={obs_data_get_double(entry,"r"),obs_data_get_double(entry,"g"),obs_data_get_double(entry,"b")};s.alpha=obs_data_has_user_value(entry,"alpha")?obs_data_get_double(entry,"alpha"):1;
  g.stops.push_back(s);obs_data_release(entry);
 }}obs_data_array_release(array);normalizeGradient(g);return g;
}
void writeGradient(obs_data_t*data,const Gradient&input){
 if(!data)return;Gradient g=input;normalizeGradient(g);obs_data_array_t*array=obs_data_array_create();
 for(const auto&s:g.stops){obs_data_t*entry=obs_data_create();obs_data_set_string(entry,"id",s.id.c_str());obs_data_set_double(entry,"position",s.position);obs_data_set_double(entry,"r",s.color.x);obs_data_set_double(entry,"g",s.color.y);obs_data_set_double(entry,"b",s.color.z);obs_data_set_double(entry,"alpha",s.alpha);obs_data_array_push_back(array,entry);obs_data_release(entry);}
 obs_data_set_array(data,"stops",array);obs_data_array_release(array);
}
}
