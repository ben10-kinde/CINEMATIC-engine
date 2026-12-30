#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "cinematic/transform.hpp"
#include "cinematic/material.hpp"
#include "cinematic/asset.hpp"
namespace cinematic {
using EntityId = std::uint32_t;
enum class NodeKind : std::uint8_t { Empty=0, Mesh=1, Camera=2, Light=3 };
struct SceneNode {
    EntityId id{};
    std::string name;
    Transform transform;
    EntityId parent{}; // 0 means root
    std::vector<EntityId> children;
    NodeKind kind{NodeKind::Empty};
    MaterialId material{};
    MeshAssetId meshAsset{};
};
class Scene {
public:
    EntityId createNode(std::string name, EntityId parent=0, NodeKind kind=NodeKind::Empty);
    bool renameNode(EntityId id, const std::string& name);
    bool restoreNodes(const std::vector<SceneNode>& restored);
    bool renameNode(EntityId id, const std::string& name);
    bool restoreNodes(const std::vector<SceneNode>& restored);
    SceneNode* find(EntityId id);
    const SceneNode* find(EntityId id) const;
    bool destroyNode(EntityId id, bool recursive=true);
    bool reparent(EntityId id, EntityId newParent);
    EntityId duplicateNode(EntityId id, EntityId newParent=0);
    bool setTransform(EntityId id, const Transform& transform);
    bool setMaterial(EntityId id, MaterialId material);
    bool setMeshAsset(EntityId id, MeshAssetId asset);
    bool save(const std::string& path) const;
    bool load(const std::string& path);
    const std::vector<SceneNode>& nodes() const { return nodes_; }
    std::vector<EntityId> roots() const;
private:
    EntityId duplicateBranch(EntityId source, EntityId parent);
    bool isDescendant(EntityId candidate, EntityId ancestor) const;
    EntityId nextId_{1};
    std::vector<SceneNode> nodes_;
};
}
