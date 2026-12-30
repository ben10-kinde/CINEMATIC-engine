#pragma once
#include "cinematic/render_queue.hpp"
#include "cinematic/viewport_controller.hpp"

namespace cinematic {
class SceneRenderFrame {
public:
    bool build(const Scene&, const MeshAssetLibrary&,
               const MaterialLibrary&, const ViewportController&,
               const Camera&, float aspect);
    void clear();
    bool valid() const { return valid_; }
    const RenderQueue& queue() const { return queue_; }
    const Mat4& viewProjection() const { return viewProjection_; }
    const Vec3& cameraPosition() const { return cameraPosition_; }
private:
    RenderQueue queue_;
    Mat4 viewProjection_{Mat4::identity()};
    Vec3 cameraPosition_{};
    bool valid_{false};
};
}
