#include "cinematic/editor_batch.hpp"

#include <cmath>
#include <iostream>
#include <map>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

int main() {
    std::map<EditorObjectId, EditorTransformState> objects;

    objects[1] = {{1, 0, 0}, {0, 0, 0}, {1, 1, 1}};
    objects[2] = {{2, 0, 0}, {0, 0, 0}, {2, 2, 2}};
    objects[3] = {{3, 0, 0}, {0, 0, 0}, {1, 1, 1}};

    EditorTransformReader read =
        [&objects](EditorObjectId id, EditorTransformState& out) {
            auto it = objects.find(id);
            if (it == objects.end())
                return false;
            out = it->second;
            return true;
        };

    EditorTransformWriter write =
        [&objects](EditorObjectId id, const EditorTransformState& state) {
            auto it = objects.find(id);
            if (it == objects.end())
                return false;
            it->second = state;
            return true;
        };

    EditorSelection selection;
    selection.selectMany({1, 2});

    EditorTransformDelta delta;
    delta.translation = {5, 2, -1};
    delta.rotation = {0, 0, 0.5f};
    delta.scaleFactor = {2, 2, 2};

    EditorCommandHistory history;

    auto command = EditorBatchTransform::createCommand(
        selection, delta, read, write, "Move, rotate and scale selection");

    if (!check(history.execute(std::move(command)), "batch execution") ||
        !check(objects[1].position.x == 6, "first object moved") ||
        !check(objects[2].position.x == 7, "second object moved") ||
        !check(objects[1].scale.x == 2, "first object scaled") ||
        !check(objects[2].scale.x == 4, "second object scaled") ||
        !check(objects[1].rotation.z == 0.5f, "rotation applied") ||
        !check(objects[3].position.x == 3, "unselected object unchanged"))
        return 1;

    if (!check(history.undo(), "batch undo") ||
        !check(objects[1].position.x == 1, "first position restored") ||
        !check(objects[2].position.x == 2, "second position restored") ||
        !check(objects[2].scale.x == 2, "second scale restored") ||
        !check(history.redo(), "batch redo") ||
        !check(objects[1].position.x == 6, "redo position restored"))
        return 1;

    EditorTransformDelta invalidDelta;
    invalidDelta.scaleFactor.x = 0;

    auto invalid = EditorBatchTransform::createCommand(
        selection, invalidDelta, read, write);

    if (!check(!invalid.redo, "invalid delta rejected"))
        return 1;

    EditorSelection empty;
    auto emptyCommand = EditorBatchTransform::createCommand(
        empty, delta, read, write);

    if (!check(!emptyCommand.redo, "empty selection rejected"))
        return 1;

    std::cout
        << "Batch editing OK: multi-object translation, rotation, scaling, "
           "undo, redo, invalid input and selection isolation passed.\n";

    return 0;
}
