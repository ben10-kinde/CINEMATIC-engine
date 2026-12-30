#pragma once

#include "cinematic/editor_group_transform.hpp"
#include "cinematic/scene_editor.hpp"
#include "cinematic/scene_hierarchy.hpp"

namespace cinematic {

class EditorSession {
public:
    EditorSession(SceneEditor& editor, SceneHierarchy& hierarchy);

    bool selectHierarchyObject(HierarchyObjectId id);
    bool selectHierarchyObjects(
        const std::vector<HierarchyObjectId>& ids);

    bool reparentHierarchyObject(
        HierarchyObjectId id,
        HierarchyObjectId newParent);

    bool removeHierarchySubtree(HierarchyObjectId id);

    bool applyGroupTransform(
        EditorPivotMode pivotMode,
        const EditorTransformDelta& delta,
        EditorTransformReader read,
        EditorTransformWriter write,
        const std::string& label = "Group transform");

    bool selectionMatchesHierarchy() const;

private:
    SceneEditor& editor_;
    SceneHierarchy& hierarchy_;
};

} // namespace cinematic
