#pragma once

#include "math/Vec3.h"

namespace cc::geometry {

struct AABB {
    Vec3 center;
    Vec3 halfExtents;
};

struct Sphere {
    Vec3 center;
    float radius{0.0F};

    void define(const AABB &box) {
        center = box.center;
        radius = box.halfExtents.length();
    }
};

} // namespace cc::geometry
