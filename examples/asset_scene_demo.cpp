#include "cinematic/scene.hpp"
#include <cassert>
#include <cstdio>
#include <iostream>
using namespace cinematic;

int main() {
    MeshAssetLibrary assets;
    Mesh cube = makeBox("SharedCube", {}, {2,2,2});
    MeshAssetId asset = assets.create(cube);
    assert(asset && assets.size() == 1);
    assert(assets.find(asset)->valid());

    Scene scene;
    EntityId a = scene.createNode("Cube A", 0, NodeKind::Mesh);
    EntityId b = scene.createNode("Cube B", 0, NodeKind::Mesh);
    assert(a && b);
    assert(scene.setMeshAsset(a, asset));
    assert(scene.setMeshAsset(b, asset));

    EntityId copy = scene.duplicateNode(a);
    assert(copy && scene.find(copy)->meshAsset == asset);

    const char* path = "asset_scene_demo.cscene";
    assert(scene.save(path));

    Scene loaded;
    assert(loaded.load(path));
    assert(loaded.find(a)->meshAsset == asset);
    assert(loaded.find(b)->meshAsset == asset);
    assert(loaded.find(copy)->meshAsset == asset);
    std::remove(path);

    Mesh replacement = makeBox("Replacement", {}, {1,1,1});
    assert(assets.update(asset, replacement));
    assert(assets.find(asset)->name == "Replacement");
    assert(!assets.erase(999999));
    assert(assets.erase(asset));
    assert(assets.size() == 0);

    std::cout << "Asset/scene integration OK: shared mesh references, duplication, "
                 "version-3 save/load, update and erase passed.\n";
}
