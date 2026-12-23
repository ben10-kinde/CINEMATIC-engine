#include "cinematic/scene_editor_bridge.hpp"

#include <functional>
#include <limits>
#include <unordered_set>
#include <utility>

namespace cinematic {

SceneEditorBridge::SceneEditorBridge(
    Scene& scene,
    SceneEditor& editor,
    SceneHierarchy& hierarchy)
    : scene_(scene),
      editor_(editor),
      hierarchy_(hierarchy) {}

bool SceneEditorBridge::synchronize() {
    const auto previousSelection = editor_.selection().objects();

    SceneHierarchy replacement;
    std::unordered_set<EntityId> visited;

    std::function<bool(EntityId)> addBranch =
        [&](EntityId id) -> bool {
            if (id == 0 || !visited.insert(id).second)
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

    // Every scene entity must be reachable from a valid root.
    if (visited.size() != scene_.nodes().size())
        return false;

    hierarchy_.clear();

    for (EntityId root : scene_.roots()) {
        if (!addBranch(root))
            return false;
    }

    // Restore only selections that still refer to existing entities.
    std::vector<EditorObjectId> validSelection;

    for (EditorObjectId selected : previousSelection) {
        if (selected == 0 ||
            selected > std::numeric_limits<EntityId>::max())
            continue;

        if (scene_.find(static_cast<EntityId>(selected)))
            validSelection.push_back(selected);
    }

    editor_.clearSelection();

    if (!validSelection.empty() &&
        !editor_.selectMany(validSelection))
        return false;

    return selectionMatchesScene();
}

bool SceneEditorBridge::selectSceneEntity(EntityId id) {
    if (id == 0 || !scene_.find(id) ||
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
    converted.reserve(ids.size());

    for (EntityId id : ids) {
        if (id == 0 || !unique.insert(id).second ||
            !scene_.find(id) ||
            !hierarchy_.contains(static_cast<HierarchyObjectId>(id)))
            return false;

        converted.push_back(static_cast<EditorObjectId>(id));
    }

    return editor_.selectMany(converted);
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

    // Validate the operation before creating a history entry.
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
            if (id == 0 ||
                id > std::numeric_limits<EntityId>::max())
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
            if (id == 0 ||
                id > std::numeric_limits<EntityId>::max())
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
        if (selected == 0 ||
            selected > std::numeric_limits<EntityId>::max())
            return false;

        const EntityId id = static_cast<EntityId>(selected);

        if (!scene_.find(id) ||
            !hierarchy_.contains(static_cast<HierarchyObjectId>(id)))
            return false;
    }

    const EditorObjectId active = editor_.selection().active();

    return active == 0 ||
        (active <= std::numeric_limits<EntityId>::max() &&
         scene_.find(static_cast<EntityId>(active)) &&
         hierarchy_.contains(static_cast<HierarchyObjectId>(active)));
}

} // namespace cinematic
