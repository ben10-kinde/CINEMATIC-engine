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

    if (!bridge.selectSceneEntities({first, second}))
        return 4;

    if (!bridge.selectionMatchesScene())
        return 5;

    EditorTransformDelta delta;
    delta.translation = {2.0f, 3.0f, 4.0f};

    if (!bridge.applyGroupTransform(
            EditorPivotMode::MedianPoint,
            delta))
        return 6;

    const SceneNode* a = scene.find(first);
    const SceneNode* b = scene.find(second);

    if (!a || !b ||
        !near(a->transform.position.x, 2.0f) ||
        !near(b->transform.position.y, 3.0f))
        return 7;

    if (!editor.undo())
        return 8;

    a = scene.find(first);
    b = scene.find(second);

    if (!a || !b ||
        !near(a->transform.position.x, 0.0f) ||
        !near(b->transform.position.y, 0.0f))
        return 9;

    if (!editor.redo())
        return 10;

    if (!bridge.reparentSceneEntity(second, first))
        return 11;

    if (scene.find(second)->parent != first ||
        !hierarchy.isAncestor(first, second))
        return 12;

    if (!editor.undo())
        return 13;

    if (scene.find(second)->parent != 0 ||
        hierarchy.isAncestor(first, second))
        return 14;

    if (!editor.redo())
        return 15;

    if (scene.find(second)->parent != first ||
        !bridge.selectionMatchesScene())
        return 16;

    std::cout
        << "Scene editor bridge integration passed\n"
        << "Live scene synchronization: OK\n"
        << "Real entity group transforms: OK\n"
        << "Transform undo/redo: OK\n"
        << "Scene hierarchy reparenting: OK\n"
        << "Hierarchy undo/redo: OK\n";

    return 0;
}
