#include "spatial_assembly.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace spatial;
namespace {
void check(bool condition,const char*message){if(!condition){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
bool close(Vec3 a,Vec3 b){return std::hypot(std::hypot(a.x-b.x,a.y-b.y),a.z-b.z)<1e-7;}
AssemblyInput wall(){AssemblyInput a;a.instanceId="wall";a.binding.role=SurfaceRole::Background;a.width=1920;a.height=1080;a.plane.position.z=900;return a;}
AssemblyInput floor(const char*id="floor"){AssemblyInput a;a.instanceId=id;a.binding.role=SurfaceRole::Floor;a.binding.parentInstanceId="wall";a.binding.depth=1000;a.width=800;a.height=500;return a;}
}
int main(){
 auto w=wall(),f=floor();auto result=resolveAssembly({w,f});
 check(close(result[1].plane.position,{0,540,400}),"floor center uses exact background lower edge and requested depth");
 check(close(result[1].corners[0],result[0].corners[2])&&close(result[1].corners[1],result[0].corners[3]),"floor back endpoints equal background bottom endpoints");
 auto c=f;c.instanceId="ceiling";c.binding.role=SurfaceRole::Ceiling;result=resolveAssembly({w,f,c});
 check(close(result[2].plane.position,{0,-540,400}),"ceiling center uses background upper edge");
 check(close(result[2].corners[2],result[0].corners[0])&&close(result[2].corners[3],result[0].corners[1]),"ceiling back endpoints equal background top endpoints");
 auto left=f;left.instanceId="left";left.binding.role=SurfaceRole::LeftWall;auto right=left;right.instanceId="right";right.binding.role=SurfaceRole::RightWall;result=resolveAssembly({w,f,c,left,right});
 check(close(result[3].corners[1],result[0].corners[0])&&close(result[3].corners[3],result[0].corners[2]),"left side joins exact background left endpoints");
 check(close(result[4].corners[0],result[0].corners[1])&&close(result[4].corners[2],result[0].corners[3]),"right side joins exact background right endpoints");
 w.plane.rotation={21,36,-12};result=resolveAssembly({w,f,c});
 check(close(result[1].corners[0],result[0].corners[2])&&close(result[1].corners[1],result[0].corners[3]),"rotated background composes floor frame without Euler angle addition");
 AssemblyInput person;person.instanceId="person";person.binding.role=SurfaceRole::Insert;person.binding.parentInstanceId="floor";person.width=300;person.height=600;person.plane.position={70,0,-120};
 result=resolveAssembly({person,w,f});
 check(close(result[0].anchor,result[0].contact),"insert bottom anchor coincides with its own floor contact");
 check(std::abs(result[0].worldWidth-300)<1e-7&&std::abs(result[0].worldHeight-600)<1e-7,"insert preserves world size under parent panel fitting");
 for(const Vec3 angles:std::vector<Vec3>{{0,0,0},{90,45,-25},{-20,90,30},{180,-60,340}}){w.plane.rotation=angles;w.plane.scaleX=-1.7;w.plane.scaleY=.6;person.plane.rotation={30,20,-10};person.plane.scaleX=-1.2;person.plane.scaleY=.8;person.binding.anchorU=.23;person.binding.anchorV=.87;result=resolveAssembly({person,w,f,c,left,right});check(close(result[2].corners[0],result[1].corners[2])&&close(result[2].corners[1],result[1].corners[3]),"mirrored nonuniform background preserves attached seam without shear");check(close(result[0].anchor,result[0].contact),"off-center contact stays fixed under arbitrary insert rotation and negative scale");check(std::abs(dot(result[0].right,result[0].down))<1e-7&&std::abs(dot(result[0].normal,result[0].down))<1e-7,"nested assembly frame remains orthonormal");}
 w=wall();f=floor();auto second=f;second.instanceId="second";second.binding.parentInstanceId.clear();second.plane.position={2000,400,800};second.plane.rotation={-90,0,0};auto twin=person;twin.instanceId="twin";twin.binding.parentInstanceId="second";person.plane.position.y=-50;result=resolveAssembly({w,f,person,second,twin});check(std::abs(dot(sub(result[2].anchor,result[2].contact),result[1].normal)+50)<1e-7,"insert height is negative along floor positive normal");const auto twinPosition=result[4].anchor;w.plane.position.x=800;const auto moved=resolveAssembly({w,f,person,second,twin});check(close(moved[4].anchor,twinPosition)&&!close(moved[2].anchor,result[2].anchor),"multiple floor groups follow only their individual parent IDs");
 auto cover=f;cover.binding.depth=1000;cover.width=2000;cover.height=500;result=resolveAssembly({wall(),cover});check(result[1].u0>0&&result[1].u1<1&&result[1].v0==0&&result[1].v1==1,"cover fitting crops UV without changing panel geometry");cover.binding.coverTexture=false;const auto stretch=resolveAssembly({wall(),cover});check(stretch[1].u0==0&&stretch[1].u1==1&&close(stretch[1].corners[0],result[1].corners[0]),"stretch fitting keeps source UV with identical seam");
 AssemblyInput scaled;scaled.instanceId="scaled";scaled.width=400;scaled.height=200;scaled.plane.scaleX=2;result=resolveAssembly({scaled});check(result[0].u0==0&&result[0].u1==1&&result[0].v0==0&&result[0].v1==1,"ordinary nonuniform authored scaling does not change texture crop");
 check(!validateAssembly({w,f,person}).size(),"valid DAG supports independent instance identities");
 f.binding.parentInstanceId="person";check(!validateAssembly({w,f,person}).empty(),"cyclic binding is rejected");
 f.binding.parentInstanceId="missing";check(!validateAssembly({w,f}).empty(),"missing parent is rejected");
 person.binding.parentInstanceId="wall";check(!validateAssembly({w,person}).empty(),"an insert cannot use a non-floor parent");
 auto duplicate=w;check(!validateAssembly({w,duplicate}).empty(),"duplicate instance IDs cannot ambiguously own dependencies");
 w.plane.position.x=std::numeric_limits<double>::quiet_NaN();result=resolveAssembly({w,floor()});check(!result[0].valid&&!result[1].valid&&!result[1].error.empty(),"invalid parent geometry suppresses dependent surfaces safely");
 std::cout<<"Spatial assembly checks passed\n";
}
