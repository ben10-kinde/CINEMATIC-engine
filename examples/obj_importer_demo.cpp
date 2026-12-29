#include "cinematic/obj_importer.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>

using namespace cinematic;

int main() {
    const std::string quad =
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n"
        "vt 0 0\n"
        "vt 1 0\n"
        "vt 1 1\n"
        "vt 0 1\n"
        "vn 0 0 1\n"
        "f -4/1/1 -3/2/1 -2/3/1 -1/4/1\n";

    Mesh mesh;
    std::string error;
    assert(importWavefrontObj(quad, "Quad", mesh, &error));
    assert(mesh.vertices.size() == 4);
    assert(mesh.triangles.size() == 2);
    assert(mesh.vertices[2].uv.x == 1.0f);

    std::string exported;
    assert(exportWavefrontObj(mesh, exported, &error));
    Mesh roundTrip;
    assert(importWavefrontObj(exported, "Round trip", roundTrip, &error));
    assert(roundTrip.vertices.size() == mesh.vertices.size());
    assert(roundTrip.triangles.size() == mesh.triangles.size());

    Mesh unchanged = roundTrip;
    assert(!importWavefrontObj("v 0 0 0\nf 1 2 3\n",
                               "Invalid", roundTrip, &error));
    assert(roundTrip.vertices.size() == unchanged.vertices.size());
    assert(!error.empty());

    assert(!importWavefrontObj(
        "v 0 0 0\\nv 1 0 0\\nv 0 1 0\\nf 1/0 2/0 3/0\\n",
        "Zero index", roundTrip, &error));
    assert(!importWavefrontObj(
        "v nan 0 0\\nv 1 0 0\\nv 0 1 0\\nf 1 2 3\\n",
        "Non-finite", roundTrip, &error));

    assert(!exportWavefrontObj(Mesh{}, exported, &error));
    std::cout << "OBJ import/export regression checks passed\n";
    return 0;
}
