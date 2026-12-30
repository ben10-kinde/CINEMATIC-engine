#include "cinematic/scene_editor_bridge.hpp"

#include <functional>
#include <limits>
#include <memory>
#include <unordered_set>
#include <utility>

namespace cinematic {

namespace {

bool captureSubtree(
    const Scene& scene,
    EntityId root,
    std::vector<SceneNode>& output) {

    output.clear();

    std::unordered_set<EntityId> visited;

    std::function<bool(EntityId)> visit =
        [&](EntityId id) -> bool {
            const SceneNode* node = scene.find(id);

            if (!node || !visited.insert(id).second)
                return false;

            output.push_back(*node);

            for (EntityId child : node->children) {
                const SceneNode* childNode = scene.find(child);

                if (!childNode || childNode->parent != id ||
                    !visit(child))
                    return false;
            }

            return true;
        };

    return visit(root);
}

bool validEntityId(EditorObjectId id) {
    return id != 0 &&
        id <= std::numeric_limits<EntityId>::max();
}

} // namespace

SceneEditorBridge::SceneEditorBridge(
    Scene& scene,
    SceneEditor& editor,
    SceneHierarchy& hierarchy)
    : scene_(scene),
      editor_(editor),
      hierarchy_(hierarchy) {}

bool SceneEditorBridge::synchronize() {
    SceneHierarchy replacement;
    std::unordered_set<EntityId> visited;

    std::function<bool(EntityId)> addBranch =
        [&](EntityId id) -> bool {
            if (!id || !visited.insert(id).second)
                return false;

            const SceneNode* node = scene_.find(id);
            if (!node)
                return false;

            if (!replacement.add(
                    static_cast<HierarchyObjectId>(id),
                    node->name,
                    static_cast<HierarchyObjectId>(node->parent)))
                return false;

            for (EntityId child : node->children) {
                const SceneNode* childNode = scene_.find(child);

                if (!childNode || childNode->parent != id ||
                    !addBranch(child))
                    return false;
            }

            return true;
        };

    for (EntityId root : scene_.roots()) {
        if (!addBranch(root))
            return false;
    }

    if (visited.size() != scene_.nodes().size())
        return false;

    // Build first, then replace the existing hierarchy atomically.
    hierarchy_ = std::move(replacement);

    const auto previousSelection = editor_.selection().objects();
    std::vector<EditorObjectId> validSelection;

    for (EditorObjectId selected : previousSelection) {
        if (validEntityId(selected) &&
            scene_.find(static_cast<EntityId>(selected)))
            validSelection.push_back(selected);
    }

    editor_.clearSelection();

    if (!validSelection.empty() &&
        !editor_.selectMany(validSelection))
        return false;

    return selectionMatchesScene();
}

bool SceneEditorBridge::selectSceneEntity(EntityId id) {
    if (!id || !scene_.find(id) ||
        !hierarchy_.contains(static_cast<HierarchyObjectId>(id)))
        return false;

    return editor_.select(static_cast<EditorObjectId>(id));
}

bool SceneEditorBridge::selectSceneEntities(
    const std::vector<EntityId>& ids) {

    if (ids.empty())
        return false;

    std::unordered_set<EntityId> unique;
    std::vector<EditorObjectId> converted;

    for (EntityId id : ids) {
        if (!id || !unique.insert(id).second ||
            !scene_.find(id) ||
            !hierarchy_.contains(static_cast<HierarchyObjectId>(id)))
            return false;

        converted.push_back(static_cast<EditorObjectId>(id));
    }

    return editor_.selectMany(converted);
}

bool SceneEditorBridge::createSceneEntity(
    const std::string& name,
    EntityId parent,
    NodeKind kind,
    EntityId& createdId) {

    createdId = 0;

    if (name.empty() || (parent && !scene_.find(parent)))
        return false;

    auto id = std::make_shared<EntityId>(0);
    auto snapshot = std::make_shared<std::vector<SceneNode>>();

    EditorCommand command;
    command.label = "Create scene entity";

    command.redo = [this, id, snapshot, name, parent, kind]() {
        if (snapshot->empty()) {
            *id = scene_.createNode(name, parent, kind);

            if (!*id || !captureSubtree(scene_, *id, *snapshot))
                return false;
        } else {
            if (!scene_.restoreNodes(*snapshot))
                return false;
        }

        return synchronize();
    };

    command.undo = [this, id]() {
        if (!*id || !scene_.destroyNode(*id, true))
            return false;

        return synchronize();
    };

    if (!editor_.execute(std::move(command)))
        return false;

    createdId = *id;
    return createdId != 0;
}


bool SceneEditorBridge::createSceneMeshEntity(
    const std::string& name,
    EntityId parent,
    MeshAssetId meshAsset,
    MaterialId material,
    EntityId& createdId) {

    createdId = 0;

    if (name.empty() || !meshAsset || !material ||
        (parent && !scene_.find(parent)))
        return false;

    auto id = std::make_shared<EntityId>(0);
    auto snapshot = std::make_shared<std::vector<SceneNode>>();

    EditorCommand command;
    command.label = "Create mesh entity";

    command.redo = [this, id, snapshot, name, parent,
                    meshAsset, material]() {
        if (snapshot->empty()) {
            *id = scene_.createNode(name, parent, NodeKind::Mesh);

            if (!*id ||
                !scene_.setMeshAsset(*id, meshAsset) ||
                !scene_.setMaterial(*id, material) ||
                !captureSubtree(scene_, *id, *snapshot)) {
                if (*id)
                    scene_.destroyNode(*id, true);
                return false;
            }
        } else if (!scene_.restoreNodes(*snapshot)) {
            return false;
        }

        return synchronize();
    };

    command.undo = [this, id]() {
        if (!*id || !scene_.destroyNode(*id, true))
            return false;
        return synchronize();
    };

    if (!editor_.execute(std::move(command)))
        return false;

    createdId = *id;
    return createdId != 0;
}

bool SceneEditorBridge::duplicateSceneEntity(
    EntityId source,
    EntityId& duplicateId) {

    duplicateId = 0;

    if (!scene_.find(source))
        return false;

    auto id = std::make_shared<EntityId>(0);
    auto snapshot = std::make_shared<std::vector<SceneNode>>();

    EditorCommand command;
    command.label = "Duplicate scene entity";

    command.redo = [this, source, id, snapshot]() {
        if (snapshot->empty()) {
            *id = scene_.duplicateNode(source);

            if (!*id || !captureSubtree(scene_, *id, *snapshot))
                return false;
        } else {
            if (!scene_.restoreNodes(*snapshot))
                return false;
        }

        return synchronize();
    };

    command.undo = [this, id]() {
        if (!*id || !scene_.destroyNode(*id, true))
            return false;

        return synchronize();
    };

    if (!editor_.execute(std::move(command)))
        return false;

    duplicateId = *id;
    return duplicateId != 0;
}

bool SceneEditorBridge::deleteSceneEntity(EntityId id) {
    if (!id || !scene_.find(id))
        return false;

    auto snapshot = std::make_shared<std::vector<SceneNode>>();

    if (!captureSubtree(scene_, id, *snapshot))
        return false;

    EditorCommand command;
    command.label = "Delete scene subtree";

    command.redo = [this, id]() {
        if (!scene_.destroyNode(id, true))
            return false;

        return synchronize();
    };

    command.undo = [this, snapshot]() {
        if (!scene_.restoreNodes(*snapshot))
            return false;

        return synchronize();
    };

    return editor_.execute(std::move(command));
}

bool SceneEditorBridge::renameSceneEntity(
    EntityId id,
    const std::string& newName) {

    const SceneNode* node = scene_.find(id);

    if (!node || newName.empty())
        return false;

    const std::string oldName = node->name;

    if (oldName == newName)
        return true;

    EditorCommand command;
    command.label = "Rename scene entity";

    command.redo = [this, id, newName]() {
        if (!scene_.renameNode(id, newName))
            return false;

        return synchronize();
    };

    command.undo = [this, id, oldName]() {
        if (!scene_.renameNode(id, oldName))
            return false;

        return synchronize();
    };

    return editor_.execute(std::move(command));
}

bool SceneEditorBridge::reparentSceneEntity(
    EntityId id,
    EntityId newParent) {

    const SceneNode* node = scene_.find(id);

    if (!node || (newParent && !scene_.find(newParent)))
        return false;

    const EntityId oldParent = node->parent;

    if (oldParent == newParent)
        return true;

    if (id == newParent)
        return false;

    if (newParent) {
        const SceneNode* parent = scene_.find(newParent);

        while (parent) {
            if (parent->id == id)
                return false;

            if (!parent->parent)
                break;

            parent = scene_.find(parent->parent);
        }
    }

    return editor_.executeHierarchyOperation(
        "Reparent scene entity",

        [this, id, newParent]() {
            if (!scene_.reparent(id, newParent))
                return false;

            return synchronize();
        },

        [this, id, oldParent]() {
            if (!scene_.reparent(id, oldParent))
                return false;

            return synchronize();
        });
}

bool SceneEditorBridge::applyGroupTransform(
    EditorPivotMode pivotMode,
    const EditorTransformDelta& delta,
    const std::string& label) {

    if (editor_.selection().empty() ||
        !selectionMatchesScene())
        return false;

    EditorTransformReader reader =
        [this](EditorObjectId id, EditorTransformState& state) {
            if (!validEntityId(id))
                return false;

            const SceneNode* node =
                scene_.find(static_cast<EntityId>(id));

            if (!node)
                return false;

            state.position = node->transform.position;
            state.rotation = node->transform.rotationEuler;
            state.scale = node->transform.scale;
            return true;
        };

    EditorTransformWriter writer =
        [this](EditorObjectId id, const EditorTransformState& state) {
            if (!validEntityId(id))
                return false;

            const EntityId entity = static_cast<EntityId>(id);
            const SceneNode* node = scene_.find(entity);

            if (!node)
                return false;

            Transform updated = node->transform;
            updated.position = state.position;
            updated.rotationEuler = state.rotation;
            updated.scale = state.scale;

            return scene_.setTransform(entity, updated);
        };

    EditorCommand command = EditorGroupTransform::createCommand(
        editor_.selection(),
        pivotMode,
        delta,
        std::move(reader),
        std::move(writer),
        label);

    return editor_.execute(std::move(command));
}

bool SceneEditorBridge::selectionMatchesScene() const {
    for (EditorObjectId selected : editor_.selection().objects()) {
        if (!validEntityId(selected))
            return false;

        const EntityId id = static_cast<EntityId>(selected);

        if (!scene_.find(id) ||
            !hierarchy_.contains(static_cast<HierarchyObjectId>(id)))
            return false;
    }

    const EditorObjectId active = editor_.selection().active();

    return active == 0 ||
        (validEntityId(active) &&
         scene_.find(static_cast<EntityId>(active)) &&
         hierarchy_.contains(static_cast<HierarchyObjectId>(active)));
}

} // namespace cinematic
