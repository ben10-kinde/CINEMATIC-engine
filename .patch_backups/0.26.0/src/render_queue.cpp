#include "cinematic/render_queue.hpp"

#include <cmath>
#include <functional>
#include <unordered_map>

namespace cinematic {
namespace {

bool finiteMatrix(const Mat4& matrix) {
    for (float value : matrix.v)
        if (!std::isfinite(value)) return false;
    return true;
}

}

void RenderQueue::clear() {
    items_.clear();
    stats_ = {};
}

bool RenderQueue::build(const Scene& scene,
                        const MeshAssetLibrary& meshes,
                        const MaterialLibrary& materials) {
    clear();

    std::unordered_map<EntityId, Mat4> worldCache;
    std::unordered_map<EntityId, unsigned char> visitState;

    std::function<bool(EntityId, Mat4&)> resolveWorld;

    resolveWorld = [&](EntityId id, Mat4& result) -> bool {
        auto state = visitState.find(id);

        if (state != visitState.end()) {
            if (state->second == 1) return false;
            if (state->second == 2) {
                result = worldCache.at(id);
                return true;
            }
        }

        const SceneNode* node = scene.find(id);
        if (!node) return false;

        visitState[id] = 1;

        const Mat4 local = node->transform.matrix();

        if (!finiteMatrix(local)) {
            visitState[id] = 0;
            return false;
        }

        if (node->parent == 0) {
            result = local;
        } else {
            Mat4 parentWorld;

            if (!resolveWorld(node->parent, parentWorld)) {
                visitState[id] = 0;
                return false;
            }

            result = parentWorld * local;
        }

        if (!finiteMatrix(result)) {
            visitState[id] = 0;
            return false;
        }

        worldCache[id] = result;
        visitState[id] = 2;
        return true;
    };

    for (const SceneNode& node : scene.nodes()) {
        if (node.kind != NodeKind::Mesh) continue;

        if (node.meshAsset == 0) {
            ++stats_.skippedMissingMesh;
            continue;
        }

        const Mesh* mesh = meshes.find(node.meshAsset);

        if (!mesh) {
            ++stats_.skippedMissingMesh;
            continue;
        }

        if (!mesh->valid()) {
            ++stats_.skippedInvalidMesh;
            continue;
        }

        Material material;

        if (node.material != 0) {
            const Material* found = materials.find(node.material);

            if (!found) {
                ++stats_.skippedMissingMaterial;
                continue;
            }

            material = *found;
        }

        Mat4 world;

        if (!resolveWorld(node.id, world)) {
            ++stats_.skippedInvalidTransform;
            continue;
        }

        items_.push_back({
            node.id,
            node.meshAsset,
            node.material,
            world,
            mesh,
            material
        });

        ++stats_.submitted;
    }

    return true;
}

}
