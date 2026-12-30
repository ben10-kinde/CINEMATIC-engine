#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic {

using HierarchyObjectId = std::uint64_t;

struct HierarchyNode {
    HierarchyObjectId id = 0;
    HierarchyObjectId parent = 0;
    std::string name;
    bool visible = true;
    bool locked = false;
    std::vector<HierarchyObjectId> children;
};

class SceneHierarchy {
public:
    bool add(
        HierarchyObjectId id,
        const std::string& name,
        HierarchyObjectId parent = 0);

    bool rename(HierarchyObjectId id, const std::string& name);
    bool reparent(HierarchyObjectId id, HierarchyObjectId newParent);

    bool removeSubtree(HierarchyObjectId id);

    bool setVisible(HierarchyObjectId id, bool visible);
    bool setLocked(HierarchyObjectId id, bool locked);

    bool contains(HierarchyObjectId id) const;
    bool isAncestor(HierarchyObjectId ancestor,
                    HierarchyObjectId descendant) const;

    bool effectiveVisible(HierarchyObjectId id) const;
    bool effectiveLocked(HierarchyObjectId id) const;

    const HierarchyNode* get(HierarchyObjectId id) const;
    std::vector<HierarchyObjectId> roots() const;
    std::size_t size() const;

    void clear();

private:
    std::unordered_map<HierarchyObjectId, HierarchyNode> nodes_;
};

}
