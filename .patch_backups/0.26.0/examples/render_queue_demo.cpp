#include "cinematic/render_queue.hpp"

#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    Scene scene;
    MeshAssetLibrary meshAssets;
    MaterialLibrary materials;

    const MeshAssetId boxId =
        meshAssets.create(makeBox("QueueBox", {0,0,0}, {1,1,1}));

    if (boxId == 0) {
        std::cerr << "FAIL: mesh asset creation\n";
        return 1;
    }

    Material surface;
    surface.name = "WarmSurface";
    surface.baseColor = {0.8f, 0.25f, 0.1f};
    surface.roughness = 0.4f;

    const MaterialId materialId =
        materials.create("WarmSurface", surface);

    const EntityId parent =
        scene.createNode("Parent", 0, NodeKind::Empty);

    const EntityId object =
        scene.createNode("RenderableBox", parent, NodeKind::Mesh);

    scene.createNode("MissingAsset", 0, NodeKind::Mesh);

    Transform parentTransform;
    parentTransform.position = {2,0,0};

    Transform objectTransform;
    objectTransform.position = {0,3,0};

    if (!scene.setTransform(parent, parentTransform) ||
        !scene.setTransform(object, objectTransform) ||
        !scene.setMeshAsset(object, boxId) ||
        !scene.setMaterial(object, materialId)) {
        std::cerr << "FAIL: scene setup\n";
        return 1;
    }

    RenderQueue queue;

    if (!queue.build(scene, meshAssets, materials)) {
        std::cerr << "FAIL: queue build\n";
        return 1;
    }

    if (queue.size() != 1 ||
        queue.stats().submitted != 1 ||
        queue.stats().skippedMissingMesh != 1) {
        std::cerr << "FAIL: queue counts\n";
        return 1;
    }

    const RenderItem& item = queue.items().front();

    const Vec3 origin =
        transformPoint(item.worldTransform, {0,0,0});

    if (item.entity != object ||
        item.mesh != meshAssets.find(boxId) ||
        item.material != materialId ||
        std::fabs(origin.x - 2.0f) > 1e-5f ||
        std::fabs(origin.y - 3.0f) > 1e-5f ||
        std::fabs(item.materialData.baseColor.x - 0.8f) > 1e-5f) {
        std::cerr << "FAIL: render item data or world transform\n";
        return 1;
    }

    queue.clear();

    if (!queue.empty() || queue.stats().submitted != 0) {
        std::cerr << "FAIL: queue clear\n";
        return 1;
    }

    std::cout
        << "Render queue OK: mesh asset, material, "
        << "parent-child world transform, missing-asset "
        << "rejection and queue reset passed.\n";

    return 0;
}
