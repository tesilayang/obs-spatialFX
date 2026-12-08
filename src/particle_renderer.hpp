#pragma once
#include "procedural_source.hpp"
#include <graphics/graphics.h>
#include <memory>
namespace spatial {
struct GeneratorDrawable {
 std::string generatorId;
 Plane plane{};
 double width=1,height=1;
 gs_texture_t*texture=nullptr;
 bool front=true;
};
// Render/destruction require a graphics context. Textures live until the next render.
// Only these at-most-two planes per emitter enter the stage occlusion solver.
class ParticleRenderer {
public:
 ParticleRenderer();~ParticleRenderer();
 std::vector<GeneratorDrawable>render(const std::vector<Generator>&,const std::array<double,16>& ownerOpacity,TimeUs,const std::vector<EvaluatedSurface>&,const Camera&,bool animation=true);
 uint64_t allocations()const;uint64_t passes()const;uint64_t failures()const;uint64_t textureBytes()const;
private:
 struct Impl;std::unique_ptr<Impl>impl;
};
}
