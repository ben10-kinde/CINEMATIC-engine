#include "cinematic/asset.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>

using namespace cinematic;

int main() {
    MeshAssetLibrary library;

    Mesh original = makeBox("Persistent Character Mesh", {}, {2,3,4});

    // Add a valid four-influence skin record to one vertex.
    auto& skin = original.vertices[0].skin;
    skin.count = 4;
    skin.influences[0] = {0, 0.40f};
    skin.influences[1] = {1, 0.30f};
    skin.influences[2] = {2, 0.20f};
    skin.influences[3] = {3, 0.10f};

    original.vertices[0].color = {0.25f, 0.5f, 0.75f};
    original.vertices[0].uv = {0.125f, 0.875f};

    MeshAssetId originalId = library.create(original);
    assert(originalId != 0);

    const char* path = "persistent_mesh.cmesh";
    assert(library.save(originalId, path));

    MeshAssetLibrary imported;
    MeshAssetId importedId = imported.load(path);
    assert(importedId != 0);

    const Mesh* restored = imported.find(importedId);
    assert(restored);
    assert(restored->name == original.name);
    assert(restored->vertices.size() == original.vertices.size());
    assert(restored->triangles.size() == original.triangles.size());

    const auto& a = original.vertices[0];
    const auto& b = restored->vertices[0];

    assert(std::fabs(a.position.x - b.position.x) < 1e-6f);
    assert(std::fabs(a.normal.z - b.normal.z) < 1e-6f);
    assert(std::fabs(a.color.y - b.color.y) < 1e-6f);
    assert(std::fabs(a.uv.x - b.uv.x) < 1e-6f);
    assert(b.skin.count == 4);

    for (int i = 0; i < 4; ++i) {
        assert(a.skin.influences[i].bone == b.skin.influences[i].bone);
        assert(std::fabs(a.skin.influences[i].weight -
                         b.skin.influences[i].weight) < 1e-6f);
    }

    for (std::size_t i = 0; i < original.triangles.size(); ++i) {
        assert(original.triangles[i].a == restored->triangles[i].a);
        assert(original.triangles[i].b == restored->triangles[i].b);
        assert(original.triangles[i].c == restored->triangles[i].c);
    }

    // A corrupt file must not add an asset.
    {
        std::ofstream bad("corrupt_mesh.cmesh");
        bad << "CINEMATIC_MESH 1\n";
        bad << "\"Broken\"\n";
        bad << "3 1\n";
        bad << "0 0 0 0 1 0 1 1 1 0 0 0";
        for (int i = 0; i < 4; ++i) bad << " 0 0";
        bad << "\n";
        bad << "0 0 0 0 1 0 1 1 1 0 0 0";
        for (int i = 0; i < 4; ++i) bad << " 0 0";
        bad << "\n";
        bad << "0 0 0 0 1 0 1 1 1 0 0 0";
        for (int i = 0; i < 4; ++i) bad << " 0 0";
        bad << "\n";
        bad << "0 1 99\n";
    }

    const std::size_t before = imported.size();
    assert(imported.load("corrupt_mesh.cmesh") == 0);
    assert(imported.size() == before);

    std::remove(path);
    std::remove("corrupt_mesh.cmesh");

    std::cout << "Mesh persistence OK: geometry, UVs, colors, normals, "
                 "four skin influences, topology and corrupt-file rejection passed.\n";
}
