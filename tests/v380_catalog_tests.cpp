#include "fx_catalog.hpp"
#include <iostream>
#include <cstdlib>
void check(bool v,const char*message){if(!v){std::cerr<<message<<'\n';std::exit(1);}}
int main(){
 check(spatial::fxGroups().size()==10,"v380 has ten responsibility groups");
 check(!spatial::fxDefinition("FX07.0"),"rain-window effect removed");
 check(!spatial::fxDefinition("FX05.3"),"local spotlight removed");
 std::cout<<"catalog v380 PASS\n";
}
