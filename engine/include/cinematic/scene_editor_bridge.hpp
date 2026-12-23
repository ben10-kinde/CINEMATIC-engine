#pragma once

#include "cinematic/scene.hpp"
#include "cinematic/material.hpp"
#include "cinematic/asset.hpp"
#include "cinematic/scene_editor.hpp"
#include "cinematic/scene_hierarchy.hpp"
#include "cinematic/editor_group_transform.hpp"

#include <string>
#include <vector>

namespace cinematic {

class SceneEditorBridge {
public:
    SceneEditorBridge(
        Scene& scene,
        SceneEditor& editor,
        SceneHierarchy& hierarchy);

    bool synchronize();

    bool selectSceneEntity(EntityId id);
    bool selectSceneEntities(const std::vector<EntityId>& ids);

    bool createSceneEntity(
        const std::string& name,
        EntityId parent,
        NodeKind kind,
        EntityId& createdId);

    bool duplicateSceneEntity(
        EntityId id,
        EntityId& duplicateId);

    bool createSceneMeshEntity(
        const std::string& name,
        EntityId parent,
        MeshAssetId meshAsset,
        MaterialId material,
        EntityId& createdId);

    bool deleteSceneEntity(EntityId id);

    bool renameSceneEntity(
        EntityId id,
        const std::string& newName);

    bool reparentSceneEntity(
        EntityId id,
        EntityId newParent);

    bool applyGroupTransform(
        EditorPivotMode pivotMode,
        const EditorTransformDelta& delta,
        const std::string& label = "Scene group transform");

    bool selectionMatchesScene() const;

private:
    Scene& scene_;
    SceneEditor& editor_;
    SceneHierarchy& hierarchy_;
};

} // namespace cinematic
