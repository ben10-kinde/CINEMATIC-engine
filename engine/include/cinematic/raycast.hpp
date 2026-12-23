#pragma once

#include <cstdint>
#include "cinematic/mesh.hpp"

namespace cinematic {

struct Ray {
    Vec3 origin{};
    Vec3 direction{};
};

struct RayHit {
    float distance{};
    Vec3 position{};
    std::uint32_t faceIndex{};
};

bool raycastMesh(
    const Mesh& mesh,
    const Ray& ray,
    RayHit& hit,
    float maxDistance = 1.0e30f
);

}
