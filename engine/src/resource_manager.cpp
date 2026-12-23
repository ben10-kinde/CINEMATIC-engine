#include "cinematic/resource_manager.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <set>

namespace cinematic {

ResourceManager::ResourceManager(std::size_t memoryBudget)
    : memoryBudget_(memoryBudget) {}

bool ResourceManager::resolve(ResourceHandle handle) const {
    if (!handle.valid()) return false;

    auto it = resources_.find(handle.id);
    return it != resources_.end() &&
           it->second.handle.generation == handle.generation;
}

ResourceHandle ResourceManager::registerResource(
    const std::string& name,
    ResourceType type,
    std::size_t memoryBytes) {

    if (name.empty() || names_.count(name)) return {};

    if (memoryBytes > std::numeric_limits<std::size_t>::max()
                          - memoryUsed_)
        return {};

    if (memoryBudget_ != 0 &&
        memoryBytes > memoryBudget_ - memoryUsed_)
        return {};

    ResourceHandle handle{nextId_++, 1};

    ResourceInfo info;
    info.handle = handle;
    info.name = name;
    info.type = type;
    info.memoryBytes = memoryBytes;
    info.state = ResourceState::Registered;

    resources_.emplace(handle.id, std::move(info));
    names_.emplace(name, handle.id);
    memoryUsed_ += memoryBytes;

    return handle;
}

bool ResourceManager::reaches(
    std::uint64_t from,
    std::uint64_t target) const {

    std::set<std::uint64_t> visited;

    std::function<bool(std::uint64_t)> visit =
        [&](std::uint64_t current) {
            if (current == target) return true;
            if (!visited.insert(current).second) return false;

            auto it = resources_.find(current);
            if (it == resources_.end()) return false;

            for (std::uint64_t dependency :
                 it->second.dependencies) {
                if (visit(dependency)) return true;
            }

            return false;
        };

    return visit(from);
}

bool ResourceManager::addDependency(
    ResourceHandle resource,
    ResourceHandle dependency) {

    if (!resolve(resource) || !resolve(dependency) ||
        resource.id == dependency.id)
        return false;

    auto& dependencies = resources_.at(resource.id).dependencies;

    if (std::find(dependencies.begin(), dependencies.end(),
                  dependency.id) != dependencies.end())
        return false;

    if (reaches(dependency.id, resource.id)) return false;

    dependencies.push_back(dependency.id);
    return true;
}

bool ResourceManager::acquire(ResourceHandle handle) {
    if (!resolve(handle)) return false;

    auto& info = resources_.at(handle.id);

    if (info.referenceCount ==
        std::numeric_limits<std::uint32_t>::max())
        return false;

    ++info.referenceCount;
    return true;
}

bool ResourceManager::release(ResourceHandle handle) {
    if (!resolve(handle)) return false;

    auto& info = resources_.at(handle.id);

    if (info.referenceCount == 0) return false;

    --info.referenceCount;
    return true;
}

bool ResourceManager::load(ResourceHandle handle) {
    if (!resolve(handle)) return false;

    auto& info = resources_.at(handle.id);

    if (info.state == ResourceState::Loaded) return true;

    for (std::uint64_t dependency : info.dependencies) {
        auto it = resources_.find(dependency);

        if (it == resources_.end() ||
            it->second.state != ResourceState::Loaded)
            return false;
    }

    info.state = ResourceState::Loaded;
    return true;
}

bool ResourceManager::unload(ResourceHandle handle) {
    if (!resolve(handle)) return false;

    auto& info = resources_.at(handle.id);

    if (info.referenceCount != 0) return false;

    for (const auto& entry : resources_) {
        if (entry.second.state == ResourceState::Loaded &&
            std::find(entry.second.dependencies.begin(),
                      entry.second.dependencies.end(),
                      handle.id) != entry.second.dependencies.end())
            return false;
    }

    info.state = ResourceState::Unloaded;
    return true;
}

bool ResourceManager::reload(
    ResourceHandle handle,
    std::size_t newMemoryBytes) {

    if (!resolve(handle)) return false;

    auto& info = resources_.at(handle.id);

    const std::size_t oldBytes = info.memoryBytes;
    const std::size_t otherBytes = memoryUsed_ - oldBytes;

    if (newMemoryBytes >
        std::numeric_limits<std::size_t>::max() - otherBytes)
        return false;

    if (memoryBudget_ != 0 &&
        newMemoryBytes > memoryBudget_ - otherBytes)
        return false;

    memoryUsed_ = otherBytes + newMemoryBytes;
    info.memoryBytes = newMemoryBytes;
    ++info.revision;

    if (info.revision == 0) ++info.revision;

    info.state = ResourceState::Registered;
    return true;
}

ResourceHandle ResourceManager::find(
    const std::string& name) const {

    auto it = names_.find(name);
    if (it == names_.end()) return {};

    auto resource = resources_.find(it->second);
    if (resource == resources_.end()) return {};

    return resource->second.handle;
}

const ResourceInfo* ResourceManager::get(
    ResourceHandle handle) const {

    if (!resolve(handle)) return nullptr;
    return &resources_.at(handle.id);
}

void ResourceManager::setMemoryBudget(std::size_t bytes) {
    memoryBudget_ = bytes;
}

std::size_t ResourceManager::memoryUsed() const {
    return memoryUsed_;
}

std::size_t ResourceManager::memoryBudget() const {
    return memoryBudget_;
}

std::size_t ResourceManager::resourceCount() const {
    return resources_.size();
}

bool ResourceManager::validate() const {
    std::size_t calculatedMemory = 0;

    for (const auto& entry : resources_) {
        const auto& info = entry.second;

        if (entry.first == 0 ||
            info.handle.id != entry.first ||
            !info.handle.valid() ||
            info.name.empty())
            return false;

        if (info.memoryBytes >
            std::numeric_limits<std::size_t>::max() -
            calculatedMemory)
            return false;

        calculatedMemory += info.memoryBytes;

        auto name = names_.find(info.name);
        if (name == names_.end() || name->second != entry.first)
            return false;

        std::set<std::uint64_t> unique;

        for (std::uint64_t dependency : info.dependencies) {
            if (!resources_.count(dependency) ||
                dependency == entry.first ||
                !unique.insert(dependency).second)
                return false;
        }
    }

    if (calculatedMemory != memoryUsed_) return false;

    if (memoryBudget_ != 0 && memoryUsed_ > memoryBudget_)
        return false;

    for (const auto& entry : resources_) {
        for (std::uint64_t dependency : entry.second.dependencies) {
            if (reaches(dependency, entry.first))
                return false;
        }
    }

    return true;
}

} // namespace cinematic
