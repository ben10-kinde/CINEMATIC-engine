#include "cinematic/scene_editor_bridge.hpp"

#include <iostream>

using namespace cinematic;

int main() {
    Scene scene;
    SceneEditor editor;
    SceneHierarchy hierarchy;
    SceneEditorBridge bridge(scene, editor, hierarchy);

    if (!bridge.synchronize())
        return 1;

    EntityId parent = 0;

    if (!bridge.createSceneEntity(
            "Environment", 0, NodeKind::Empty, parent))
        return 2;

    if (!parent || !scene.find(parent) ||
        !hierarchy.contains(parent))
        return 3;

    EntityId child = 0;

    if (!bridge.createSceneEntity(
            "Character", parent, NodeKind::Mesh, child))
        return 4;

    if (scene.find(child)->parent != parent)
        return 5;

    if (!bridge.renameSceneEntity(child, "Hero"))
        return 6;

    if (scene.find(child)->name != "Hero" ||
        hierarchy.get(child)->name != "Hero")
        return 7;

    if (!editor.undo() || scene.find(child)->name != "Character")
        return 8;

    if (!editor.redo() || scene.find(child)->name != "Hero")
        return 9;

    EntityId duplicate = 0;

    if (!bridge.duplicateSceneEntity(child, duplicate))
        return 10;

    if (!duplicate || !scene.find(duplicate) ||
        scene.find(duplicate)->parent != parent)
        return 11;

    if (!editor.undo() || scene.find(duplicate))
        return 12;

    if (!editor.redo() || !scene.find(duplicate))
        return 13;

    if (!bridge.deleteSceneEntity(child) || scene.find(child))
        return 14;

    if (!editor.undo() || !scene.find(child))
        return 15;

    if (scene.find(child)->id != child ||
        scene.find(child)->parent != parent ||
        scene.find(child)->name != "Hero")
        return 16;

    if (!editor.redo() || scene.find(child))
        return 17;

    if (!editor.undo() || !scene.find(child))
        return 18;

    if (!bridge.reparentSceneEntity(child, 0))
        return 19;

    if (scene.find(child)->parent != 0)
        return 20;

    if (!editor.undo() || scene.find(child)->parent != parent)
        return 21;

    if (!bridge.selectionMatchesScene())
        return 22;

    std::cout
        << "Unified scene operations passed\n"
        << "Entity creation and undo/redo: OK\n"
        << "Entity renaming and undo/redo: OK\n"
        << "Subtree duplication and undo/redo: OK\n"
        << "Deletion with original ID restoration: OK\n"
        << "Reparenting and undo/redo: OK\n"
        << "Scene/hierarchy synchronization: OK\n";

    return 0;
}
