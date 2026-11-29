static void checkAssemblyMotion()
{
 StageModel model;
 Layer floor;floor.instanceId="floor-a";floor.sourceUuid="same-floor";floor.importWidth=1000;floor.importHeight=700;floor.plane.position={100,300,0};floor.plane.rotation.x=-90;floor.assembly.role=SurfaceRole::Floor;model.layers.push_back(floor);
 floor.instanceId="floor-b";floor.plane.position={-400,500,200};model.layers.push_back(floor);
 Layer actor;actor.instanceId="actor-a";actor.sourceUuid="same-actor";actor.importWidth=100;actor.importHeight=200;actor.assembly.role=SurfaceRole::Insert;actor.assembly.parentInstanceId="floor-a";actor.plane.position={10,0,-20};model.layers.push_back(actor);
 actor.instanceId="actor-b";actor.assembly.parentInstanceId="floor-b";model.layers.push_back(actor);
 auto&move=model.layers[0].animation["x"];move.enabled=true;move.put({0,100});move.put({6000000,250});move.put({12000000,400});
 ComposeRequest request;request.selectedIds={"actor-a","actor-b"};request.motionId="M04";request.decorationAmount=0;request.loop=true;request.cycles=2;request.alignMotionStart=true;
 std::string error;check(compileComposition(model,request,error),"attached insert motion compiles for independent floors");
 check(model.motionBlocks.empty(),"attached insert motion stores native keys");
 for(TimeUs t:{TimeUs(0),TimeUs(1500000),TimeUs(6000000),TimeUs(12000000)}){
  const auto evaluated=evaluateSceneAt(model,t);
  check(near(evaluated.surfaces[2].anchor.y,300)&&near(evaluated.surfaces[3].anchor.y,500),"horizontal random motion keeps each foot on its own floor");
  check(near(evaluated.authoring[2].plane.position.y,0)&&near(evaluated.authoring[3].plane.position.y,0),"floor translation does not leak into local height keys");
 }
 const auto first=evaluateSceneAt(model,0),middle=evaluateSceneAt(model,6000000),last=evaluateSceneAt(model,12000000);
 check(near(first.surfaces[2].anchor.x,110)&&near(middle.surfaces[2].anchor.x,260)&&near(last.surfaces[2].anchor.x,410),"moving floor contributes once at every local loop boundary");
 check(near(first.surfaces[3].anchor.x,-390)&&near(middle.surfaces[3].anchor.x,-390)&&near(last.surfaces[3].anchor.x,-390),"moving first floor leaves the other floor insert independent");
 const auto recipe=QJsonDocument::fromJson(QByteArray::fromStdString(model.presetInstances.back().definitionSnapshot)).object();
 const auto spaces=recipe["motion_spaces"].toArray();check(spaces.size()==2&&spaces[0].toObject()["space"].toString()=="floor_local"&&spaces[0].toObject()["parent"].toObject()["instance_id"].toString()=="floor-a"&&spaces[1].toObject()["parent"].toObject()["instance_id"].toString()=="floor-b","resolved recipe saves each target local coordinate owner");
 auto*data=modelData(model);auto reload=readModel(data);obs_data_release(data);const auto restored=evaluateSceneAt(reload,6000000);check(near(restored.surfaces[2].anchor.x,260)&&near(restored.surfaces[3].anchor.x,-390),"native insert motion and independent parents survive schema7 persistence");
 auto depth=model;depth.layers[2].animation.clear();depth.layers[3].animation.clear();depth.presetInstances.clear();request.motionId="M02";request.selectedIds={"actor-a"};check(compileComposition(depth,request,error),"local depth push compiles");check(depth.layers[2].animation.count("z")&&!depth.layers[2].animation.count("x")&&!depth.layers[2].animation.count("y"),"insert depth push writes local depth without implicit XY compensation");
 auto append=depth;request.start=13000000;request.motionId="M28";request.cycles=1;const auto before=evaluateSceneAt(append,request.start).authoring[2].plane.position;check(compileComposition(append,request,error),"attached entry appends from current local pose");const auto after=evaluateSceneAt(append,request.start).authoring[2].plane.position;check(near(before.x,after.x)&&near(before.y,after.y)&&near(before.z,after.z),"aligned appended entry preserves authored local first frame");
 auto broken=model;broken.layers[2].animation.clear();broken.layers[2].assembly.parentInstanceId="missing-floor";request.start=0;check(!compileComposition(broken,request,error),"invalid insert floor is rejected before generating motion");
 auto connected=model;connected.layers[0].animation.clear();connected.layers[0].assembly.role=SurfaceRole::Background;connected.layers[1].assembly.role=SurfaceRole::Floor;connected.layers[1].assembly.parentInstanceId="floor-a";connected.layers[1].plane={};request.selectedIds={"floor-b"};request.motionId="M04";check(!compileComposition(connected,request,error)&&error.find("解除接边")!=std::string::npos,"connected panel motion explains that its maintained seam must be released");request.motionId="M25";check(compileComposition(connected,request,error),"connected panel fade preserves geometry and remains legal");
 auto stepped=model;stepped.layers[2].animation.clear();ComposeRequest steps;steps.selectedIds={"actor-a"};steps.motionId="M34";steps.spatialMotion=false;steps.decorationAmount=0;check(compileComposition(stepped,steps,error),"attached planar stepped push compiles");const auto&scale=stepped.layers[2].animation.at("sx");check(scale.keys().front().interpolation==Interpolation::Hold&&near(scale.value(750000,1),1.021)&&near(scale.value(1500000,1),1.042),"attached planar M34 retains discrete steps instead of a smooth pulse");
}
