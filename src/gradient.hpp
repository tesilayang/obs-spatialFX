#pragma once
#include "core.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
struct obs_data;
typedef struct obs_data obs_data_t;
namespace spatial {
struct GradientStop {
 std::string id;
 double position=0;
 Vec3 color{1,1,1};
 double alpha=1;
};
struct Gradient {
 std::vector<GradientStop> stops{{"a",0,{1,.85,.6},1},{"b",1,{.1,.2,.4},1}};
};
struct GradientColor {Vec3 color{};double alpha=0;};
bool operator==(const GradientStop&,const GradientStop&);
bool operator==(const Gradient&,const Gradient&);
bool operator!=(const Gradient&,const Gradient&);
// Clamp unsafe values, keep stable IDs and stable order of coincident stops.
void normalizeGradient(Gradient&);
Gradient makeGradient(Vec3 first,Vec3 second);
GradientColor sampleGradient(const Gradient&,double position);
// Linear-light, premultiplied RGBA. Upload as GS_RGBA32F; reuse the GPU texture.
std::array<float,256*4> gradientTexture(const Gradient&);
std::string addGradientStop(Gradient&,double position);
bool removeGradientStop(Gradient&,const std::string&id);
void reverseGradient(Gradient&);
double* gradientValue(Gradient&,const std::string&key);
const double* gradientValue(const Gradient&,const std::string&key);
Gradient readGradient(obs_data_t*,Vec3 first={1,.85,.6},Vec3 second={.1,.2,.4});
void writeGradient(obs_data_t*,const Gradient&);
}
