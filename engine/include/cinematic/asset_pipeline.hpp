#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic::assets {

enum class AssetType {
    Mesh,
    Texture,
    Material,
    Animation,
    Environment,
    Unknown
};

enum class TextureFormat {
    RGB8,
    RGBA8,
    R8,
    RGBA16F,
    Unknown
};

struct Asset {
    std::string id;
    std::string name;
    std::string sourcePath;
    AssetType type = AssetType::Unknown;
    std::uint64_t sizeBytes = 0;
    std::uint64_t contentHash = 0;
    bool imported = false;
};

struct MeshData {
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> uvs;
    std::vector<std::uint32_t> indices;

    bool valid() const;
    std::size_t vertexCount() const;
    std::size_t triangleCount() const;
};

struct TextureMetadata {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    TextureFormat format = TextureFormat::Unknown;
    bool mipmapped = false;

    bool valid() const;
};

struct MaterialAsset {
    std::string id;
    std::string name;
    std::string baseColorTexture;
    std::string normalTexture;
    std::string metallicRoughnessTexture;
};

struct ImportManifest {
    std::string source;
    std::vector<Asset> assets;
    bool validate() const;
};

struct ExportReport {
    std::size_t exported = 0;
    std::vector<std::string> missingDependencies;
    bool successful() const;
};

class AssetRegistry {
public:
    bool add(const Asset& asset);
    bool remove(const std::string& id);
    bool contains(const std::string& id) const;

    const Asset* find(const std::string& id) const;
    std::size_t size() const;

    bool addDependency(
        const std::string& assetId,
        const std::string& dependencyId
    );

    std::vector<std::string> dependencies(
        const std::string& assetId
    ) const;

    std::vector<std::string> missingDependencies() const;
    std::vector<std::string> duplicateHashes() const;

    ExportReport prepareExport() const;

private:
    std::unordered_map<std::string, Asset> assets_;
    std::unordered_map<std::string, std::vector<std::string>> dependencies_;
};

} // namespace cinematic::assets
