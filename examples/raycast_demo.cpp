#include "cinematic/raycast.hpp"

#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    Mesh cube = makeBox("Raycast Test", {0,0,0}, {2,2,2});

    RayHit hit{};

    if (!raycastMesh(cube, {{0,0,5}, {0,0,-1}}, hit))
        return 1;

    if (std::fabs(hit.distance - 4.0f) > 0.001f)
        return 2;

    if (std::fabs(hit.position.z - 1.0f) > 0.001f)
        return 3;

    if (hit.faceIndex >= cube.triangles.size())
        return 4;

    if (raycastMesh(cube, {{5,5,5}, {0,0,-1}}, hit))
        return 5;

    if (raycastMesh(cube, {{0,0,5}, {0,0,1}}, hit))
        return 6;

    if (raycastMesh(cube, {{0,0,5}, {0,0,0}}, hit))
        return 7;

    std::cout
        << "Raycasting OK: nearest triangle, hit position, "
        << "miss rejection, behind-ray rejection and "
        << "invalid direction passed.\n";

    return 0;
}
