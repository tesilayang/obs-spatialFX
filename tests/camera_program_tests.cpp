#include "camera_program.hpp"
#include "audio/beat_analyzer.hpp"
#include "model.hpp"
#include "scene_evaluator.hpp"
#include <iostream>
#include <cstdlib>
using namespace spatial;
void check(bool b,const char*what){if(!b){std::cerr<<"FAIL: "<<what<<'\n';std::exit(1);}std::cout<<"PASS: "<<what<<'\n';}
int main(){
 StageModel m;auto&p=m.program;
 p.shots.push_back({2,"B"});p.shots.push_back({3,"C"});
 p.shots[1].rig.camera.position.x=400;
 p.clips={{1,0,toTime(4)},{2,toTime(4),toTime(4)},{1,toTime(8),toTime(4)}};
 check(shotAt(m,toTime(4)-1).id==1&&shotAt(m,toTime(4)).id==2,"left closed camera cuts");
 check(shotAt(m,toTime(30)).id==2&&shotAt(m,toTime(12)).id==1,"independent twelve second loop");
 check(!p.place({1,toTime(3),toTime(2)})&&p.clips.size()==3,"reject overlaps atomically");
 p.shots[1].transition=3;p.shots[1].ms=400;
 check(std::abs(shotAt(m,toTime(4.2)).camera.position.x-200)<.001,"movement interpolation");
 p.shots[1].transition=1;check(shotAt(m,toTime(4.2)).cover>.999,"black at midpoint");
 p.shots[1].transition=2;check(shotAt(m,toTime(4.2)).white,"white cut");
 p.cards=true;p.trigger=2;p.bpm=120;p.beats=4;p.automatic=true;
 CameraDirector director;auto at=[&](double t){return director.frame(m,t,0,false);};
 check(at(0).id==1&&at(1.5).id==1,"no premature cut");
 std::swap(p.shots[1],p.shots[2]);
 check(at(1.8).next==3&&at(2).id==3&&at(4).id==2&&at(6).id==1,"drag order changes next shot not clock");
 p.cue=3;++p.command;p.automatic=false;
 check(at(6.1).id==3&&at(20).id==3,"manual takeover");
 p.trigger=1;p.seconds=1;p.automatic=true;p.random=true;auto id=at(21).id;
 for(int i=22;i<=100;++i){auto f=at(i);check(f.id!=id,"random excludes current");id=f.id;}
 p.random=false;p.trigger=2;p.automatic=false;
 auto*d=modelData(m);auto copy=readModel(d);obs_data_release(d);
 check(copy.program.shots.size()==3&&copy.program.shots[1].id==3&&copy.program.shots[2].rig.camera.position.x==400&&copy.program.clips.size()==3,"persistent rigs, order and clips");
 // A media seek reanchors the grid instead of replaying missed cuts.
 StageModel beatModel;auto&b=beatModel.program;b.shots.push_back({2,"B"});
 b.cards=b.automatic=beatModel.mediaLinked=true;b.trigger=2;b.firstBeat=5;
 CameraDirector media;auto sample=[&](double now,double clock,bool playing=true){return media.frame(beatModel,now,0,false,clock,playing);};
 check(sample(0,0).id==1&&sample(1,1).id==1&&sample(3,3).id==1,"never cut before first detected beat");
 check(sample(5,5).id==2&&sample(8,5,false).waiting,"first beat and media pause");
 check(sample(9,35).id==2&&sample(11,37).id==1,"seek without catchup");
 CameraDirector loop;StageModel linked;linked.program.clips=p.clips;linked.program.shots=p.shots;
 for(int i=0;i<=60;++i)check(loop.frame(linked,i,i,true).position==i%12,"camera uses unwrapped linked clock");
 linked.program.cards=true;linked.program.hold=true;linked.program.cue=2;++linked.program.command;
 check(loop.frame(linked,61,7,true).id==1,"mode change keeps live image instead of cueing a different camera");
 linked.program.hold=false;++linked.program.command;
 check(loop.frame(linked,62,7,true).id==2,"explicit card press takes over");
 linked.program.hold=true;linked.program.cards=false;++linked.program.command;
 check(loop.frame(linked,63,0,true).id==2,"return to timeline does not cut to A");
 StageModel run;auto&plan=run.program;plan.cards=plan.automatic=true;plan.trigger=2;
 plan.shots.push_back({2,"B"});plan.shots.push_back({3,"C"});
 plan.shots.front().cycle=toTime(3);run.cameraAnimation["x"].enabled=true;run.cameraAnimation["x"].put({0,0});run.cameraAnimation["x"].put({toTime(3),90});
 CameraDirector tempo;unsigned cuts=0;uint32_t active=1;
 for(int i=0;i<=3600;++i){auto f=tempo.frame(run,i/60.,0,false);if(active!=f.id){++cuts;active=f.id;}}
 check(cuts==30&&active==1,"120 BPM every four beats makes 30 switches in 60 simulated seconds");
 plan.trigger=1;plan.seconds=8;CameraDirector seconds;seconds.frame(run,0,0,false);
 check(seconds.frame(run,1,0,false).camera.position.x>0&&seconds.frame(run,3,0,false).camera.position.x==0&&
       seconds.frame(run,6,0,false).camera.position.x==0&&seconds.frame(run,8,0,false).id==2,"local three-second animation loops before eight-second cut");
 std::swap(plan.shots[1],plan.shots[2]);
 check(seconds.frame(run,15,0,false).next==1&&seconds.frame(run,16,0,false).id==1,"reordering live card preserves seconds clock");
 plan.shots[1].included=false;plan.shots[2].included=false;
 check(seconds.frame(run,24,0,false).next==0&&seconds.frame(run,32,0,false).id==1,"one participating shot disables auto rotation");
 plan.cue=2;plan.automatic=false;++plan.command;
 check(seconds.frame(run,33,0,false).id==2,"manual cut is allowed to an excluded camera");
 plan.shots[1].included=true;plan.shots[2].included=true;plan.random=plan.automatic=true;plan.trigger=2;
 active=seconds.frame(run,34,0,false).id;bool noRepeats=true;
 for(int i=36;i<=96;i+=2){auto f=seconds.frame(run,i,0,false);noRepeats&=f.id!=active;active=f.id;}
 check(noRepeats,"random BPM excludes current camera");
 StageModel gap;gap.cameraOrbit.enabled=true;gap.cameraOrbit.radius=850;gap.cameraOrbit.yaw=35;
 gap.target={20,15,60};gap.lookAtTarget=true;gap.cameraAnimation["radius"].enabled=true;
 gap.cameraAnimation["radius"].put({0,50});gap.cameraAnimation["radius"].put({toTime(2),200});
 gap.program.shots.push_back({2,"B"});gap.program.shots[1].transition=3;
 gap.program.clips={{2,toTime(2),toTime(2)}};
 auto staticRig=gap;staticRig.program.clips.clear();
 const auto expected=evaluateSceneAt(staticRig,0,{},false).camera;
 for(auto t:{0.,1.5,2.}){
    const auto pose=shotAt(gap,toTime(t)).camera;
    check(std::abs(pose.position.z-expected.position.z)<1.e-6&&std::abs(pose.rotation.y-expected.rotation.y)<1.e-6,
          "leading gap and transition start retain the static orbit and aim");
 }
 // A split is an edit, not a new take. Even an in-progress transition must be identical.
 StageModel cutsModel;auto&cp=cutsModel.program;cp.shots.push_back({2,"B"});
 cp.shots[1].rig.camera.position.x=300;cp.shots[1].transition=1;cp.shots[1].ms=400;
 cp.clips={{1,0,toTime(1)},{2,toTime(1),toTime(1)}};
 auto unsplit=cutsModel;check(cp.split(1,toTime(1.1))&&!cp.split(1,toTime(1.1)),"split inside boundaries only");
 for(int i=0;i<500;i++){
    auto a=shotAt(unsplit,toTime(1)+i*1000),splitFrame=shotAt(cutsModel,toTime(1)+i*1000);
    if(a.camera.position.x!=splitFrame.camera.position.x||std::abs(a.cover-splitFrame.cover)>1.e-8)check(false,"splitting inside a fade must not shorten it");
 }
 check(true,"split keeps transition and local phase");
 StageModel blank;blank.program.cards=true;blank.program.shots[0].transition=2;
 CameraDirector fresh;fresh.frame(blank,0,0,false);
 check(fresh.frame(blank,.2,0,false).cover==0,"opening a saved card does not flash white");
 StageModel paused;paused.program.clips=p.clips;paused.program.shots=p.shots;paused.program.playing=true;
 CameraDirector clock;clock.frame(paused,0,0,true);clock.frame(paused,35,35,true);
 paused.program.playing=false;paused.program.cursor=toTime(11);++paused.program.command;
 check(clock.frame(paused,36,5,false).position==11,"pause retains independent camera phase after stage wraps");
 check(shotAt(cutsModel,toTime(1.15)).imageId==1&&shotAt(cutsModel,toTime(1.2)).imageId==0,"history changes at fade midpoint");
 StageModel old;old.cameraLocked=true;old.cameraAnimation["x"].enabled=true;
 old.cameraAnimation["x"].put({0,0});old.cameraAnimation["x"].put({toTime(2),123});
 Layer actor;actor.sourceUuid="src";actor.instanceId="actor";actor.animation["y"].enabled=true;actor.animation["y"].put({toTime(30),10});old.layers.push_back(actor);
 auto*legacy=modelData(old);obs_data_unset_user_value(legacy,"camera_program");obs_data_unset_user_value(legacy,"flat_import");
 auto migrated=readModel(legacy);obs_data_release(legacy);
 check(migrated.cameraLocked&&!migrated.flatImport&&migrated.program.duration()==toTime(30)&&
       shotAt(migrated,toTime(18)).camera.position.x==123,"legacy two-second move holds until end of 30-second layer");
 auto*roundTrip=modelData(migrated);auto migratedAgain=readModel(roundTrip);obs_data_release(roundTrip);
 check(migratedAgain.program.usesLegacyClock()&&playbackEnd(migratedAgain)==30&&evaluateSceneAt(migratedAgain,toTime(30)).camera.position.x==123,"save and reload keeps legacy clock and final pose");
 check(migratedAgain.program.split(0,toTime(6))&&!migratedAgain.program.usesLegacyClock(),"first timeline edit takes over from legacy clock");
 auto*empty=obs_data_create_from_json(R"({"schema_version":8})");auto still=readModel(empty);obs_data_release(empty);
 check(still.program.clips.empty()&&!contentEnd(still),"legacy static project stays static");
 auto*bad=obs_data_create_from_json(R"({"schema_version":8,"camera_program":{"shots":[{"id":1}],"cue":99,"automatic":true,"clips":[{"id":99,"length_us":"1000000"},{"id":1,"length_us":"2000000"}]}})");
 auto recovered=readModel(bad);obs_data_release(bad);
 check(recovered.program.clips.size()==1&&recovered.program.cue==1&&!recovered.program.automatic&&!recovered.migrationNotice.empty(),"lost shot references warn without dropping valid footage");
 StageModel flat;flat.flatImport=true;flat.layers={actor,actor,actor};
 for(int i=0;i<3;++i){flat.layers[i].instanceId=std::to_string(i);flat.layers[i].plane.position.z=0;}
 std::swap(flat.layers[0],flat.layers[2]);flat.camera.position={420,35,-840};
 auto*flatData=modelData(flat);auto flatAgain=readModel(flatData);obs_data_release(flatData);
 check(flatAgain.flatImport&&flatAgain.layers.size()==3&&flatAgain.layers.front().instanceId=="2"&&flatAgain.layers[0].depthOrder>flatAgain.layers[1].depthOrder&&flatAgain.layers[1].depthOrder>flatAgain.layers[2].depthOrder&&flatAgain.layers[0].plane.position.z==0,"flat priority survives reorder, camera movement and save/reload");
 StageModel timed;auto&tp=timed.program;tp.shots.push_back({2,"B"});tp.shots.push_back({3,"C"});
 tp.cards=tp.automatic=timed.mediaLinked=true;tp.trigger=2;tp.firstBeat=.25;timed.mediaOffset=.5;tp.tempoSource=timed.mediaUuid="song";tp.tempoLabel="clicks";
 CameraDirector sync;sync.frame(timed,0,0,false,0.);
 check(sync.frame(timed,.5,0,false,.5).id==1&&sync.frame(timed,.75,0,false,.75).id==2,"detected first beat respects offset");
 timed.mediaUuid="other";auto waiting=sync.frame(timed,2.75,0,false,2.75);
 check(waiting.waiting&&waiting.id==2&&!waiting.next,"replacing linked source suspends stale detected tempo");
 auto*saved=modelData(timed);auto restored=readModel(saved);obs_data_release(saved);
 check(restored.program.tempoSource=="song"&&restored.program.tempoLabel=="clicks","tempo provenance survives reload");
 timed.mediaLinked=false;tp.tempoSource.clear();tp.firstBeat=0;
 std::vector<float> pcm(48000*13);for(int j=0;j<24;++j)for(int k=0;k<960;++k)
     pcm[14400+j*24000+k]=float(.9*std::exp(-double(k)/180)*std::sin(k*2*pi*800/48000));
 const auto detected=audio::analyzePcm(pcm,48000,1);
 check(detected.error.empty()&&detected.confidence>=.35&&std::abs(detected.bpm-120)<1,"analyze synthetic click audio with shared BPM analyzer");
 tp.bpm=detected.bpm;CameraDirector fromAudio;fromAudio.frame(timed,0,0,false);
 check(fromAudio.frame(timed,1.9,0,false).id==1&&fromAudio.frame(timed,2.1,0,false).id==2,"detected tempo drives actual camera scheduler");
 tp.bpm=90;tp.beats=8;for(int n=4;n<=8;++n)tp.shots.push_back({uint32_t(n),"test"});
 CameraDirector endurance;int changes=0;uint32_t prior=1;bool stable=true;
 for(int i=0;i<=1800*60;++i){auto f=endurance.frame(timed,i/60.,0,false);if(f.id!=prior){++changes;prior=f.id;}
   stable&=prior==uint32_t(1+(i/320)%8)&&std::isfinite(f.remaining)&&f.remaining>=0;}
 check(stable&&changes==337,"eight shots: 108001 simulated frames over 30 minutes without timer drift");
 for(int i=0;i<20;++i){tp.hold=true;tp.cards=!tp.cards;++tp.command;tp.cue=prior;
     auto f=endurance.frame(timed,1801+i,0,false);stable&=f.id==prior&&!f.next;}
 check(stable,"twenty mode changes hold the live frame and cancel scheduling");
 tp.hold=false;tp.automatic=false;tp.shots[1].transition=3;tp.shots[1].rig.camera.position.x=400;
 tp.shots[2].transition=3;tp.shots[2].rig.camera.position.x=800;
 tp.cue=2;++tp.command;endurance.frame(timed,1822,0,false);auto halfway=endurance.frame(timed,1822.2,0,false);
 tp.cue=3;++tp.command;auto nextCut=endurance.frame(timed,1822.2,0,false);
 check(std::abs(halfway.camera.position.x-nextCut.camera.position.x)<.001&&endurance.frame(timed,1823,0,false).camera.position.x==800,"rapid cues start at visible pose and do not queue");
 return 0;
}
