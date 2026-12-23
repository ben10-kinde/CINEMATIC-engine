#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {

struct PackageMetadata {
    std::string projectId;
    std::string name;
    std::uint32_t formatVersion = 1;
    std::uint32_t engineMajor = 1;
    std::uint32_t engineMinor = 0;
};

struct PackageResource {
    std::string id;
    std::string relativePath;
    std::string contentHash;
    std::uint64_t sizeBytes = 0;
};

struct PackageDependency {
    std::string resourceId;
    std::string dependencyId;
};

class ProjectPackage {
public:
    PackageMetadata metadata;
    std::vector<PackageResource> resources;
    std::vector<PackageDependency> dependencies;

    bool addResource(const PackageResource& resource);
    bool addDependency(const PackageDependency& dependency);

    bool validate(std::string* error = nullptr) const;

    std::string serialize() const;

    static bool deserialize(
        const std::string& data,
        ProjectPackage& output,
        std::string* error = nullptr);

    bool saveManifest(
        const std::string& filePath,
        std::string* error = nullptr) const;

    static bool loadManifest(
        const std::string& filePath,
        ProjectPackage& output,
        std::string* error = nullptr);
};

} // namespace cinematic
