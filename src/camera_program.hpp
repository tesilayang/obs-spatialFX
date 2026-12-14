#pragma once
#include "core.hpp"
#include "animation.hpp"
#include <optional>
#include <random>
namespace spatial {
struct StageModel;
struct CameraRig {
    Camera camera{};
    Animation cameraAnimation;
    Orbit cameraOrbit;
    bool cameraLocked=false;
    Vec3 target{};
    bool lookAtTarget=false;
};
struct Shot {
    uint32_t id=1;
    std::string name="A 全景";
    CameraRig rig; // id 1 uses the existing root camera fields for legacy preset compatibility
    TimeUs cycle=toTime(6);
    int transition=0,ms=400;
    bool included=true;
};
struct CameraClip {uint32_t id=1;TimeUs start=0,length=toTime(4),offset=0;TimeUs end()const{return start+length;}};
struct CameraProgram {
    std::vector<Shot> shots{Shot{}};
    std::vector<CameraClip> clips;
    bool legacyTrack=false; // unedited single-camera transport from a pre-3.9 project
    bool usesLegacyClock()const{return legacyTrack&&linked&&!cards&&clips.size()==1&&clips.front().id==1;}
    bool hold=false,cards=false,linked=true,playing=false,automatic=false,random=false,paused=false;
    int trigger=0,beats=4;
    double seconds=5,bpm=120,firstBeat=0;
    // Empty source means a manually set fixed tempo, not a detection result.
    std::string tempoSource,tempoLabel;
    uint32_t cue=1;uint64_t command=0;
    TimeUs cursor=0,loopEnd=0;
    const Shot* find(uint32_t id)const;
    TimeUs duration()const{return clips.empty()?0:std::max(loopEnd,clips.back().end());}
    bool place(CameraClip,int replace=-1);
    bool split(size_t index,TimeUs at);
    TimeUs transitionSpan(size_t index)const;
    double period()const{return trigger==2?60.0*beats/std::max(1.,bpm):seconds;}
    uint32_t following(uint32_t current,uint32_t draw=0)const;
};
struct CameraFrame {
    Camera camera{};
    uint32_t id=1,next=0,imageId=0; // id is the cue, imageId the source visible during a fade
    double cover=0,position=0,remaining=0;
    bool white=false,waiting=false;
};
Camera evaluateRig(const StageModel&,const CameraRig&,TimeUs,bool primary);
CameraFrame shotAt(const StageModel&,TimeUs);
// Owned by the video thread. Commands carry stable ids; reordering a list does not issue a cue.
class CameraDirector {
    uint64_t command=UINT64_MAX;
    uint32_t current=1,draw=0;
    bool cards=false,automatic=false,linkedMedia=false,initialized=false;
    double last=0,elapsed=0,origin=0,position=0,interval=0,lastMedia=-1;
    int64_t beat=0;
    Camera previous{},lastCamera{};
    uint32_t lastId=1,previousId=1;
    bool transitioning=false;
    double transitionLimit=10;
    double lastGridStart=0;
    std::mt19937 rng{std::random_device{}()};
public:
    CameraFrame frame(const StageModel&,double now,double linkedTime,bool transport,std::optional<double> media={},bool mediaPlaying=true);
};
}
