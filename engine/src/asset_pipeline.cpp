#include "cinematic/asset_pipeline.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace cinematic::assets {

bool MeshData::valid() const {
    if (positions.empty() || positions.size() % 3 != 0)
        return false;

    const std::size_t vertices = vertexCount();

    if (!normals.empty() && normals.size() != positions.size())
        return false;

    if (!uvs.empty() && uvs.size() != vertices * 2)
        return false;

    if (!indices.empty() && indices.size() % 3 != 0)
        return false;

    for (std::uint32_t index : indices) {
        if (index >= vertices) return false;
    }

    for (float value : positions)
        if (!std::isfinite(value)) return false;

    for (float value : normals)
        if (!std::isfinite(value)) return false;

    for (float value : uvs)
        if (!std::isfinite(value)) return false;

    return true;
}

std::size_t MeshData::vertexCount() const {
    return positions.size() / 3;
}

std::size_t MeshData::triangleCount() const {
    return indices.size() / 3;
}

bool TextureMetadata::valid() const {
    if (width == 0 || height == 0 ||
        width > 32768 || height > 32768)
        return false;

    return format != TextureFormat::Unknown;
}

bool ImportManifest::validate() const {
    if (source.empty() || assets.empty()) return false;

    std::unordered_set<std::string> ids;

    for (const auto& asset : assets) {
        if (asset.id.empty() || asset.name.empty() ||
            asset.type == AssetType::Unknown)
            return false;

        if (!ids.insert(asset.id).second)
            return false;
    }

    return true;
}

bool ExportReport::successful() const {
    return missingDependencies.empty();
}

bool AssetRegistry::add(const Asset& asset) {
    if (asset.id.empty() || asset.name.empty() ||
        asset.type == AssetType::Unknown)
        return false;

    return assets_.emplace(asset.id, asset).second;
}

bool AssetRegistry::remove(const std::string& id) {
    if (assets_.erase(id) == 0) return false;

    dependencies_.erase(id);

    for (auto& entry : dependencies_) {
        auto& list = entry.second;
        list.erase(
            std::remove(list.begin(), list.end(), id),
            list.end()
        );
    }

    return true;
}

bool AssetRegistry::contains(const std::string& id) const {
    return assets_.find(id) != assets_.end();
}

const Asset* AssetRegistry::find(const std::string& id) const {
    auto it = assets_.find(id);
    return it == assets_.end() ? nullptr : &it->second;
}

std::size_t AssetRegistry::size() const {
    return assets_.size();
}

bool AssetRegistry::addDependency(
    const std::string& assetId,
    const std::string& dependencyId
) {
    if (!contains(assetId) || assetId == dependencyId)
        return false;

    auto& list = dependencies_[assetId];

    if (std::find(list.begin(), list.end(), dependencyId) != list.end())
        return false;

    list.push_back(dependencyId);
    return true;
}

std::vector<std::string> AssetRegistry::dependencies(
    const std::string& assetId
) const {
    auto it = dependencies_.find(assetId);
    return it == dependencies_.end()
        ? std::vector<std::string>{}
        : it->second;
}

std::vector<std::string> AssetRegistry::missingDependencies() const {
    std::vector<std::string> missing;

    for (const auto& entry : dependencies_) {
        for (const auto& dependency : entry.second) {
            if (!contains(dependency) &&
                std::find(missing.begin(), missing.end(), dependency)
                    == missing.end()) {
                missing.push_back(dependency);
            }
        }
    }

    return missing;
}

std::vector<std::string> AssetRegistry::duplicateHashes() const {
    std::unordered_map<std::uint64_t, std::string> seen;
    std::vector<std::string> duplicates;

    for (const auto& entry : assets_) {
        const Asset& asset = entry.second;

        if (asset.contentHash == 0) continue;

        auto result = seen.emplace(asset.contentHash, asset.id);

        if (!result.second)
            duplicates.push_back(asset.id);
    }

    std::sort(duplicates.begin(), duplicates.end());
    return duplicates;
}

ExportReport AssetRegistry::prepareExport() const {
    ExportReport report;
    report.missingDependencies = missingDependencies();

    if (report.successful())
        report.exported = assets_.size();

    return report;
}

} // namespace cinematic::assets
