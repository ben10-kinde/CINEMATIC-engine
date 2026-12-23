#include "cinematic/editor_session.hpp"

#include <iostream>
#include <unordered_map>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

int main() {
    SceneEditor editor(64);
    SceneHierarchy hierarchy;
    EditorSession session(editor, hierarchy);

    if (!check(hierarchy.add(1, "Root"), "create root") ||
        !check(hierarchy.add(2, "Group", 1), "create group") ||
        !check(hierarchy.add(3, "Child", 2), "create child"))
        return 1;

    if (!check(session.selectHierarchyObjects({1, 2, 3}),
               "select hierarchy objects") ||
        !check(session.selectionMatchesHierarchy(),
               "selection matches hierarchy"))
        return 1;

    if (!check(session.removeHierarchySubtree(2),
               "remove hierarchy subtree") ||
        !check(hierarchy.contains(1) && !hierarchy.contains(2) &&
               !hierarchy.contains(3),
               "subtree removed") ||
        !check(editor.selection().size() == 1 &&
               editor.selection().active() == 1,
               "selection preserves surviving object") ||
        !check(session.selectionMatchesHierarchy(),
               "selection remains synchronized"))
        return 1;

    if (!check(hierarchy.add(10, "Object A"), "add object A") ||
        !check(hierarchy.add(11, "Object B"), "add object B") ||
        !check(session.selectHierarchyObjects({10, 11}),
               "select transform objects"))
        return 1;

    std::unordered_map<EditorObjectId, EditorTransformState> states;
    states[10].position = {0, 0, 0};
    states[11].position = {2, 0, 0};

    EditorTransformReader reader =
        [&states](EditorObjectId id, EditorTransformState& out) {
            auto it = states.find(id);
            if (it == states.end())
                return false;
            out = it->second;
            return true;
        };

    EditorTransformWriter writer =
        [&states](EditorObjectId id, const EditorTransformState& value) {
            auto it = states.find(id);
            if (it == states.end())
                return false;
            it->second = value;
            return true;
        };

    EditorTransformDelta delta;
    delta.translation = {1, 0, 0};

    if (!check(session.applyGroupTransform(
                   EditorPivotMode::MedianPoint,
                   delta, reader, writer,
                   "Session group move"),
               "apply grouped transform") ||
        !check(states[10].position.x == 1 &&
               states[11].position.x == 3,
               "grouped positions updated") ||
        !check(editor.canUndo(), "group transform creates history"))
        return 1;

    if (!check(editor.undo(), "undo grouped transform") ||
        !check(states[10].position.x == 0 &&
               states[11].position.x == 2,
               "undo restores original positions") ||
        !check(editor.redo(), "redo grouped transform") ||
        !check(states[10].position.x == 1 &&
               states[11].position.x == 3,
               "redo reapplies grouped positions"))
        return 1;

    if (!check(!session.selectHierarchyObject(999),
               "reject nonexistent hierarchy selection") ||
        !check(!session.removeHierarchySubtree(999),
               "reject nonexistent subtree removal"))
        return 1;

    std::cout
        << "Unified editor session OK: hierarchy selection, subtree "
        << "cleanup, grouped transforms, undo and redo passed.\n";

    return 0;
}
