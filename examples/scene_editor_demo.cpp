#include "cinematic/scene_editor.hpp"

#include <iostream>
#include <string>
#include <vector>

using namespace cinematic;

static bool check(bool condition, const char* message) {
    if (!condition)
        std::cerr << "FAILED: " << message << '\n';
    return condition;
}

int main() {
    SceneEditor editor(32);

    if (!check(editor.select(1), "select first object") ||
        !check(editor.addSelection(2), "add second object") ||
        !check(editor.addSelection(3), "add third object") ||
        !check(editor.selection().size() == 3, "multi-selection"))
        return 1;

    int hierarchyParent = 0;

    if (!check(editor.executeHierarchyOperation(
            "Reparent object",
            [&]() {
                hierarchyParent = 7;
                return true;
            },
            [&]() {
                hierarchyParent = 0;
                return true;
            }),
            "execute hierarchy operation") ||
        !check(hierarchyParent == 7, "hierarchy operation applied") ||
        !check(editor.canUndo(), "undo available"))
        return 1;

    int transformValue = 0;
    std::vector<EditorObjectId> received;

    auto factory = [&](const std::vector<EditorObjectId>& ids) {
        received = ids;

        EditorCommand command;
        command.label = "Batch selected operation";
        command.redo = [&]() {
            ++transformValue;
            return true;
        };
        command.undo = [&]() {
            --transformValue;
            return true;
        };
        return command;
    };

    if (!check(editor.executeSelectedOperation(factory),
               "execute selected operation") ||
        !check(received.size() == 3, "factory receives full selection") ||
        !check(transformValue == 1, "selected operation applied") ||
        !check(editor.undo(), "undo selected operation") ||
        !check(transformValue == 0, "selected operation undone") ||
        !check(editor.undo(), "undo hierarchy operation") ||
        !check(hierarchyParent == 0, "hierarchy operation undone") ||
        !check(editor.redo(), "redo hierarchy operation") ||
        !check(hierarchyParent == 7, "hierarchy operation redone") ||
        !check(editor.redo(), "redo selected operation") ||
        !check(transformValue == 1, "selected operation redone"))
        return 1;

    if (!check(!editor.executeSelectedOperation({}),
               "empty factory rejected"))
        return 1;

    editor.clearSelection();

    if (!check(!editor.executeSelectedOperation(factory),
               "operation rejected without selection"))
        return 1;

    if (!check(editor.undo(), "undo selected operation before branch test") ||
        !check(editor.executeHierarchyOperation(
                   "New branch",
                   []() { return true; },
                   []() { return true; }),
               "execute new branch") ||
        !check(!editor.canRedo(), "new operation clears redo branch"))
        return 1;

    std::cout
        << "Scene editor workflow OK: coordinated selection, "
        << "undoable hierarchy actions, selected-object operations, "
        << "undo, redo and redo-branch invalidation passed.\n";

    return 0;
}
