#include "spatial_occlusion.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
namespace spatial {
SurfacePolygon surfaceQuad(size_t i,int k,int o,const std::array<Vec3,4>&p){return {i,k,o,{{p[0],0,0},{p[1],1,0},{p[3],1,1},{p[2],0,1}}};}
namespace {
SurfaceVertex mix(const SurfaceVertex&a,const SurfaceVertex&b,double t){return {add(a.world,multiply(sub(b.world,a.world),t)),a.u+(b.u-a.u)*t,a.v+(b.v-a.v)*t};}
struct Partition {Vec3 normal;double distance=0;};
Partition equation(const SurfacePolygon&p){
 const auto&a=p.vertices[0].world;Vec3 n{};
 for(size_t i=2;i<p.vertices.size();++i){n=cross(sub(p.vertices[i-1].world,a),sub(p.vertices[i].world,a));const double length=std::sqrt(dot(n,n));if(length>1e-12){n=multiply(n,1/length);break;}}
 return {n,dot(n,a)};
}
double signedDistance(const Partition&e,Vec3 p){return dot(e.normal,p)-e.distance;}
SurfacePolygon half(const SurfacePolygon&p,const Partition&e,bool positive,double epsilon=1e-7){
 auto result=p;result.vertices.clear();if(p.vertices.empty())return result;
 auto previous=p.vertices.back();double d0=signedDistance(e,previous.world)*(positive?1:-1);bool in0=d0>=-epsilon;
 for(const auto&next:p.vertices){const double d1=signedDistance(e,next.world)*(positive?1:-1);const bool in1=d1>=-epsilon;
  if(in0!=in1){const double t=std::clamp(d0/(d0-d1),0.0,1.0);result.vertices.push_back(mix(previous,next,t));}
  if(in1)result.vertices.push_back(next);previous=next;d0=d1;in0=in1;
 }
 // A vertex exactly on a split plane can otherwise be emitted twice.
 for(size_t i=0;i<result.vertices.size()&&result.vertices.size()>1;){const auto d=sub(result.vertices[i].world,result.vertices[(i+1)%result.vertices.size()].world);if(dot(d,d)<1e-16)result.vertices.erase(result.vertices.begin()+i);else ++i;}
 return result;
}
struct Node {Partition plane;std::vector<SurfacePolygon>same;std::unique_ptr<Node>negative,positive;};
std::unique_ptr<Node> build(std::vector<SurfacePolygon>polygons,size_t&created,size_t budget,bool&overflow,size_t level){
 if(polygons.empty()||overflow)return {};
 if(level>192){overflow=true;return {};}
 auto node=std::make_unique<Node>();node->plane=equation(polygons.front());
 std::vector<SurfacePolygon>negative,positive;
 for(auto&p:polygons){double lo=0,hi=0;for(const auto&v:p.vertices){const double d=signedDistance(node->plane,v.world);lo=std::min(lo,d);hi=std::max(hi,d);}
  if(lo>=-1e-6&&hi<=1e-6)node->same.push_back(std::move(p));
  else if(lo>=-1e-6)positive.push_back(std::move(p));
  else if(hi<=1e-6)negative.push_back(std::move(p));
  else {if(++created>budget){overflow=true;return {};}
   auto back=half(p,node->plane,false),front=half(p,node->plane,true);
   if(back.vertices.size()>=3)negative.push_back(std::move(back));if(front.vertices.size()>=3)positive.push_back(std::move(front));
  }
 }
 std::stable_sort(node->same.begin(),node->same.end(),[](const auto&a,const auto&b){return a.depthOrder<b.depthOrder;});
 node->negative=build(std::move(negative),created,budget,overflow,level+1);node->positive=build(std::move(positive),created,budget,overflow,level+1);return node;
}
void walk(const Node*node,Vec3 eye,std::vector<SurfacePolygon>&out){if(!node)return;const bool front=signedDistance(node->plane,eye)>=0;walk(front?node->negative.get():node->positive.get(),eye,out);out.insert(out.end(),node->same.begin(),node->same.end());walk(front?node->positive.get():node->negative.get(),eye,out);}
}
SurfacePolygon clipSurfaceNear(const SurfacePolygon&p,const Camera&camera,double nearDistance){const auto forward=rotate({0,0,1},camera.rotation);return half(p,{forward,dot(forward,camera.position)+nearDistance},true,0);}
SurfaceDrawOrder orderSurfaces(const std::vector<SurfacePolygon>&polygons,const Camera&camera,size_t budget){
 SurfaceDrawOrder result;std::vector<SurfacePolygon>clipped;clipped.reserve(polygons.size());
 for(const auto&p:polygons){if(p.vertices.size()<3)continue;bool finite=true;for(const auto&v:p.vertices)finite=finite&&std::isfinite(v.world.x)&&std::isfinite(v.world.y)&&std::isfinite(v.world.z)&&std::isfinite(v.u)&&std::isfinite(v.v);if(!finite)continue;auto c=clipSurfaceNear(p,camera);if(c.vertices.size()>=3&&dot(equation(c).normal,equation(c).normal)>.5)clipped.push_back(std::move(c));}
 size_t created=clipped.size();if(created>budget){result.overflow=true;return result;}auto tree=build(std::move(clipped),created,budget,result.overflow,0);if(!result.overflow)walk(tree.get(),camera.position,result.fragments);return result;
}
}
