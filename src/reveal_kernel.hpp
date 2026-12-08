#pragma once
namespace spatial {inline constexpr const char*revealKernel=R"REVEAL(
float hashCell(float2 p,float detail){return frac(sin(dot(p,float2(127.1,311.7))+detail)*43758.5453);}
float starDistance(float2 p){
 // Exact polygon edges alternate between outer and inner radii.
 float angle=atan2(p.y,p.x)+1.57079632679;
 angle=angle-floor(angle/6.28318530718)*6.28318530718;
 float sector=floor(angle/.628318530718);
 float a=sector*.628318530718-1.57079632679;
 float r0=fmod(sector,2.0)<.5?1.0:.38196601125;
 float r1=1.38196601125-r0;
 float2 start=float2(cos(a),sin(a))*r0;
 float2 finish=float2(cos(a+.628318530718),sin(a+.628318530718))*r1;
 float2 edge=finish-start;
 float2 ray=p/max(length(p),.000001);
 float crossRay=ray.x*edge.y-ray.y*edge.x;
 float radius=(start.x*edge.y-start.y*edge.x)/max(abs(crossRay),.000001)*sign(crossRay);
 return length(p)-radius;
}
float sharedRevealCoverage(float2 uv,float2 size,float reveal,float progress,float detail,float feather,float2 grid){
 float2 q=(uv-.5)*2.0;
 if(progress<=.00001)return 0.0;
 if(progress>=.99999)return 1.0;
 float metric=uv.x;
 if(reveal==2)feather=max(feather,.09);
 if(reveal==3)metric=(uv.x+uv.y)*.5;
 if(reveal==4)metric=abs(q.x);
 if(reveal==5){float2 circle=q*size/min(size.x,size.y);metric=length(circle)/length(size/min(size.x,size.y));}
 if(reveal==6)metric=length(q)/1.41421356237;
 if(reveal==7)metric=max(abs(q.x),abs(q.y));
 if(reveal==8)metric=(abs(q.x)+abs(q.y))*.5;
 if(reveal==9){float a=atan2(q.y,q.x);float r=cos(3.14159265359/6.0)/cos(fmod(a+12.5663706144,1.0471975512)-.5235987756);metric=length(q)/max(.001,r)*.62;}
 if(reveal==10){float star=starDistance(q);metric=(length(q)/max(length(q)-star,.000001))*.7;}
 if(reveal==11)metric=frac(atan2(q.y,q.x)/6.28318530718+.25);
 if(reveal==12)metric=frac(uv.x*10.0);
 if(reveal==13)metric=frac(uv.x*10.0)*.3+floor(uv.x*10.0)/10.0*.7;
 if(reveal==14)metric=frac((uv.x+uv.y*.6)*10.0);
 if(reveal==15)metric=frac(uv.x*10.0)*.15+floor(uv.y*8.0)/8.0*.85;
 float2 cell=floor(uv*grid);
 float2 local=frac(uv*grid)-.5;
 if(reveal==16)metric=max(abs(local.x),abs(local.y))*1.35+frac((cell.x+cell.y)*.5)*.65;
 if(reveal==17)metric=hashCell(cell,detail)*.8+max(abs(local.x),abs(local.y))*.4;
 if(reveal==18)metric=length((cell+.5)/grid-.5)*1.15+max(abs(local.x),abs(local.y))*.35;
 if(reveal==19)metric=(cell.x/grid.x+cell.y/grid.y)*.4+max(abs(local.x),abs(local.y))*.4;
 if(reveal==20)metric=uv.x+.055*sin(uv.y*18.8495559215+detail);
 if(reveal==21)metric=hashCell(cell,detail)*.35+length(local)*.92;
 if(reveal==22)metric=length(local)/.70710678118;
 return 1.0-smoothstep(progress-feather,progress+feather,metric);
}
)REVEAL";}
