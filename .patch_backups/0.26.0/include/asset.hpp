#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "cinematic/mesh.hpp"

namespace cinematic {
using MeshAssetId = std::uint32_t;

struct MeshAsset {
    MeshAssetId id{};
    Mesh mesh;
};

class MeshAssetLibrary {
public:
    MeshAssetId create(const Mesh& mesh);
    bool insert(MeshAssetId id, const Mesh& mesh);
    bool erase(MeshAssetId id);
    Mesh* find(MeshAssetId id);
    const Mesh* find(MeshAssetId id) const;
    bool update(MeshAssetId id, const Mesh& mesh);

    bool save(MeshAssetId id, const std::string& path) const;
    MeshAssetId load(const std::string& path);

    const std::vector<MeshAsset>& all() const { return assets_; }
    std::size_t size() const { return assets_.size(); }

private:
    MeshAssetId nextId_{1};
    std::vector<MeshAsset> assets_;
};
}
