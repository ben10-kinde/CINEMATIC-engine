#include "cinematic/scene_editor_bridge.hpp"

#include <cmath>
#include <iostream>

using namespace cinematic;

static bool near(float a, float b) {
    return std::fabs(a - b) < 0.0001f;
}

int main() {
    Scene scene;

    const EntityId first =
        scene.createNode("First", 0, NodeKind::Mesh);

    const EntityId second =
        scene.createNode("Second", 0, NodeKind::Mesh);

    if (!first || !second)
        return 1;

    SceneEditor editor;
    SceneHierarchy hierarchy;

    SceneEditorBridge bridge(scene, editor, hierarchy);

    if (!bridge.synchronize())
        return 2;

    if (hierarchy.size() != 2)
        return 3;

    if (bridge.selectSceneEntities({first, first}))
        return 4;
    if (bridge.selectSceneEntities({}))
        return 5;
    if (!bridge.selectSceneEntities({first, second}))
        return 6;

    if (!bridge.selectionMatchesScene())
        return 7;

    EditorTransformDelta delta;
    delta.translation = {2.0f, 3.0f, 4.0f};

    if (!bridge.applyGroupTransform(
            EditorPivotMode::MedianPoint,
            delta))
        return 8;

    const SceneNode* a = scene.find(first);
    const SceneNode* b = scene.find(second);

    if (!a || !b ||
        !near(a->transform.position.x, 2.0f) ||
        !near(b->transform.position.y, 3.0f))
        return 9;

    if (!editor.undo())
        return 10;

    a = scene.find(first);
    b = scene.find(second);

    if (!a || !b ||
        !near(a->transform.position.x, 0.0f) ||
        !near(b->transform.position.y, 0.0f))
        return 11;

    if (!editor.redo())
        return 12;

    EntityId group = 0;
    if (!bridge.createSceneEntity("Group", 0, NodeKind::Empty, group) || !group)
        return 13;
    if (!bridge.reparentSceneEntity(first, group) ||
        !bridge.reparentSceneEntity(second, group))
        return 14;
    if (scene.find(first)->parent != group ||
        scene.find(second)->parent != group)
        return 15;
    if (!bridge.reparentSceneEntity(first, 0) ||
        !bridge.reparentSceneEntity(second, 0) ||
        !bridge.deleteSceneEntity(group))
        return 16;

    if (!bridge.reparentSceneEntity(second, first))
        return 17;

    if (scene.find(second)->parent != first ||
        !hierarchy.isAncestor(first, second))
        return 18;

    if (!editor.undo())
        return 19;

    if (scene.find(second)->parent != 0 ||
        hierarchy.isAncestor(first, second))
        return 20;

    if (!editor.redo())
        return 17;

    if (scene.find(second)->parent != first ||
        !bridge.selectionMatchesScene())
        return 18;

    std::cout
        << "Scene editor bridge integration passed\n"
        << "Live scene synchronization: OK\n"
        << "Real entity group transforms: OK\n"
        << "Transform undo/redo: OK\n"
        << "Scene hierarchy reparenting: OK\n"
        << "Hierarchy undo/redo: OK\n";

    return 0;
}
