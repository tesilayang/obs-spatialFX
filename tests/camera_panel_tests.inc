// Real Qt mouse/keyboard events; minimal platform, no OBS process or profile writes.
int cameraPanelTests(){
    StageModel m;Layer l;l.instanceId="actor";l.sourceUuid="source";l.importWidth=800;l.importHeight=600;l.label="人物";m.layers.push_back(l);
    CameraEditor editor(&m);editor.timeline->layersOnly=true;StageStats stats;
    CameraPanel panel(&m,&editor,[&]{return stats;},nullptr);
    editor.changed=[&]{panel.refresh();};panel.resize(430,540);panel.show();QApplication::processEvents();
    check(field<QComboBox>(panel,"spatial.camera-choice390")->focusPolicy()==Qt::StrongFocus&&
          field<QComboBox>(panel,"spatial.trigger390")->focusPolicy()==Qt::StrongFocus,
          "scrolling cannot grant wheel focus to shot and trigger selectors");
    auto click=[&](const char*name){field<QPushButton>(panel,name)->click();QApplication::processEvents();};
    auto*mode=field<QComboBox>(panel,"spatial.camera-mode390");
    auto*choice=field<QComboBox>(panel,"spatial.camera-choice390");
    auto*track=field<QWidget>(panel,"spatial.camera-track390");
    check(mode->isVisible()&&!choice->isVisible()&&!track->isVisible()&&!field<QPushButton>(panel,"spatial.camera-copy390")->isVisible(),"compact mode starts with camera keys only");
    mode->setCurrentIndex(1);click("spatial.camera-copy390");click("spatial.camera-copy390");
    mode->setCurrentIndex(0);check(choice->currentIndex()==0&&!choice->isVisible(),"returning to timeline edits primary camera");
    panel.clipAction()->trigger();check(track->isVisible()&&choice->isVisible(),"advanced clips are opt-in");
    click("spatial.clip-add390");choice->setCurrentIndex(1);click("spatial.clip-add390");choice->setCurrentIndex(2);
    auto&p=m.program;const auto b=p.shots[1].id,c=p.shots[2].id;
    check(p.clips.size()==2&&p.shots.size()==3&&b!=c&&p.clips[1].id==b,"create independent shots and timeline references");
    check(!panel.findChild<QWidget*>("spatial.camera-edit390")&&field<QPushButton>(panel,"spatial.camera-copy390")->text()=="增加机位","inline editor replaces framing dialog");
    auto*inspector=field<QWidget>(panel,"spatial.shot-inline390");
    auto*motion=static_cast<CameraEditor*>(field<QWidget>(panel,"spatial.shot-motion390"));
    check(inspector->isVisible()&&motion->timeline->cameraOnly&&motion->active==-1,"real camera timeline inline");
    bool preview=false;double pose=0;
    panel.previewCamera=[&](const Camera*camera){preview=camera!=nullptr;if(camera)pose=camera->position.x;};
    field<QDoubleSpinBox>(*inspector,"spatial.param32.x")->setValue(180);
    check(preview&&pose==180&&p.find(c)->rig.camera.position.x==180&&p.cue==1,"direct timeline edits update selected rig only");
    motion->record();check(p.find(c)->rig.cameraAnimation.at("x").contains(0),"camera records a frame through shared timeline");
    field<QPushButton>(*motion,"spatial.auto-key32")->setChecked(true);motion->seek(toTime(1));motion->editValue(-1,"x",260);
    check(p.find(c)->rig.cameraAnimation.at("x").contains(toTime(1)),"camera adds a second key");
    motion->seek(toTime(.5));check(preview&&pose>180&&pose<260,"scrub previews the interpolated pose");
    click("spatial.end-preview390");check(!preview,"end preview restores program output");
    // Exercise the actual clip dialog, including split phase, undo, and deletion.
    stats.cameraTime=6;panel.refresh();
    QTimer::singleShot(0,qApp,[]{auto*d=QApplication::activeModalWidget();check(d!=nullptr,"clip editor opened");field<QPushButton>(*d,"spatial.split390")->click();});
    click("spatial.clip-edit390");
    check(p.clips.size()==3&&p.clips.back().id==b&&p.clips.back().offset==toTime(2),"split keeps original local motion offset");
    editor.undo();check(p.clips.size()==2,"split undone as one action");
    mode->setCurrentIndex(1);QApplication::processEvents();
    check(!track->isVisible()&&!panel.clipAction()->isChecked()&&choice->isVisible(),"switching to cards clears advanced view");
    auto*list=field<QListWidget>(panel,"spatial.camera-cards390");
    for(int width:{360,520,850}){
        panel.resize(width,620);QApplication::processEvents();
        const auto a=list->visualItemRect(list->item(0)),bRect=list->visualItemRect(list->item(1));
        check(a.bottom()<bRect.top()&&a.width()==bRect.width()&&a.width()<=list->viewport()->width(),"one card per row at each panel width");
    }
    auto mouse=[&](QEvent::Type type,int x,int row){
        QPointF pt(x,list->visualItemRect(list->item(row)).center().y());
        QMouseEvent ev(type,pt,list->viewport()->mapToGlobal(pt),type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
            type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(list->viewport(),&ev);
    };
    auto settings=[&](int row){const int x=list->viewport()->width()-16;
        mouse(QEvent::MouseButtonPress,x,row);mouse(QEvent::MouseButtonRelease,x,row);QApplication::processEvents();};
    settings(1);
    auto y=[motion](QWidget*w){return w->mapTo(motion,QPoint()).y();};
    auto*play=field<QPushButton>(*motion,"spatial.play32");auto*undo=field<QPushButton>(*motion,"spatial.undo32");auto*redo=field<QPushButton>(*motion,"spatial.redo32");
    check(y(play)+play->height()<=y(undo)&&y(undo)==y(redo)&&y(redo)+redo->height()<=y(field<QDoubleSpinBox>(*motion,"spatial.playhead32")),"history between camera playback and time fields");
    check(!QApplication::activeModalWidget()&&inspector->isVisible(),"card settings expand in dock");
    field<QDoubleSpinBox>(*inspector,"spatial.param32.x")->setValue(400);
    check(preview&&pose==400&&p.find(b)->rig.camera.position.x==0&&p.cue==1,"preview is temporary and never cues");
    settings(1);check(!preview&&!inspector->isVisible()&&p.find(b)->rig.camera.position.x==0,"fold cancels draft");
    settings(1);field<QDoubleSpinBox>(*inspector,"spatial.param32.x")->setValue(340);click("spatial.shot-apply390");
    check(!preview&&p.find(b)->rig.camera.position.x==340&&p.cue==1,"inline apply persists without cutting");
    editor.undo();check(p.find(b)->rig.camera.position.x==0,"card edit undo");
    settings(1);field<QDoubleSpinBox>(*inspector,"spatial.param32.x")->setValue(115);panel.hide();panel.show();QApplication::processEvents();
    check(!preview&&!inspector->isVisible(),"leaving dock clears preview");
    auto drag=[&](bool cancel){mouse(QEvent::MouseButtonPress,10,2);mouse(QEvent::MouseMove,10,1);
        if(cancel){QKeyEvent e(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);QApplication::sendEvent(list,&e);}
        mouse(QEvent::MouseButtonRelease,10,1);};
    const auto command=p.command;drag(true);check(p.shots[1].id==b&&p.command==command,"escape cancels drag without a cut");
    drag(false);check(p.shots[1].id==c&&p.clips[1].id==b&&p.command==command,"grip drag reorders without disturbing timeline");
    editor.undo();check(p.shots[1].id==b,"card order undo");editor.redo();check(p.shots[1].id==c,"card order redo");
    field<QComboBox>(panel,"spatial.trigger390")->setCurrentIndex(1);click("spatial.auto390");
    check(p.automatic&&p.following(1)==c,"auto follows edited card order");
    mouse(QEvent::MouseButtonPress,100,2);mouse(QEvent::MouseButtonRelease,100,2);
    check(!p.automatic&&p.cue==b&&field<QPushButton>(panel,"spatial.auto390")->text()=="恢复自动","manual cue takes priority");
    click("spatial.auto390");check(p.automatic,"explicit resume restores rotation");
    click("spatial.auto390");
    QTimer::singleShot(0,qApp,[]{
        auto*d=QApplication::activeModalWidget();check(d!=nullptr,"batch editor opened");
        auto*ms=field<QDoubleSpinBox>(*d,"spatial.cut-ms390");check(!ms->isVisible(),"hard cuts hide duration");
        field<QComboBox>(*d,"spatial.cut390")->setCurrentIndex(2);check(ms->isVisible(),"fade exposes duration");
        ms->setValue(460);field<QDialogButtonBox>(*d,"")->button(QDialogButtonBox::Ok)->click();
    });click("spatial.batch390");
    check(std::all_of(p.shots.begin(),p.shots.end(),[](auto&s){return s.transition==2&&s.ms==460;}),"batch applies transition and milliseconds");
    editor.undo();check(std::all_of(p.shots.begin(),p.shots.end(),[](auto&s){return !s.transition;}),"single undo reverts batch");
    return 0;
}
