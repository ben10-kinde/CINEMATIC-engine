#include "cinematic/editor_session.hpp"

#include <algorithm>
#include <unordered_set>

namespace cinematic {

EditorSession::EditorSession(
    SceneEditor& editor,
    SceneHierarchy& hierarchy)
    : editor_(editor), hierarchy_(hierarchy) {}

bool EditorSession::selectHierarchyObject(HierarchyObjectId id) {
    if (id == 0 || !hierarchy_.contains(id))
        return false;

    return editor_.select(static_cast<EditorObjectId>(id));
}

bool EditorSession::selectHierarchyObjects(
    const std::vector<HierarchyObjectId>& ids) {

    if (ids.empty())
        return false;

    std::vector<EditorObjectId> selection;
    selection.reserve(ids.size());

    std::unordered_set<HierarchyObjectId> unique;

    for (HierarchyObjectId id : ids) {
        if (id == 0 || !hierarchy_.contains(id) ||
            !unique.insert(id).second)
            return false;

        selection.push_back(static_cast<EditorObjectId>(id));
    }

    return editor_.selectMany(selection);
}

bool EditorSession::reparentHierarchyObject(
    HierarchyObjectId id,
    HierarchyObjectId newParent) {

    if (!hierarchy_.contains(id))
        return false;

    if (newParent != 0 && !hierarchy_.contains(newParent))
        return false;

    return hierarchy_.reparent(id, newParent);
}

bool EditorSession::removeHierarchySubtree(HierarchyObjectId id) {
    if (!hierarchy_.contains(id))
        return false;

    std::vector<EditorObjectId> survivors;

    for (EditorObjectId selected : editor_.selection().objects()) {
        const auto hierarchyId =
            static_cast<HierarchyObjectId>(selected);

        if (hierarchyId != id &&
            !hierarchy_.isAncestor(id, hierarchyId))
            survivors.push_back(selected);
    }

    if (!hierarchy_.removeSubtree(id))
        return false;

    editor_.clearSelection();

    if (!survivors.empty() && !editor_.selectMany(survivors))
        return false;

    return true;
}

bool EditorSession::applyGroupTransform(
    EditorPivotMode pivotMode,
    const EditorTransformDelta& delta,
    EditorTransformReader read,
    EditorTransformWriter write,
    const std::string& label) {

    if (editor_.selection().empty() || !read || !write)
        return false;

    EditorCommand command = EditorGroupTransform::createCommand(
        editor_.selection(),
        pivotMode,
        delta,
        std::move(read),
        std::move(write),
        label);

    return editor_.execute(std::move(command));
}

bool EditorSession::selectionMatchesHierarchy() const {
    for (EditorObjectId id : editor_.selection().objects()) {
        if (id == 0 ||
            !hierarchy_.contains(static_cast<HierarchyObjectId>(id)))
            return false;
    }

    const EditorObjectId active = editor_.selection().active();

    return active == 0 ||
        hierarchy_.contains(static_cast<HierarchyObjectId>(active));
}

} // namespace cinematic
