#include "cinematic/scene_renderer.hpp"
#include <cmath>
#include <utility>

namespace cinematic {
namespace {
bool finiteMatrix(const Mat4& m) {
    for (float v : m.v) if (!std::isfinite(v)) return false;
    return true;
}
}

void SceneRenderFrame::clear() {
    queue_.clear();
    viewProjection_ = Mat4::identity();
    cameraPosition_ = {};
    valid_ = false;
}

bool SceneRenderFrame::build(
    const Scene& scene, const MeshAssetLibrary& meshes,
    const MaterialLibrary& materials,
    const ViewportController& viewport,
    const Camera& camera, float aspect) {

    clear();
    constexpr float pi = 3.14159265358979323846f;

    if (!std::isfinite(aspect) || aspect <= 0 ||
        !std::isfinite(camera.verticalFovRadians) ||
        camera.verticalFovRadians <= 0 ||
        camera.verticalFovRadians >= pi ||
        !std::isfinite(camera.nearPlane) ||
        !std::isfinite(camera.farPlane) ||
        camera.nearPlane <= 0 ||
        camera.farPlane <= camera.nearPlane ||
        !std::isfinite(viewport.distance) ||
        viewport.distance <= 0 ||
        !std::isfinite(viewport.yaw) ||
        !std::isfinite(viewport.pitch) ||
        !std::isfinite(viewport.target.x) ||
        !std::isfinite(viewport.target.y) ||
        !std::isfinite(viewport.target.z))
        return false;

    Mat4 candidate = viewport.viewProjection(camera, aspect);
    if (!finiteMatrix(candidate)) return false;

    Mat4 inverseView{};
    if (!inverse(viewport.viewMatrix(), inverseView) ||
        !finiteMatrix(inverseView)) return false;

    const Vec3 candidateCamera{
        inverseView.v[12], inverseView.v[13], inverseView.v[14]
    };
    if (!finite(candidateCamera)) return false;

    RenderQueue candidateQueue;
    if (!candidateQueue.build(scene, meshes, materials)) return false;

    queue_ = std::move(candidateQueue);
    viewProjection_ = candidate;
    cameraPosition_ = candidateCamera;
    valid_ = true;
    return true;
}
}
