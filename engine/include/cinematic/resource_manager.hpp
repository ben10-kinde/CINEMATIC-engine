#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cinematic {

enum class ResourceType {
    Mesh,
    Texture,
    Material,
    Shader,
    Audio,
    Animation,
    Other
};

enum class ResourceState {
    Registered,
    Loaded,
    Unloaded,
    Failed
};

struct ResourceHandle {
    std::uint64_t id = 0;
    std::uint32_t generation = 0;

    bool valid() const {
        return id != 0 && generation != 0;
    }

    bool operator==(const ResourceHandle& other) const {
        return id == other.id && generation == other.generation;
    }
};

struct ResourceInfo {
    ResourceHandle handle;
    std::string name;
    ResourceType type = ResourceType::Other;
    ResourceState state = ResourceState::Registered;
    std::size_t memoryBytes = 0;
    std::uint32_t referenceCount = 0;
    std::uint64_t revision = 1;
    std::vector<std::uint64_t> dependencies;
};

class ResourceManager {
public:
    explicit ResourceManager(std::size_t memoryBudget = 0);

    ResourceHandle registerResource(
        const std::string& name,
        ResourceType type,
        std::size_t memoryBytes = 0);

    bool addDependency(ResourceHandle resource,
                       ResourceHandle dependency);

    bool acquire(ResourceHandle handle);
    bool release(ResourceHandle handle);

    bool load(ResourceHandle handle);
    bool unload(ResourceHandle handle);

    bool reload(ResourceHandle handle,
                std::size_t newMemoryBytes);

    ResourceHandle find(const std::string& name) const;
    const ResourceInfo* get(ResourceHandle handle) const;

    void setMemoryBudget(std::size_t bytes);

    std::size_t memoryUsed() const;
    std::size_t memoryBudget() const;
    std::size_t resourceCount() const;

    bool validate() const;

private:
    bool resolve(ResourceHandle handle) const;
    bool reaches(std::uint64_t from,
                 std::uint64_t target) const;

    std::map<std::uint64_t, ResourceInfo> resources_;
    std::map<std::string, std::uint64_t> names_;

    std::uint64_t nextId_ = 1;
    std::size_t memoryUsed_ = 0;
    std::size_t memoryBudget_ = 0;
};

} // namespace cinematic
