#pragma once
#include <cstddef>
#include <vector>
#include "cinematic/asset.hpp"
#include "cinematic/material.hpp"
#include "cinematic/scene.hpp"

namespace cinematic {

// Mesh is borrowed from MeshAssetLibrary.
// Keep the library alive while consuming this queue.
struct RenderItem {
    EntityId entity{};
    MeshAssetId meshAsset{};
    MaterialId material{};
    Mat4 worldTransform{Mat4::identity()};
    const Mesh* mesh{};
    Material materialData{};
};

struct RenderQueueStats {
    std::size_t submitted{};
    std::size_t skippedMissingMesh{};
    std::size_t skippedInvalidMesh{};
    std::size_t skippedMissingMaterial{};
    std::size_t skippedInvalidTransform{};
};

class RenderQueue {
public:
    bool build(const Scene& scene,
               const MeshAssetLibrary& meshes,
               const MaterialLibrary& materials);

    void clear();

    const std::vector<RenderItem>& items() const { return items_; }
    const RenderQueueStats& stats() const { return stats_; }
    std::size_t size() const { return items_.size(); }
    bool empty() const { return items_.empty(); }

private:
    std::vector<RenderItem> items_;
    RenderQueueStats stats_{};
};

}
