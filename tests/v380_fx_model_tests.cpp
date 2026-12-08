#include "fx_catalog.hpp"
#include <obs.h>
#include <iostream>
using namespace spatial;
namespace {int checks=0,failures=0;void check(bool value,const char*message){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<message<<'\n';}}}
int main(){
 auto*legacy=obs_data_create_from_json(R"JSON({"fx_stack":{"attached":true,"group_states":[{"enabled":false},{"enabled":true}],"effects":[{"id":"FX01.0","enabled":true},{"id":"FX02.0","enabled":true}]}})JSON");
 auto migrated=readFxStack(legacy);obs_data_release(legacy);const auto*blur=findFx(migrated,"FX01.0");const auto*sharpen=findFx(migrated,"FX02.0");check(blur&&!blur->enabled&&sharpen&&sharpen->enabled,"merging categories never activates an effect from a disabled legacy parent group");
 FxStack stack;auto first=makeFx(*fxDefinition("FX01.0"));auto mode=makeFx(*fxDefinition("FX01.1"));mode.values[0]=23;mode.animation["radius"].enabled=true;mode.animation["radius"].put({1000000,42});first.modeStates.push_back(mode);stack.effects.push_back(first);auto*data=obs_data_create();writeFxStack(data,stack);auto loaded=readFxStack(data);obs_data_release(data);
 check(loaded.effects.size()==1&&loaded.effects[0].modeStates.size()==1&&loaded.effects[0].modeStates[0].values[0]==23&&loaded.effects[0].modeStates[0].animation.at("radius").value(1000000,0)==42,"inactive algorithm values and animation survive save and reload");
 auto copied=stack;copied.effects[0].modeStates[0].values[0]=77;copied.effects[0].modeStates[0].animation["radius"].put({1000000,99});check(stack.effects[0].modeStates[0].values[0]==23&&stack.effects[0].modeStates[0].animation["radius"].value(1000000,0)==42,"undo snapshots retain independent mode values and animation");
 mode.modeStates.push_back(makeFx(*fxDefinition("FX01.2")));first.modeStates={mode,makeFx(*fxDefinition("FX03.0")),mode};stack.effects={first};data=obs_data_create();writeFxStack(data,stack);loaded=readFxStack(data);obs_data_release(data);check(loaded.effects.size()==1&&loaded.effects[0].modeStates.size()==1&&loaded.effects[0].modeStates[0].modeStates.empty(),"mode cache accepts one level of distinct algorithms from its own family");
 stack={};auto aa=makeFx(*fxDefinition("FX02.2"));aa.enabled=true;stack.effects.push_back(aa);aa.instanceId="other-aa";aa.animation["strength"].enabled=true;aa.animation["strength"].put({1000000,.6});stack.effects.push_back(aa);data=obs_data_create();writeFxStack(data,stack);loaded=readFxStack(data);obs_data_release(data);check(loaded.effects.size()==2&&loaded.effects[0].enabled&&!loaded.effects[1].enabled&&loaded.effects[1].animation["strength"].keys().size()==1,"duplicate antialias modes are disabled on import while retaining instance data and animation");
 std::cout<<checks<<" checks, "<<failures<<" failures\n";return failures?1:0;
}
