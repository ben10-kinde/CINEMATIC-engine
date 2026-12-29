#include "cinematic/project.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

using namespace cinematic;

int main() {
    const std::string path = "build-termux/project_roundtrip.cinematic";
    std::error_code ec;
    std::filesystem::remove_all(path, ec);

    Project source;
    source.name = "Cinematic Test Project";
    source.vfxEmitter.emissionRate = 35.0f;
    source.vfxEmitter.particleLifetime = 2.5f;
    source.vfxEmitter.particleSize = 0.3f;
    source.vfxEmitter.gravity = {0.0f, -2.4f, 0.0f};
    source.vfxEmitter.maximumParticles = 120;
    source.vfxEmitter.initialVelocity = {1.1f, 2.2f, -0.4f};
    NodeDefinition scalar;
    scalar.name = "Scalar";
    scalar.category = "Input";
    scalar.outputs.push_back({"Value", NodePinType::Float});
    NodeDefinition add;
    add.name = "Add";
    add.category = "Math";
    add.inputs.push_back({"A", NodePinType::Float});
    add.inputs.push_back({"B", NodePinType::Float});
    add.outputs.push_back({"Value", NodePinType::Float});
    const auto scalarA = source.materialGraph.addNode(scalar);
    const auto scalarB = source.materialGraph.addNode(scalar);
    const auto addNode = source.materialGraph.addNode(add);
    if (!scalarA || !scalarB || !addNode ||
        !source.materialGraph.connect(scalarA, "Value", addNode, "A") ||
        !source.materialGraph.connect(scalarB, "Value", addNode, "B")) {
        std::cerr << "Could not build test material graph.\\n";
        return 18;
    }

    Mesh mesh = makeBox("Test Cube", {}, {1,1,1});
    const auto meshId = source.meshes.create(mesh);
    if (!meshId) return 1;

    Material material;
    material.baseColor = {0.2f, 0.5f, 0.9f};
    material.roughness = 0.35f;
    const auto materialId = source.materials.create("Blue Material", material);

    const auto node = source.scene.createNode(
        "Cube", 0, NodeKind::Mesh);

    if (!node ||
        !source.scene.setMeshAsset(node, meshId) ||
        !source.scene.setMaterial(node, materialId))
        return 2;

    Light light;
    light.name = "Key Light";
    light.type = LightType::Directional;
    light.intensity = 2.5f;

    if (!source.lighting.add(light)) return 3;

    Skeleton skeleton;
    Transform rootBind;
    Transform armBind;
    armBind.position = {0, 1, 0};

    if (!skeleton.addBone("Root", -1, rootBind) ||
        !skeleton.addBone("Arm", 0, armBind))
        return 4;

    source.skeletons.push_back(skeleton);

    AnimationClip clip;
    clip.name = "Arm Motion";

    Transform start = armBind;
    Transform finish = armBind;
    finish.rotationEuler.z = 1.0f;

    if (!clip.addKey(1, 0.0f, start, 2) ||
        !clip.addKey(1, 1.0f, finish, 2))
        return 5;

    source.animations.push_back(clip);

    if (!source.valid() || !source.save(path)) {
        std::cerr << "Project save failed.\n";
        return 6;
    }

    Project loaded;
    if (!loaded.load(path)) {
        std::cerr << "Project load failed.\n";
        return 7;
    }

    if (loaded.materialGraph.nodeCount() != 3 ||
        loaded.materialGraph.connectionCount() != 2 ||
        !loaded.materialGraph.validate()) {
        std::cerr << "Material node graph round trip failed.\\n";
        return 19;
    }

    if (std::fabs(loaded.vfxEmitter.emissionRate - 35.0f) > 1e-5f ||
        loaded.vfxEmitter.maximumParticles != 120 ||
        std::fabs(loaded.vfxEmitter.gravity.y + 2.4f) > 1e-5f ||
        std::fabs(loaded.vfxEmitter.initialVelocity.z + 0.4f) > 1e-5f) {
        std::cerr << "VFX project settings mismatch.\n";
        return 16;
    }

    if (loaded.name != source.name ||
        loaded.scene.nodes().size() != 1 ||
        loaded.meshes.size() != 1 ||
        loaded.materials.all().size() != 1 ||
        loaded.lighting.size() != 1 ||
        loaded.skeletons.size() != 1 ||
        loaded.animations.size() != 1) {
        std::cerr << "Project round-trip mismatch.\n";
        return 8;
    }

    const auto* loadedNode = loaded.scene.find(node);
    if (!loadedNode ||
        loadedNode->meshAsset != meshId ||
        loadedNode->material != materialId ||
        loaded.skeletons[0].bones.size() != 2 ||
        loaded.animations[0].tracks.size() != 1 ||
        loaded.animations[0].tracks[0].keys.size() != 2) {
        std::cerr << "Project reference or animation mismatch.\n";
        return 9;
    }


    // Verify that saving removes stale mesh files.
    {
        const auto stalePath =
            std::filesystem::path(path) / "assets" / "meshes" / "999999.mesh";

        std::ofstream stale(stalePath);
        if (!stale) return 11;
        stale << "STALE ASSET\n";
        stale.close();

        if (!source.save(path) || std::filesystem::exists(stalePath)) {
            std::cerr << "Stale asset cleanup test failed.\n";
            return 12;
        }
    }

    // Invalid project data must not overwrite the saved project.
    {
        Project invalid = source;
        invalid.animations[0].tracks[0].keys[0].local.position.x =
            std::numeric_limits<float>::quiet_NaN();

        if (invalid.valid() || invalid.save(path)) {
            std::cerr << "Invalid project validation test failed.\n";
            return 13;
        }

        Project preserved;
        if (!preserved.load(path) || preserved.name != source.name) {
            std::cerr << "Saved project preservation test failed.\n";
            return 14;
        }
    }

    // Project validation must reject unsafe particle emitter settings.
    {
        Project invalidVfx = source;
        invalidVfx.vfxEmitter.maximumParticles = 257;
        if (invalidVfx.valid() || invalidVfx.save(path)) {
            std::cerr << "Invalid VFX settings validation failed.\n";
            return 17;
        }
    }

    // Animation keys must reject infinite transform components.
    {
        AnimationClip invalidClip;
        Transform invalidTransform;
        invalidTransform.scale.y =
            std::numeric_limits<float>::infinity();

        if (invalidClip.addKey(0, 0.0f, invalidTransform, 1)) {
            std::cerr << "Non-finite animation key test failed.\n";
            return 15;
        }
    }

    // Verify a failed load does not replace the active project.
    {
        std::ofstream corrupt(
            path + "/lighting/lighting.dat",
            std::ios::trunc);
        corrupt << "INVALID FILE\n";
    }

    const std::string oldName = loaded.name;
    if (loaded.load(path) || loaded.name != oldName) {
        std::cerr << "Transactional load test failed.\n";
        return 10;
    }

    std::cout << "Project round-trip OK: scene, mesh IDs, material IDs, "
                 "lighting, skeletons, animation clips and keyframes passed.\n";
    std::cout << "Transactional loading OK: corrupt project rejected "
                 "without replacing active project.\n";

    std::filesystem::remove_all(path, ec);
    return 0;
}
