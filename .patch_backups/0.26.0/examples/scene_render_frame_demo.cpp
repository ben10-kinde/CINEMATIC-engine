#include "cinematic/scene_renderer.hpp"
#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    Scene scene;
    MeshAssetLibrary meshes;
    MaterialLibrary materials;
    ViewportController viewport;
    Camera camera;
    SceneRenderFrame frame;

    if (!frame.build(scene, meshes, materials, viewport,
                     camera, 16.0f / 9.0f)) {
        std::cerr << "Valid empty scene rejected\n";
        return 1;
    }

    if (!frame.valid() || !frame.queue().empty()) return 1;

    if (frame.build(scene, meshes, materials, viewport,
                    camera, 0.0f)) {
        std::cerr << "Invalid aspect accepted\n";
        return 1;
    }

    if (frame.valid() || !frame.queue().empty()) {
        std::cerr << "Stale frame was retained\n";
        return 1;
    }

    Camera badCamera;
    badCamera.verticalFovRadians = 0.0f;
    if (frame.build(scene, meshes, materials, viewport,
                    badCamera, 1.0f)) return 1;

    std::cout << "Scene render frame OK: camera validation, "
                 "viewport integration and invalid-frame rejection passed.\n";
    return 0;
}
