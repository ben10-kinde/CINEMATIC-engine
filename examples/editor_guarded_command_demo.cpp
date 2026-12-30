#include "cinematic/scene_editor.hpp"

#include <iostream>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

static EditorCommand makeCommand(int& value, int amount) {
    EditorCommand command;
    command.label = "Guarded edit";
    command.redo = [&value, amount]() {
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

    int value = 0;
    bool allowed = true;

    if (!check(editor.executeGuarded(
            makeCommand(value, 5),
            [&]() { return allowed; },
            [&]() { return value == 5; }),
            "valid guarded command") ||
        !check(value == 5, "valid command applied") ||
        !check(editor.undo(), "guarded command undo") ||
        !check(value == 0, "undo restored original value") ||
        !check(editor.redo(), "guarded command redo") ||
        !check(value == 5, "redo reapplied command"))
        return 1;

    allowed = false;

    if (!check(!editor.executeGuarded(
            makeCommand(value, 10),
            [&]() { return allowed; }),
            "failed precondition rejected") ||
        !check(value == 5, "precondition prevented changes"))
        return 1;

    allowed = true;

    if (!check(!editor.executeGuarded(
            makeCommand(value, 7),
            [&]() { return allowed; },
            [&]() { return false; }),
            "failed postcondition rejected") ||
        !check(value == 5, "postcondition failure compensated"))
        return 1;

    if (!check(!editor.executeGuarded(
            makeCommand(value, 1),
            {},
            {}),
            "missing precondition rejected") ||
        !check(value == 5, "invalid command changed nothing"))
        return 1;

    std::cout
        << "Guarded editor commands OK: precondition checks, "
        << "postcondition validation, compensation, undo and redo passed.\n";

    return 0;
}
