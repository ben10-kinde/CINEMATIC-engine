#include "cinematic/scene_hierarchy.hpp"

#include <algorithm>
#include <utility>

namespace cinematic {

bool SceneHierarchy::add(
    HierarchyObjectId id,
    const std::string& name,
    HierarchyObjectId parent) {

    if (id == 0 || name.empty() || contains(id))
        return false;

    if (parent != 0 && !contains(parent))
        return false;

    HierarchyNode node;
    node.id = id;
    node.parent = parent;
    node.name = name;

    nodes_.emplace(id, std::move(node));

    if (parent != 0)
        nodes_.at(parent).children.push_back(id);

    return true;
}

bool SceneHierarchy::rename(
    HierarchyObjectId id,
    const std::string& name) {

    auto it = nodes_.find(id);

    if (it == nodes_.end() || name.empty())
        return false;

    it->second.name = name;
    return true;
}

bool SceneHierarchy::isAncestor(
    HierarchyObjectId ancestor,
    HierarchyObjectId descendant) const {

    if (ancestor == 0 || descendant == 0 || ancestor == descendant)
        return false;

    auto it = nodes_.find(descendant);

    while (it != nodes_.end() && it->second.parent != 0) {
        if (it->second.parent == ancestor)
            return true;

        it = nodes_.find(it->second.parent);
    }

    return false;
}

bool SceneHierarchy::reparent(
    HierarchyObjectId id,
    HierarchyObjectId newParent) {

    auto it = nodes_.find(id);

    if (it == nodes_.end())
        return false;

    if (newParent == id)
        return false;

    if (newParent != 0 && !contains(newParent))
        return false;

    if (newParent != 0 && isAncestor(id, newParent))
        return false;

    const HierarchyObjectId oldParent = it->second.parent;

    if (oldParent == newParent)
        return true;

    if (oldParent != 0) {
        auto& oldChildren = nodes_.at(oldParent).children;
        oldChildren.erase(
            std::remove(oldChildren.begin(), oldChildren.end(), id),
            oldChildren.end());
    }

    it->second.parent = newParent;

    if (newParent != 0)
        nodes_.at(newParent).children.push_back(id);

    return true;
}

bool SceneHierarchy::removeSubtree(HierarchyObjectId id) {
    auto it = nodes_.find(id);

    if (it == nodes_.end())
        return false;

    const HierarchyObjectId parent = it->second.parent;

    if (parent != 0) {
        auto& siblings = nodes_.at(parent).children;
        siblings.erase(
            std::remove(siblings.begin(), siblings.end(), id),
            siblings.end());
    }

    std::vector<HierarchyObjectId> pending{id};

    while (!pending.empty()) {
        const HierarchyObjectId current = pending.back();
        pending.pop_back();

        auto currentIt = nodes_.find(current);

        if (currentIt == nodes_.end())
            continue;

        for (HierarchyObjectId child : currentIt->second.children)
            pending.push_back(child);

        nodes_.erase(currentIt);
    }

    return true;
}

bool SceneHierarchy::setVisible(
    HierarchyObjectId id,
    bool visible) {

    auto it = nodes_.find(id);

    if (it == nodes_.end())
        return false;

    it->second.visible = visible;
    return true;
}

bool SceneHierarchy::setLocked(
    HierarchyObjectId id,
    bool locked) {

    auto it = nodes_.find(id);

    if (it == nodes_.end())
        return false;

    it->second.locked = locked;
    return true;
}

bool SceneHierarchy::contains(HierarchyObjectId id) const {
    return nodes_.find(id) != nodes_.end();
}

bool SceneHierarchy::effectiveVisible(HierarchyObjectId id) const {
    auto it = nodes_.find(id);

    if (it == nodes_.end())
        return false;

    while (it != nodes_.end()) {
        if (!it->second.visible)
            return false;

        if (it->second.parent == 0)
            return true;

        it = nodes_.find(it->second.parent);
    }

    return false;
}

bool SceneHierarchy::effectiveLocked(HierarchyObjectId id) const {
    auto it = nodes_.find(id);

    if (it == nodes_.end())
        return false;

    while (it != nodes_.end()) {
        if (it->second.locked)
            return true;

        if (it->second.parent == 0)
            return false;

        it = nodes_.find(it->second.parent);
    }

    return false;
}

const HierarchyNode* SceneHierarchy::get(
    HierarchyObjectId id) const {

    auto it = nodes_.find(id);
    return it == nodes_.end() ? nullptr : &it->second;
}

std::vector<HierarchyObjectId> SceneHierarchy::roots() const {
    std::vector<HierarchyObjectId> result;

    for (const auto& entry : nodes_) {
        if (entry.second.parent == 0)
            result.push_back(entry.first);
    }

    std::sort(result.begin(), result.end());
    return result;
}

std::size_t SceneHierarchy::size() const {
    return nodes_.size();
}

void SceneHierarchy::clear() {
    nodes_.clear();
}

}
