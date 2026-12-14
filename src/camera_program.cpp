#include "camera_program.hpp"
#include "model.hpp"
#include "presets/presets.hpp"
#include <algorithm>
namespace spatial {
const Shot* CameraProgram::find(uint32_t id)const{
    for(const auto&s:shots)if(s.id==id)return &s;
    return nullptr;
}
bool CameraProgram::place(CameraClip c,int replace){
    constexpr TimeUs limit=86400000000LL;
    if(replace<0&&clips.size()>=4096)return false;
    if(!find(c.id)||c.start<0||c.start>=limit||c.length<1000||c.length>limit-c.start||c.offset<0||c.offset>limit||replace < -1||replace>=int(clips.size()))return false;
    for(int i=0;i<int(clips.size());++i)if(i!=replace&&clips[i].start<c.end()&&clips[i].end()>c.start)return false;
    legacyTrack=false;
    if(replace>=0)clips.erase(clips.begin()+replace);
    clips.insert(std::lower_bound(clips.begin(),clips.end(),c.start,[](const auto&a,TimeUs t){return a.start<t;}),c);return true;
}
bool CameraProgram::split(size_t index,TimeUs at){
    if(index>=clips.size()||clips.size()>=4096)return false;
    auto right=clips[index];
    if(at<right.start+1000||at>right.end()-1000)return false;
    const auto left=at-right.start;
    if(right.offset>86400000000LL-left)return false;
    legacyTrack=false;
    right.offset+=left;right.start=at;right.length-=left;
    clips.insert(clips.begin()+index+1,right);clips[index].length=left;
    return true;
}
static bool continuous(const CameraClip&a,const CameraClip&b){
    return a.id==b.id&&a.end()==b.start&&a.offset+a.length==b.offset;
}
TimeUs CameraProgram::transitionSpan(size_t index)const{
    if(index>=clips.size())return 0;
    size_t end=index;
    while(end+1<clips.size()&&continuous(clips[end],clips[end+1]))++end;
    return clips[end].end()-clips[index].start;
}
uint32_t CameraProgram::following(uint32_t current,uint32_t draw)const{
    if(shots.empty())return 0;
    size_t start=0,count=0;
    for(size_t n=0;n<shots.size();++n){if(shots[n].id==current)start=n+1;else if(shots[n].included)++count;}
    if(!count)return 0;
    size_t skip=random?draw%count:0;
    for(size_t n=0;n<shots.size();++n){const auto&s=shots[(start+n)%shots.size()];if(s.included&&s.id!=current){if(!skip)return s.id;--skip;}}
    return 0;
}
Camera evaluateRig(const StageModel&m,const CameraRig&r,TimeUs time,bool primary){
    auto v=[&](const char*id,double base){auto i=r.cameraAnimation.find(id);
        double value=i==r.cameraAnimation.end()?base:i->second.value(time,base);
        return value+(primary?presets::motionOffset(m,"camera",id,time):0.);};
    auto c=r.camera;const auto&o=r.cameraOrbit;
    const Vec3 target{v("tx",r.target.x),v("ty",r.target.y),v("tz",r.target.z)};
    c.position=o.enabled?add(target,rotate({0,0,-v("radius",o.radius)},{v("pitch",o.pitch),v("yaw",o.yaw),0})):Vec3{v("x",c.position.x),v("y",c.position.y),v("z",c.position.z)};
    c.rotation={v("rx",c.rotation.x),v("ry",c.rotation.y),v("rz",c.rotation.z)};
    c.fov=std::clamp(v("fov",c.fov),10.,140.);return r.lookAtTarget?lookAt(c,target):c;
}
static Camera sampleRig(const StageModel&m,const Shot&s,TimeUs t){
    const auto&r=s.id==1?static_cast<const CameraRig&>(m):s.rig;
    return evaluateRig(m,r,s.cycle>0?t%s.cycle:t,s.id==1);
}
static void transit(CameraFrame&f,const Camera&from,const Shot&s,double since,double limit){
    const double length=std::min(s.ms*.001,limit);
    if(!s.transition||length<=0||since>=length)return;
    double t=std::clamp(since/length,0.,1.);
    if(s.transition!=3){f.white=s.transition==2;f.cover=1-std::abs(2*t-1);if(t<.5)f.camera=from;return;}
    t=t*t*(3-2*t);auto angle=[t](double a,double b){return a+std::remainder(b-a,360.)*t;};
    auto&c=f.camera;c.position=add(from.position,multiply(sub(c.position,from.position),t));
    c.rotation={angle(from.rotation.x,c.rotation.x),angle(from.rotation.y,c.rotation.y),angle(from.rotation.z,c.rotation.z)};
    c.fov=from.fov+(c.fov-from.fov)*t;
}
// Leading gaps show the primary rig without any animation or motion blocks.
static Camera staticPrimary(const StageModel&m){
    CameraRig rig;
    rig.camera=m.camera;rig.cameraOrbit=m.cameraOrbit;
    rig.target=m.target;rig.lookAtTarget=m.lookAtTarget;
    return evaluateRig(m,rig,0,false);
}
CameraFrame shotAt(const StageModel&m,TimeUs time){
    const auto&p=m.program;CameraFrame f;f.camera=m.camera;
    if(!p.duration())return f;
    const auto t=std::max<TimeUs>(0,time)%p.duration();f.position=toSeconds(t);
    auto it=std::upper_bound(p.clips.begin(),p.clips.end(),t,[](TimeUs a,const auto&b){return a<b.start;});
    if(it==p.clips.begin()){f.camera=staticPrimary(m);return f;}
    const auto&c=*--it;const auto*s=p.find(c.id);if(!s)return f;
    const auto local=std::min(t-c.start,c.length-1);f.id=c.id;f.camera=sampleRig(m,*s,local+c.offset);
    // A split inside a fade must not create a second cut or shorten the first.
    if(s->transition&&s->ms>0&&t<c.end()){
        auto first=it;
        while(first!=p.clips.begin()&&continuous(*(first-1),*first))--first;
        const auto since=t-first->start;
        if(since<TimeUs(s->ms)*1000){
            const bool leadingGap=first==p.clips.begin()&&first->start>0;
            const auto&prev=first==p.clips.begin()?p.clips.back():*(first-1);
            const auto fromId=leadingGap?1u:prev.id;
            if(const auto*old=p.find(fromId);old&&fromId!=c.id){
                const auto span=p.transitionSpan(size_t(first-p.clips.begin()));
                const auto from=leadingGap?staticPrimary(m):sampleRig(m,*old,prev.offset+prev.length-1);
                transit(f,from,*s,toSeconds(since),toSeconds(span));
                if(s->transition!=3&&2*since<std::min(span,TimeUs(s->ms)*1000))f.imageId=fromId;
            }
        }
    }
    return f;
}
CameraFrame CameraDirector::frame(const StageModel&m,double now,double linkedTime,bool transport,std::optional<double> media,bool mediaPlaying){
    const auto&p=m.program;
    const double dt=initialized?std::max(0.,now-last):0.;last=now;
    const bool changed=command!=p.command||cards!=p.cards;
    command=p.command;cards=p.cards;
    // Switching control surfaces is not itself a cut. Freeze the last composition
    // until the operator cues a card, starts rotation, plays or scrubs the track.
    if(p.hold){
        if(!initialized||!p.find(lastId)){
            const auto*s=p.find(p.cue);lastId=s?s->id:1;
            lastCamera=s?sampleRig(m,*s,0):m.camera;
        }
        initialized=true;automatic=false;transitioning=false;current=lastId;
        CameraFrame f;f.id=lastId;f.camera=lastCamera;f.position=cards?elapsed:toSeconds(p.cursor);return f;
    }
    if(!p.cards){
        if(changed)position=toSeconds(p.cursor);
        else if(p.playing)position+=dt;
        if(p.linked&&transport)position=linkedTime;
        auto f=shotAt(m,toTime(position));lastCamera=f.camera;lastId=f.id;initialized=true;automatic=false;return f;
    }
    auto cut=[&](uint32_t id,double limit){
        previous=lastCamera;previousId=lastId;transitioning=initialized&&lastId!=id;
        transitionLimit=limit;current=id;elapsed=0;draw=rng();
    };
    if(changed||!p.find(current)){cut(p.find(p.cue)?p.cue:1,10.);automatic=false;}
    else if(!p.paused)elapsed+=dt;
    const bool useMedia=m.mediaLinked&&p.trigger==2;
    const bool staleTempo=useMedia&&!p.tempoSource.empty()&&p.tempoSource!=m.mediaUuid;
    const double gridStart=useMedia?p.firstBeat+m.mediaOffset:0.;
    const bool running=p.automatic&&p.trigger!=0&&!p.paused&&
        std::count_if(p.shots.begin(),p.shots.end(),[](const Shot&s){return s.included;})>=2;
    const auto period=std::max(.001,p.period());
    const double clock=useMedia?media.value_or(0):now;
    const bool discontinuity=useMedia&&(lastMedia<0||clock<lastMedia-.001||clock-lastMedia>dt+.25);
    auto grid=[&]{return std::max<int64_t>(-1,int64_t(std::floor((clock-origin)/period+1.e-9)));};
    if(!automatic||period!=interval||discontinuity||linkedMedia!=useMedia||gridStart!=lastGridStart){
        origin=useMedia?gridStart:now;lastGridStart=gridStart;beat=grid();
    }
    interval=period;linkedMedia=useMedia;lastMedia=media.value_or(-1);
    automatic=running&&!staleTempo&&(!useMedia||(media&&mediaPlaying));
    const auto index=grid();
    if(automatic&&index>beat){if(auto next=p.following(current,draw))cut(next,period);beat=index;}
    CameraFrame f;f.id=current;f.position=elapsed;f.waiting=running&&!automatic;
    if(automatic){f.next=p.following(current,draw);f.remaining=std::max(0.,origin+(beat+1)*period-clock);}
    if(const auto*s=p.find(current)){
        f.camera=sampleRig(m,*s,toTime(elapsed));
        if(transitioning){
            const auto duration=std::min(transitionLimit,s->ms*.001);
            if(!s->transition||elapsed>=duration)transitioning=false;
            else {
                transit(f,previous,*s,elapsed,transitionLimit);
                if(s->transition!=3&&elapsed<duration*.5)f.imageId=previousId;
            }
        }
    }else f.camera=m.camera;
    initialized=true;lastCamera=f.camera;lastId=f.id;return f;
}
}
