#include "cinematic/scene.hpp"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <unordered_set>
#include <unordered_map>
#include <utility>
namespace cinematic {
EntityId Scene::createNode(std::string name, EntityId parent, NodeKind kind) {
    if(parent != 0 && !find(parent)) return 0;
    const EntityId id=nextId_++;
    nodes_.push_back(SceneNode{id,std::move(name),{},parent,{},kind});
    if(parent) find(parent)->children.push_back(id);
    return id;
}

bool Scene::renameNode(EntityId id, const std::string& name) {
    auto* node = find(id);
    if (!node || name.empty())
        return false;

    node->name = name;
    return true;
}

bool Scene::restoreNodes(const std::vector<SceneNode>& restored) {
    if (restored.empty())
        return false;

    std::unordered_set<EntityId> restoredIds;

    for (const auto& node : restored) {
        if (!node.id || find(node.id) ||
            !restoredIds.insert(node.id).second)
            return false;
    }

    std::vector<SceneNode> candidate = nodes_;
    candidate.reserve(candidate.size() + restored.size());

    for (const auto& node : restored) {
        SceneNode copy = node;
        copy.children.clear();
        candidate.push_back(std::move(copy));
    }

    auto findCandidate = [&](EntityId id) -> SceneNode* {
        for (auto& node : candidate)
            if (node.id == id)
                return &node;
        return nullptr;
    };

    // Validate every parent before rebuilding the hierarchy.
    for (const auto& node : candidate) {
        if (node.parent && !findCandidate(node.parent))
            return false;

        if (node.parent == node.id)
            return false;
    }

    // Reject cycles before changing the live scene.
    for (const auto& node : candidate) {
        std::unordered_set<EntityId> visited;
        EntityId current = node.id;

        while (current) {
            if (!visited.insert(current).second)
                return false;

            const SceneNode* currentNode = nullptr;

            for (const auto& entry : candidate) {
                if (entry.id == current) {
                    currentNode = &entry;
                    break;
                }
            }

            if (!currentNode)
                return false;

            current = currentNode->parent;
        }
    }

    // Reconstruct child lists from authoritative parent IDs.
    for (auto& node : candidate)
        node.children.clear();

    for (const auto& node : candidate) {
        if (node.parent) {
            auto* parent = findCandidate(node.parent);
            if (!parent)
                return false;

            parent->children.push_back(node.id);
        }
    }

    EntityId maximumId = 0;

    for (const auto& node : candidate)
        if (node.id > maximumId)
            maximumId = node.id;

    nodes_ = std::move(candidate);

    nextId_ = maximumId == std::numeric_limits<EntityId>::max()
        ? 0
        : maximumId + 1;

    return true;
}

SceneNode* Scene::find(EntityId id) { for(auto& n:nodes_) if(n.id==id) return &n; return nullptr; }
const 
bool Scene::renameNode(EntityId id, const std::string& name) {
    auto* node = find(id);
    if (!node || name.empty())
        return false;

    node->name = name;
    return true;
}

bool Scene::restoreNodes(const std::vector<SceneNode>& restored) {
    if (restored.empty())
        return false;

    std::unordered_set<EntityId> restoredIds;

    for (const auto& node : restored) {
        if (!node.id || find(node.id) ||
            !restoredIds.insert(node.id).second)
            return false;
    }

    std::vector<SceneNode> candidate = nodes_;
    candidate.reserve(candidate.size() + restored.size());

    for (const auto& node : restored) {
        SceneNode copy = node;
        copy.children.clear();
        candidate.push_back(std::move(copy));
    }

    auto findCandidate = [&](EntityId id) -> SceneNode* {
        for (auto& node : candidate)
            if (node.id == id)
                return &node;
        return nullptr;
    };

    // Validate every parent before rebuilding the hierarchy.
    for (const auto& node : candidate) {
        if (node.parent && !findCandidate(node.parent))
            return false;

        if (node.parent == node.id)
            return false;
    }

    // Reject cycles before changing the live scene.
    for (const auto& node : candidate) {
        std::unordered_set<EntityId> visited;
        EntityId current = node.id;

        while (current) {
            if (!visited.insert(current).second)
                return false;

            const SceneNode* currentNode = nullptr;

            for (const auto& entry : candidate) {
                if (entry.id == current) {
                    currentNode = &entry;
                    break;
                }
            }

            if (!currentNode)
                return false;

            current = currentNode->parent;
        }
    }

    // Reconstruct child lists from authoritative parent IDs.
    for (auto& node : candidate)
        node.children.clear();

    for (const auto& node : candidate) {
        if (node.parent) {
            auto* parent = findCandidate(node.parent);
            if (!parent)
                return false;

            parent->children.push_back(node.id);
        }
    }

    EntityId maximumId = 0;

    for (const auto& node : candidate)
        if (node.id > maximumId)
            maximumId = node.id;

    nodes_ = std::move(candidate);

    nextId_ = maximumId == std::numeric_limits<EntityId>::max()
        ? 0
        : maximumId + 1;

    return true;
}

SceneNode* Scene::find(EntityId id) const { for(const auto& n:nodes_) if(n.id==id) return &n; return nullptr; }
bool Scene::isDescendant(EntityId candidate, EntityId ancestor) const {
    auto* n=find(candidate);
    while(n && n->parent) { if(n->parent==ancestor) return true; n=find(n->parent); }
    return false;
}
bool Scene::reparent(EntityId id, EntityId newParent) {
    auto* node=find(id);
    if(!node || (newParent && !find(newParent)) || id==newParent || (newParent && isDescendant(newParent,id))) return false;
    if(node->parent==newParent) return true;
    if(node->parent) { auto* old=find(node->parent); if(old) old->children.erase(std::remove(old->children.begin(),old->children.end(),id),old->children.end()); }
    node=find(id); node->parent=newParent;
    if(newParent) find(newParent)->children.push_back(id);
    return true;
}
bool Scene::destroyNode(EntityId id, bool recursive) {
    auto* node=find(id); if(!node) return false;
    const auto children=node->children;
    if(!recursive && !children.empty()) return false;
    for(auto child:children) destroyNode(child,true);
    node=find(id);
    if(node && node->parent) { auto* p=find(node->parent); if(p) p->children.erase(std::remove(p->children.begin(),p->children.end(),id),p->children.end()); }
    nodes_.erase(std::remove_if(nodes_.begin(),nodes_.end(),[id](const SceneNode& n){return n.id==id;}),nodes_.end());
    return true;
}
bool Scene::setTransform(EntityId id, const Transform& t) { auto* n=find(id); if(!n) return false; n->transform=t; return true; }
bool Scene::setMaterial(EntityId id, MaterialId material) { auto* n=find(id); if(!n) return false; n->material=material; return true; }
bool Scene::setMeshAsset(EntityId id, MeshAssetId asset) { auto* n=find(id); if(!n) return false; n->meshAsset=asset; return true; }
EntityId Scene::duplicateBranch(EntityId source, EntityId parent) {
    const auto* original=find(source); if(!original) return 0;
    const std::string name=original->name+" Copy"; const auto kind=original->kind; const auto transform=original->transform; const auto material=original->material; const auto meshAsset=original->meshAsset; const auto children=original->children;
    const EntityId copy=createNode(name,parent,kind); if(!copy) return 0;
    find(copy)->transform=transform; find(copy)->material=material; find(copy)->meshAsset=meshAsset;
    for(auto child:children) duplicateBranch(child,copy);
    return copy;
}
EntityId Scene::duplicateNode(EntityId id, EntityId newParent) {
    if(!find(id) || (newParent && !find(newParent))) return 0;
    const EntityId parent=newParent ? newParent : find(id)->parent;
    return duplicateBranch(id,parent);
}
std::vector<EntityId> Scene::roots() const { std::vector<EntityId> out; for(const auto& n:nodes_) if(!n.parent) out.push_back(n.id); return out; }
bool Scene::save(const std::string& path) const {
    std::ofstream out(path); if(!out) return false;
    out << "CINEMATIC_SCENE 3\n" << nodes_.size() << '\n' << std::setprecision(9);
    for(const auto& n:nodes_) out << n.id << ' ' << n.parent << ' ' << int(n.kind) << ' ' << std::quoted(n.name) << ' '
        << n.transform.position.x << ' ' << n.transform.position.y << ' ' << n.transform.position.z << ' '
        << n.transform.rotationEuler.x << ' ' << n.transform.rotationEuler.y << ' ' << n.transform.rotationEuler.z << ' '
        << n.transform.scale.x << ' ' << n.transform.scale.y << ' ' << n.transform.scale.z << ' ' << n.material << ' ' << n.meshAsset << '\n';
    return bool(out);
}
bool Scene::load(const std::string& path) {
    std::ifstream in(path); if(!in) return false;
    std::string magic; int version=0; std::size_t count=0;
    if(!(in>>magic>>version) || magic!="CINEMATIC_SCENE" || (version!=1 && version!=2 && version!=3) || !(in>>count) || count>100000) return false;
    std::vector<SceneNode> parsed; parsed.reserve(count); EntityId maxId=0;
    for(std::size_t i=0;i<count;++i) {
        SceneNode n; int kind=0;
        if(!(in>>n.id>>n.parent>>kind>>std::quoted(n.name)
            >>n.transform.position.x>>n.transform.position.y>>n.transform.position.z
            >>n.transform.rotationEuler.x>>n.transform.rotationEuler.y>>n.transform.rotationEuler.z
            >>n.transform.scale.x>>n.transform.scale.y>>n.transform.scale.z)) return false;
        if(version>=2 && !(in>>n.material)) return false;
        if(version>=3 && !(in>>n.meshAsset)) return false;
        if(!n.id || kind<0 || kind>3 || std::any_of(parsed.begin(),parsed.end(),[&](const SceneNode& x){return x.id==n.id;})) return false;
        n.kind=static_cast<NodeKind>(kind); maxId=std::max(maxId,n.id); parsed.push_back(std::move(n));
    }
    for(const auto& n:parsed) if(n.parent && std::none_of(parsed.begin(),parsed.end(),[&](const SceneNode& p){return p.id==n.parent;})) return false;
    for(const auto& n:parsed) { EntityId p=n.parent; std::unordered_set<EntityId> seen{n.id}; while(p) { if(!seen.insert(p).second) return false; auto it=std::find_if(parsed.begin(),parsed.end(),[&](const SceneNode& x){return x.id==p;}); if(it==parsed.end()) return false; p=it->parent; } }
    for(const auto& n:parsed) if(n.parent) { auto it=std::find_if(parsed.begin(),parsed.end(),[&](const SceneNode& p){return p.id==n.parent;}); it->children.push_back(n.id); }
    nodes_=std::move(parsed); nextId_=maxId+1; if(!nextId_) nextId_=1; return true;
}
}
