// Native OBS-only smoke test. Use a disposable portable profile, never a user scene.
namespace v390qa {
QImage sample(obs_source_t*source){
    struct Capture {obs_source_t*source;QImage image;};Capture c{source,{}};
    obs_queue_task(OBS_TASK_GRAPHICS,[](void*ptr){
        auto&cap=*static_cast<Capture*>(ptr);
        const auto w=obs_source_get_width(cap.source),h=obs_source_get_height(cap.source);
        if(!w||!h)return;
        obs_enter_graphics();auto*target=gs_texrender_create(GS_RGBA,GS_ZS_NONE);
        if(gs_texrender_begin(target,w,h)){
            struct vec4 zero{};gs_clear(GS_CLEAR_COLOR,&zero,0,0);gs_ortho(0,float(w),0,float(h),-100,100);
            gs_matrix_push();gs_matrix_identity();obs_source_video_render(cap.source);gs_matrix_pop();gs_texrender_end(target);
            auto*surface=gs_stagesurface_create(w,h,GS_RGBA);
            if(surface){gs_stage_texture(surface,gs_texrender_get_texture(target));uint8_t*bytes=nullptr;uint32_t stride=0;
                if(gs_stagesurface_map(surface,&bytes,&stride)){
                    cap.image=QImage(bytes,int(w),int(h),int(stride),QImage::Format_RGBA8888).copy();gs_stagesurface_unmap(surface);
                }gs_stagesurface_destroy(surface);
            }
        }gs_texrender_destroy(target);obs_leave_graphics();
    },&c,true);return c.image;
}
void verifyCameras(){
    auto*p=panel();auto*picker=p->findChild<QComboBox*>("spatial.camera-choice390");auto*cards=p->findChild<QListWidget*>("spatial.camera-cards390");
    auto*layers=p->findChild<QWidget*>("spatial.layers-section390");
    auto*objects=layers?layers->findChild<QComboBox*>("spatial.editor-object"):nullptr;
    check(picker&&cards&&objects&&objects->findData(-1)<0,"dedicated camera editor outside layer timeline");
    if(!picker||!cards||!objects){finish();return;}
    auto*cameras=p->findChild<QWidget*>("spatial.camera-section390");
    auto*assembly=p->findChild<QWidget*>("spatial.assembly-section390");
    auto*inlineBox=p->findChild<QWidget*>("spatial.shot-inline390");
    auto*layerFold=p->findChild<QPushButton*>("spatial.layers-fold390");
    auto*cameraFold=p->findChild<QPushButton*>("spatial.camera-fold390");
    auto*scroll=p->findChild<QScrollArea*>("spatial.editor-scroll33");
    if(!layers||!cameras||!assembly||!inlineBox||!layerFold||!cameraFold||!scroll){check(false,"dock sections exist");finish();return;}
    auto settle=[](){
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        // Nested cards post geometry changes to their parent scroll area in turn.
        QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    };
    settle();check(layers->geometry().bottom()<cameras->y()&&cameras->geometry().bottom()<assembly->y(),"independent layer, camera, assembly cards in priority order");
    cameraFold->setChecked(false);layerFold->setChecked(false);settle();scroll->verticalScrollBar()->setValue(0);
    settle();
    auto onScreen=[scroll](QWidget*w){
        auto*view=scroll->viewport();
        return w&&w->isVisible()&&w->height()>0&&view->rect().contains(QRect(w->mapTo(view,QPoint()),w->size()));
    };
    check(onScreen(layerFold)&&onScreen(cameraFold)&&onScreen(assembly->findChild<QPushButton*>("spatial.structure-expand33"))
        &&layers->geometry().bottom()<cameras->y()&&cameras->geometry().bottom()<assembly->y(),
        "all three folded headers fit together without scrolling or overlap");
    check(p->grab().save(output+"/sections.png"),"collapsed sections screenshot");
    layerFold->setChecked(true);settle();check(p->grab().save(output+"/layer-editor.png"),"layer editor screenshot");
    layerFold->setChecked(false);cameraFold->setChecked(true);settle();
    auto*copy=p->findChild<QPushButton*>("spatial.camera-copy390");
    check(copy&&copy->text()=="增加机位"&&!p->findChild<QWidget*>("spatial.camera-edit390"),"add shot replaces old dialog button");
    auto*edit=inlineBox->findChild<QDoubleSpinBox*>("spatial.param32.x");
    auto*name=inlineBox->findChild<QLineEdit*>("spatial.shot-name390");
    auto*keys=inlineBox->findChild<QWidget*>("spatial.shot-timeline390");
    auto*mode=p->findChild<QComboBox*>("spatial.camera-mode390");
    auto*advanced=p->findChild<QAction*>("spatial.show-clips390");
    auto*track=p->findChild<QWidget*>("spatial.camera-track390");
    auto*play=inlineBox->findChild<QPushButton*>("spatial.play32");
    auto*undo=inlineBox->findChild<QPushButton*>("spatial.undo32");
    auto*redo=inlineBox->findChild<QPushButton*>("spatial.redo32");
    auto*head=inlineBox->findChild<QDoubleSpinBox*>("spatial.playhead32");
    check(edit&&name&&keys&&keys->isVisible()&&!QApplication::activeModalWidget(),"per-shot timeline embedded in dock");
    if(!edit||!name||!keys||!copy||!mode||!advanced||!track||!play||!undo||!redo||!head){check(false,"camera UI controls exist");finish();return;}
    auto y=[p](QWidget*w){return w->mapTo(p,QPoint()).y();};
    auto historyFits=[&]{return undo->isVisible()&&redo->isVisible()&&y(play)+play->height()<=y(undo)&&y(undo)==y(redo)&&y(redo)+redo->height()<=y(head);};
    scroll->verticalScrollBar()->setValue(0);settle();
    check(mode->isVisible()&&y(mode)==y(cameraFold)&&!track->isVisible()&&!copy->isVisible()&&!picker->isVisible()&&!name->isVisible()
        &&y(keys)>y(mode)&&y(keys)-y(mode)-mode->height()<36,"compact timeline starts immediately below mode header");
    check(historyFits(),"timeline undo and redo between playback and time fields");
    check(p->grab().save(output+"/camera-track.png"),"camera timeline screenshot");
    edit->setValue(180);undo->click();check(edit->value()==0,"relocated undo restores camera position");
    redo->click();check(edit->value()==180,"relocated redo reapplies camera position");undo->click();
    click("spatial.end-preview390");mode->setCurrentIndex(1);settle();
    check(copy->isVisible()&&picker->isVisible()&&cards->isVisible()&&!track->isVisible(),"shot management in cards mode");
    click("spatial.camera-copy390");settle();
    auto send=[cards](QEvent::Type type,int x,int y){QPointF pos(x,y);QMouseEvent ev(type,pos,cards->viewport()->mapToGlobal(pos),type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(cards->viewport(),&ev);};
    if(cards->count()!=2){check(false,"second camera created");finish();return;}
    const int settingsX=cards->viewport()->width()-16,settingsY=cards->visualItemRect(cards->item(1)).center().y();
    send(QEvent::MouseButtonPress,settingsX,settingsY);send(QEvent::MouseButtonRelease,settingsX,settingsY);settle();
    name->setText("QA-B");edit->setValue(600);click("spatial.shot-apply390");
    click("spatial.camera-copy390");settle();check(picker->count()==3,"independent copied camera rig");
    mode->setCurrentIndex(0);settle();
    check(!track->isVisible()&&picker->currentIndex()==0&&edit->value()==0,"compact timeline returns to primary rig");
    advanced->trigger();settle();check(track->isVisible()&&picker->isVisible(),"clip scheduling available through More");
    click("spatial.clip-add390");picker->setCurrentIndex(1);click("spatial.clip-add390");
    mode->setCurrentIndex(1);settle();scroll->verticalScrollBar()->setValue(0);settle();
    if(cards->count()!=3){check(false,"three camera cards");finish();return;}
    const auto r0=cards->visualItemRect(cards->item(0)),r1=cards->visualItemRect(cards->item(1)),r2=cards->visualItemRect(cards->item(2));
    check(r0.width()==r1.width()&&r0.bottom()<r1.top()&&r1.bottom()<r2.top(),"one horizontal camera card per row");
    send(QEvent::MouseButtonPress,12,r2.center().y());send(QEvent::MouseMove,12,r1.center().y());send(QEvent::MouseButtonRelease,12,r1.center().y());
    check(picker->itemText(2)=="QA-B","dragging by handle reorders the cards");
    auto*s=stageSource();auto*d=currentSettings(s);auto*program=obs_data_get_obj(d,"camera_program");auto*clips=obs_data_get_array(program,"clips");
    check(obs_data_get_int(program,"cue")==1&&obs_data_array_count(clips)==2,"drag does not cut or change timeline clips");
    obs_data_array_release(clips);obs_data_release(program);obs_data_release(d);obs_source_release(s);
    const int right=cards->viewport()->width()-16;
    send(QEvent::MouseButtonPress,right,r1.center().y());send(QEvent::MouseButtonRelease,right,r1.center().y());settle();
    check(inlineBox->isVisible()&&keys->isVisible()&&!QApplication::activeModalWidget(),"settings expand without a modal");
    check(historyFits(),"card undo and redo between playback and time fields");
    auto*activeStage=stageSource();
    edit->setValue(0);settle();auto image=sample(activeStage);
    check(!image.isNull()&&image.pixelColor(80,80).red()>200,"centering the draft shows the foreground layer");
    edit->setValue(750);settle();image=sample(activeStage);
    check(!image.isNull()&&image.pixelColor(80,80).alpha()<10,"temporary card motion preview reaches stage GPU");
    scroll->ensureWidgetVisible(keys,0,140);settle();check(p->grab().save(output+"/card-settings.png"),"inline card settings screenshot");
    click("spatial.shot-close390");settle();image=sample(activeStage);obs_source_release(activeStage);
    check(!inlineBox->isVisible()&&!image.isNull()&&image.pixelColor(80,80).red()>200,"cancelling restores live camera output");
    scroll->verticalScrollBar()->setValue(0);settle();
    send(QEvent::MouseButtonPress,100,r2.center().y());send(QEvent::MouseButtonRelease,100,r2.center().y());
    QTimer::singleShot(500,qApp,[]{
        auto*s=stageSource();if(!s){check(false,"live camera stage");finish();return;}
        const auto image=sample(s);obs_source_release(s);image.save(output+"/camera-B.png");
        check(!image.isNull()&&image.pixelColor(80,80).alpha()<10,"manual camera changes actual GPU output");
        auto*t=panel()->findChild<QComboBox*>("spatial.trigger390");if(t)t->setCurrentIndex(2);
        click("spatial.auto390");QTimer::singleShot(2350,qApp,[]{
            auto*s=stageSource();if(!s){check(false,"stage still present");finish();return;}
            const auto back=sample(s);obs_source_release(s);
            check(!back.isNull()&&back.pixelColor(80,80).red()>200,"BPM sequence wraps from bottom card to A");
            click("spatial.auto390");
            QTimer::singleShot(0,qApp,[]{auto*d=QApplication::activeModalWidget();if(!d)return;
                auto*method=d->findChild<QComboBox*>("spatial.cut390");auto*ms=d->findChild<QDoubleSpinBox*>("spatial.cut-ms390");auto*actions=d->findChild<QDialogButtonBox*>();
                if(!method||!ms||!actions){d->close();return;}method->setCurrentIndex(3);ms->setValue(420);actions->button(QDialogButtonBox::Ok)->click();});
            click("spatial.batch390");
            auto checkAll=[](int method,int ms){auto*stage=stageSource();auto*state=currentSettings(stage);auto*p=obs_data_get_obj(state,"camera_program");auto*a=obs_data_get_array(p,"shots");
                bool valid=obs_data_array_count(a)==3;for(size_t i=0;i<obs_data_array_count(a);++i){auto*s=obs_data_array_item(a,i);
                    valid&=obs_data_get_int(s,"transition")==method&&obs_data_get_int(s,"ms")==ms;obs_data_release(s);}
                obs_data_array_release(a);obs_data_release(p);obs_data_release(state);obs_source_release(stage);return valid;};
            check(checkAll(3,420),"batch transition applied to all three cameras");click("spatial.undo32");
            check(checkAll(0,400),"one undo reverts the entire transition batch");finish();
        });
    });
}
void capture(bool swapped){
    auto*s=stageSource();if(!s){check(false,"stage exists");finish();return;}
    auto*d=currentSettings(s);auto*a=obs_data_get_array(d,"layers");
    bool good=obs_data_get_bool(d,"flat_import")&&obs_data_array_count(a)==2;
    if(good){auto*front=obs_data_array_item(a,0),*back=obs_data_array_item(a,1);
        good=obs_data_get_int(front,"depth_order")>obs_data_get_int(back,"depth_order")&&obs_data_get_double(front,"z")==0&&obs_data_get_double(back,"z")==0;
        obs_data_release(front);obs_data_release(back);
    }check(good,"two common-plane layers, row zero in front");obs_data_array_release(a);obs_data_release(d);
    const auto image=sample(s);obs_source_release(s);
    check(!image.isNull(),"GPU readback of plugin output");
    if(!image.isNull()){
        image.save(output+(swapped?"/after.png":"/before.png"));const auto c=image.pixelColor(80,80);
        check(swapped?c.red()>200&&c.blue()<40:c.blue()>200&&c.red()<40,QString("top row pixel: ")+c.name());
    }

    auto*t=panel()->findChild<QWidget*>("spatial.timeline32");if(!t){check(false,"timeline exists");finish();return;}
    auto send=[&](QEvent::Type type,int y){QPointF pos(75,y);QMouseEvent ev(type,pos,t->mapToGlobal(pos),type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(t,&ev);};
    const int y=45+27*t->property("firstLayerRow").toInt();
    if(swapped){
        auto count=[](){auto*stage=stageSource();auto*state=currentSettings(stage);auto*layers=obs_data_get_array(state,"layers");
            const auto size=obs_data_array_count(layers);obs_data_array_release(layers);obs_data_release(state);obs_source_release(stage);return size;};
        auto*scroll=panel()->findChild<QScrollArea*>("spatial.editor-scroll33");
        if(scroll)scroll->ensureWidgetVisible(t,0,0);
        for(bool accept:{false,true}){
            t->setFocus(Qt::MouseFocusReason);
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            send(QEvent::MouseButtonPress,y);send(QEvent::MouseButtonRelease,y);
            // A response must belong to this key press, even if no dialog opened.
            bool opened=false;QTimer response;
            QObject::connect(&response,&QTimer::timeout,&response,[&]{
                auto*dialog=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                if(!dialog||dialog->objectName()!="spatial.confirm-remove-object364")return;
                response.stop();opened=true;
                check(dialog->defaultButton()==dialog->button(QMessageBox::Cancel),"Delete defaults to cancel");
                dialog->button(accept?QMessageBox::Yes:QMessageBox::Cancel)->click();
            });
            response.start(10);
            QKeyEvent key(QEvent::KeyPress,Qt::Key_Delete,Qt::NoModifier);QApplication::sendEvent(t,&key);
            response.stop();
            QKeyEvent up(QEvent::KeyRelease,Qt::Key_Delete,Qt::NoModifier);QApplication::sendEvent(t,&up);
            check(opened,accept?"confirmation opened for removal":"confirmation opened for cancellation");
            check(count()==(accept?1:2),accept?"confirmed Delete removes one layer":"cancel Delete keeps both layers");
        }
        auto*red=obs_get_source_by_name("QA-red");check(red!=nullptr,"original OBS source retained");obs_source_release(red);
        click("spatial.undo32");check(count()==2,"undo restores layer in live OBS");
        auto*restored=stageSource();auto frame=sample(restored);obs_source_release(restored);
        check(!frame.isNull()&&frame.pixelColor(80,80).red()>200,"undo restores the foreground before camera tests");
        verifyCameras();return;
    }
    send(QEvent::MouseButtonPress,y);send(QEvent::MouseMove,y+27);send(QEvent::MouseButtonRelease,y+27);
    QTimer::singleShot(700,qApp,[]{capture(true);});
}
void run(){
    auto*p=panel();auto*root=obs_frontend_get_current_scene();auto*scene=root?obs_scene_from_source(root):nullptr;
    auto*existing=stageSource();const bool occupied=existing!=nullptr;obs_source_release(existing);
    if(!scene||occupied){check(false,"requires a clean isolated scene");obs_source_release(root);finish();return;}
    for(int i=0;i<2;++i){
        const auto path=output+QString("/layer-%1.png").arg(i);QImage image(320,240,QImage::Format_RGBA8888);image.fill(i?Qt::blue:Qt::red);image.save(path);
        auto*d=obs_data_create();obs_data_set_string(d,"file",path.toUtf8().constData());
        auto*source=obs_source_create("image_source",i?"QA-blue":"QA-red",d,nullptr);obs_data_release(d);
        check(source&&obs_scene_add(scene,source),"add image fixture");obs_source_release(source);
    }obs_source_release(root);click("spatial.create-stage");
    check(!p->findChild<QDoubleSpinBox*>("spatial.depth-order")&&!p->findChild<QWidget*>("spatial.import-all"),"no manual priority or legacy bulk import");
    auto*detail=p->findChild<QPushButton*>("spatial.light-advanced390");
    auto*guide=p->findChild<QLabel*>("spatial.light-guide390");auto*master=p->findChild<QCheckBox*>("spatial.fx-enabled");
    check(detail&&!detail->isChecked()&&guide&&!guide->text().isEmpty(),"lighting guide and collapsed advanced fields");
    if(master&&guide){auto before=guide->text();master->click();check(guide->text()!=before,"lighting guide follows master switch");master->click();}
    auto*assembly=p->findChild<QPushButton*>("spatial.structure-expand33");check(assembly&&!assembly->isChecked(),"assembly collapsed for 2D workflow");
    QTimer::singleShot(0,qApp,[]{
        auto*d=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!d)return;
        auto*list=d->findChild<QListWidget*>("spatial.import-list390");
        if(list&&list->count())list->item(0)->setCheckState(Qt::Checked);
        d->reject();
    });click("spatial.import-layers390");
    {
        auto*stage=stageSource();auto*state=currentSettings(stage);auto*layers=obs_data_get_array(state,"layers");
        check(obs_data_array_count(layers)==0,"cancelled checked import leaves stage empty");
        obs_data_array_release(layers);obs_data_release(state);obs_source_release(stage);
    }
    QTimer::singleShot(0,qApp,[]{auto*d=QApplication::activeModalWidget();if(!d)return;
        auto*list=d->findChild<QListWidget*>("spatial.import-list390");auto*ok=d->findChild<QPushButton*>("spatial.import-confirm390");
        check(list&&ok&&!ok->isEnabled(),"selection required");if(!list||!ok){d->close();return;}
        for(int i=0;i<list->count();++i)if(list->item(i)->text().startsWith("QA-"))list->item(i)->setCheckState(Qt::Checked);
        if(ok->isEnabled())ok->click();else d->close();
    });click("spatial.import-layers390");QTimer::singleShot(1000,qApp,[]{capture(false);});
}
}
