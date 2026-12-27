#include "cinematic/scene_editor.hpp"

#include <iostream>
#include <vector>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

static EditorCommand makeCommand(
    const char* label,
    int& value,
    int amount,
    bool failRedo = false) {

    EditorCommand command;
    command.label = label;
    command.redo = [&value, amount, failRedo]() {
        if (failRedo)
            return false;
        value += amount;
        return true;
    };
    command.undo = [&value, amount]() {
        value -= amount;
        return true;
    };
    return command;
}

int main() {
    SceneEditor editor(32);

    int position = 0;
    int rotation = 0;
    int scale = 0;

    std::vector<EditorCommand> successful;
    successful.push_back(makeCommand("Move", position, 5));
    successful.push_back(makeCommand("Rotate", rotation, 90));
    successful.push_back(makeCommand("Scale", scale, 2));

    if (!check(editor.executeTransaction("Transform object",
                                         std::move(successful)),
               "transaction executes") ||
        !check(position == 5 && rotation == 90 && scale == 2,
               "all transaction steps applied") ||
        !check(editor.undo(), "transaction undo") ||
        !check(position == 0 && rotation == 0 && scale == 0,
               "all transaction steps undone") ||
        !check(editor.redo(), "transaction redo") ||
        !check(position == 5 && rotation == 90 && scale == 2,
               "all transaction steps redone"))
        return 1;

    int first = 0;
    int second = 0;

    std::vector<EditorCommand> failing;
    failing.push_back(makeCommand("First", first, 10));
    failing.push_back(makeCommand("Second", second, 20, true));

    if (!check(!editor.executeTransaction("Failing transaction",
                                          std::move(failing)),
               "failed transaction rejected") ||
        !check(first == 0 && second == 0,
               "earlier changes rolled back"))
        return 1;

    if (!check(!editor.executeTransaction("Empty transaction", {}),
               "empty transaction rejected"))
        return 1;

    std::cout
        << "Editor transactions OK: grouped execution, atomic rollback "
        << "on failed step, single-step undo and redo passed.\n";

    return 0;
}
