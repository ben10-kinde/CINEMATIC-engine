#include "cinematic/editor_group_transform.hpp"

#include <cmath>
#include <iostream>
#include <map>

using namespace cinematic;

static bool near(float a, float b) {
    return std::fabs(a - b) < 0.0001f;
}

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

int main() {
    std::map<EditorObjectId, EditorTransformState> objects;

    objects[1] = {{0, 0, 0}, {0, 0, 0}, {1, 1, 1}};
    objects[2] = {{2, 0, 0}, {0, 0, 0}, {1, 1, 1}};
    objects[3] = {{4, 0, 0}, {0, 0, 0}, {1, 1, 1}};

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
    selection.setActive(1);

    EditorTransformDelta rotate;
    rotate.rotation.z = 1.57079632679f;

    EditorCommandHistory history;

    auto command = EditorGroupTransform::createCommand(
        selection,
        EditorPivotMode::ActiveObject,
        rotate,
        read,
        write,
        "Rotate group around active object");

    if (!check(history.execute(std::move(command)), "group rotation") ||
        !check(near(objects[1].position.x, 0), "pivot stays in place") ||
        !check(near(objects[1].position.y, 0), "pivot y stays in place") ||
        !check(near(objects[2].position.x, 0), "second object x rotated") ||
        !check(near(objects[2].position.y, 2), "second object y rotated") ||
        !check(near(objects[3].position.x, 4), "unselected object unchanged"))
        return 1;

    if (!check(history.undo(), "undo group rotation") ||
        !check(near(objects[2].position.x, 2), "undo restores x") ||
        !check(near(objects[2].position.y, 0), "undo restores y") ||
        !check(history.redo(), "redo group rotation") ||
        !check(near(objects[2].position.y, 2), "redo restores rotation"))
        return 1;

    selection.selectMany({1, 2});

    EditorTransformDelta scale;
    scale.scaleFactor = {2, 2, 2};

    auto medianCommand = EditorGroupTransform::createCommand(
        selection,
        EditorPivotMode::MedianPoint,
        scale,
        read,
        write,
        "Scale around median");

    if (!check(static_cast<bool>(medianCommand.redo),
               "median command created"))
        return 1;

    if (!check(medianCommand.redo(), "median scaling") ||
        !check(near(objects[1].position.y, -1),
               "median pivot scales first object") ||
        !check(near(objects[2].position.y, 3),
               "median pivot scales second object"))
        return 1;

    if (!check(medianCommand.undo(), "median undo") ||
        !check(near(objects[1].position.y, 0), "median undo restores"))
        return 1;

    auto worldCommand = EditorGroupTransform::createCommand(
        selection,
        EditorPivotMode::WorldOrigin,
        scale,
        read,
        write);

    if (!check(static_cast<bool>(worldCommand.redo),
               "world-origin command created"))
        return 1;

    EditorTransformDelta invalid;
    invalid.scaleFactor.x = 0;

    auto invalidCommand = EditorGroupTransform::createCommand(
        selection,
        EditorPivotMode::ActiveObject,
        invalid,
        read,
        write);

    if (!check(!invalidCommand.redo, "invalid scale rejected"))
        return 1;

    std::cout
        << "Group transforms OK: active, median and world pivots, "
           "group rotation, scaling, undo and redo passed.\n";

    return 0;
}
