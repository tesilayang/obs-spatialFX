// Included from model.cpp to share the existing orbit, camera and animation codecs.
namespace {
TimeUs cameraTime(obs_data_t*d,const char*key,TimeUs fallback=0){
    try{return std::clamp<TimeUs>(std::stoll(obs_data_get_string(d,key)),0,86400000000LL);}catch(...){return fallback;}
}
void readProgram(obs_data_t*root,CameraProgram&p,std::string&notice){
    auto*d=obs_data_get_obj(root,"camera_program");if(!d)return;
    bool invalid=false;
    p.hold=boolean(d,"hold",false);p.cards=boolean(d,"cards",false);p.linked=boolean(d,"linked",true);
    p.playing=boolean(d,"playing",false);p.paused=boolean(d,"paused",false);
    p.random=boolean(d,"random",false);p.automatic=boolean(d,"automatic",false);
    p.trigger=int(number(d,"trigger",0,0,2));p.seconds=number(d,"seconds",5,.1,3600);
    p.bpm=number(d,"bpm",120,1,1000);p.beats=int(number(d,"beats",4,1,1024));
    p.tempoSource=obs_data_get_string(d,"tempo_source");p.tempoLabel=obs_data_get_string(d,"tempo_label");
    p.firstBeat=number(d,"first_beat",0,0,86400);
    p.command=uint64_t(obs_data_get_int(d,"command"));p.cursor=cameraTime(d,"cursor_us");p.loopEnd=cameraTime(d,"loop_us");
    auto*a=obs_data_get_array(d,"shots");p.shots.clear();invalid=obs_data_array_count(a)>128;
    for(size_t i=0;i<obs_data_array_count(a)&&i<128;++i){
        auto*item=obs_data_array_item(a,i);Shot s;s.id=uint32_t(obs_data_get_int(item,"id"));s.name=obs_data_get_string(item,"name");
        s.included=boolean(item,"included",true);s.cycle=cameraTime(item,"cycle_us",toTime(6));
        s.transition=int(number(item,"transition",0,0,3));s.ms=int(number(item,"ms",400,0,10000));
        if(s.id!=1){auto&r=s.rig;r.camera=readCamera(item);r.target=readVec(item,"camera_target_",{});
            r.lookAtTarget=boolean(item,"look_at",false);r.cameraLocked=boolean(item,"locked",false);
            r.cameraOrbit=readOrbit(item);r.cameraAnimation=readParameterAnimation(item);}
        if(s.id&&!p.find(s.id))p.shots.push_back(std::move(s));else invalid=true;obs_data_release(item);
    }obs_data_array_release(a);if(!p.find(1)){invalid=true;if(p.shots.size()>=128)p.shots.pop_back();p.shots.insert(p.shots.begin(),Shot{});}
    p.cue=uint32_t(obs_data_get_int(d,"cue"));if(!p.find(p.cue)){p.cue=1;invalid=true;}
    a=obs_data_get_array(d,"clips");
    invalid|=obs_data_array_count(a)>4096;
    for(size_t i=0;i<obs_data_array_count(a)&&i<4096;++i){
        auto*item=obs_data_array_item(a,i);
        if(!p.place({uint32_t(obs_data_get_int(item,"id")),cameraTime(item,"start_us"),cameraTime(item,"length_us"),cameraTime(item,"offset_us")}))invalid=true;
        obs_data_release(item);
    }obs_data_array_release(a);
    p.legacyTrack=boolean(d,"legacy_track",false)&&p.clips.size()==1&&p.clips.front().id==1;
    obs_data_release(d);
    if(invalid){
        p.automatic=p.playing=false;
        notice+=" 部分机位或片段引用无效，已保留有效内容。请检查镜头编排并另存工程。";
    }
}

void writeProgram(obs_data_t*root,const CameraProgram&p){
    auto*d=obs_data_create();obs_data_set_bool(d,"hold",p.hold);obs_data_set_bool(d,"cards",p.cards);obs_data_set_bool(d,"linked",p.linked);
    obs_data_set_bool(d,"playing",p.playing);obs_data_set_bool(d,"paused",p.paused);
    obs_data_set_bool(d,"random",p.random);obs_data_set_bool(d,"automatic",p.automatic);
    obs_data_set_bool(d,"legacy_track",p.legacyTrack);
    obs_data_set_string(d,"tempo_source",p.tempoSource.c_str());obs_data_set_string(d,"tempo_label",p.tempoLabel.c_str());
    obs_data_set_int(d,"trigger",p.trigger);obs_data_set_double(d,"seconds",p.seconds);
    obs_data_set_double(d,"bpm",p.bpm);obs_data_set_int(d,"beats",p.beats);obs_data_set_double(d,"first_beat",p.firstBeat);
    obs_data_set_int(d,"cue",p.cue);obs_data_set_int(d,"command",p.command);
    auto time=[](obs_data_t*dest,const char*key,TimeUs t){obs_data_set_string(dest,key,std::to_string(t).c_str());};
    time(d,"cursor_us",p.cursor);time(d,"loop_us",p.loopEnd);
    auto*a=obs_data_array_create();
    for(const auto&s:p.shots){auto*item=obs_data_create();obs_data_set_int(item,"id",s.id);obs_data_set_string(item,"name",s.name.c_str());
        obs_data_set_bool(item,"included",s.included);time(item,"cycle_us",s.cycle);
        obs_data_set_int(item,"transition",s.transition);obs_data_set_int(item,"ms",s.ms);
        if(s.id!=1){const auto&r=s.rig;writeCamera(item,r.camera);writeVec(item,"camera_target_",r.target);
            obs_data_set_bool(item,"look_at",r.lookAtTarget);obs_data_set_bool(item,"locked",r.cameraLocked);
            writeOrbit(item,r.cameraOrbit);writeParameterAnimation(item,r.cameraAnimation);}
        obs_data_array_push_back(a,item);obs_data_release(item);
    }obs_data_set_array(d,"shots",a);obs_data_array_release(a);
    a=obs_data_array_create();for(const auto&c:p.clips){auto*item=obs_data_create();obs_data_set_int(item,"id",c.id);
        time(item,"start_us",c.start);time(item,"length_us",c.length);time(item,"offset_us",c.offset);
        obs_data_array_push_back(a,item);obs_data_release(item);
    }obs_data_set_array(d,"clips",a);obs_data_array_release(a);obs_data_set_obj(root,"camera_program",d);obs_data_release(d);
}
}
