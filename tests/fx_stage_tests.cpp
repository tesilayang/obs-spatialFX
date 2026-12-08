#include "fx_stage.hpp"
#include <iostream>
#include <cstdlib>
using namespace spatial;
void check(bool v,const char*n){if(!v){std::cerr<<"FAIL "<<n<<"\n";std::exit(1);}std::cout<<"PASS "<<n<<"\n";}
int main(){StageModel m;check(!stageWidescreen(m).enabled,"default stage has no black bars");m.widescreenEnabled=true;m.widescreenProgress=0;check(stageWidescreen(m).visibleFraction==1,"zero progress leaves full canvas");m.widescreenProgress=1;auto full=stageWidescreen(m);check(full.enabled&&!full.transparent&&std::abs(full.visibleFraction-16./21)<1e-8,"full progress reaches21:9 opaque bars");m.widescreenProgress=.5;check(std::abs(stageWidescreen(m).visibleFraction-(1+16./21)*.5)<1e-8,"progress changes geometric bar height");auto&track=m.compositeAnimation["widescreenProgress"];track.enabled=true;track.put({0,0});track.put({toTime(2),1});m.timelinePreview=true;check(std::abs(stageWidescreen(m,nullptr,toTime(1)).visibleFraction-(1+16./21)*.5)<1e-8,"bar progress follows composite timeline");auto*d=modelData(m);auto back=readModel(d);obs_data_release(d);check(back.widescreenEnabled&&back.compositeAnimation.count("widescreenProgress"),"stage frame and animation roundtrip");}
