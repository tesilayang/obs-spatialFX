#pragma once
#include "core.hpp"
#include <cstddef>
#include <vector>

namespace spatial {
struct SurfaceVertex { Vec3 world; double u=0,v=0; };
struct SurfacePolygon {
 size_t index=0; int kind=0,depthOrder=0;
 std::vector<SurfaceVertex> vertices;
};
struct SurfaceDrawOrder { std::vector<SurfacePolygon> fragments; bool overflow=false; };
SurfacePolygon surfaceQuad(size_t index,int kind,int order,const std::array<Vec3,4>&);
SurfacePolygon clipSurfaceNear(const SurfacePolygon&,const Camera&,double nearDistance=10.001);
// Plane splitting preserves the source UV; transparent fragments are composited back to front.
SurfaceDrawOrder orderSurfaces(const std::vector<SurfacePolygon>&,const Camera&,size_t budget=4096);
}
