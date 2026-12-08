#pragma once
#include "animation.hpp"
#include "spatial_assembly.hpp"
#include <cstdint>
#include <string>
#include <vector>
struct obs_data;
typedef struct obs_data obs_data_t;
namespace spatial {
enum class GeneratorType { Rain, Snow, Sakura, Confetti, Dust, Ember, Fireworks, Fire, Cloud, Sea,
                           CrossSparkle, Bokeh, NeonHeart };
constexpr int kGeneratorTypeCount = int(GeneratorType::NeonHeart) + 1;
constexpr bool generatorUsesParticles(GeneratorType type)
{
 return type != GeneratorType::Fire && type != GeneratorType::Cloud && type != GeneratorType::Sea;
}
enum class GeneratorSide { Front, Back, Both };
struct Generator {
 std::string id,label,targetInstanceId;
 // Empty for scene objects. Layer effects always use their owner's local frame.
 std::string ownerInstanceId;
 GeneratorType type=GeneratorType::Rain;
 GeneratorSide side=GeneratorSide::Both;
 bool enabled=false,locked=false;
 Plane plane{};
 double width=1280,height=720,frontRatio=.5,opacity=1;
 Vec3 color{.7,.85,1},color2{1,.4,.06};
 // Algorithm parameters and their stable animation paths are shared with the UI.
 std::map<std::string,double> values;
 Animation animation;
};
struct EvaluatedGenerator {
 Generator state;
 Plane plane{};
 Vec3 cameraFront{0,0,-1};
 uint32_t frontCount=0,backCount=0;
 double seconds=0;
 bool active=false;
};
Generator makeGenerator(GeneratorType);
const char*generatorTypeId(GeneratorType);
const char*generatorTypeLabel(GeneratorType);
const std::vector<Parameter>&generatorParameters(GeneratorType);
double generatorValue(const Generator&,const std::string&);
bool setGeneratorValue(Generator&,const std::string&,double);
Generator generatorAt(const Generator&,TimeUs,bool animation=true);
EvaluatedGenerator evaluateGenerator(const Generator&,TimeUs,const std::vector<EvaluatedSurface>&,const Camera&,bool animation=true);
std::vector<Generator> readGenerators(obs_data_t*);
void writeGenerators(obs_data_t*,const std::vector<Generator>&);
}
