#include "cinematic/scene_editor.hpp"

#include <iostream>
#include <stdexcept>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

static EditorCommand makeCommand(
    int& value,
    int amount,
    bool returnFailure = false,
    bool throwAfterChange = false) {

    EditorCommand command;
    command.label = "Recovery test";

    command.redo = [&value, amount, returnFailure, throwAfterChange]() {
        value += amount;

        if (throwAfterChange)
            throw std::runtime_error("simulated redo exception");

        return !returnFailure;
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

    if (!check(!editor.executeGuarded(
            makeCommand(value, 5),
            []() -> bool {
                throw std::runtime_error("precondition exception");
            }),
            "precondition exception rejected") ||
        !check(value == 0, "precondition exception changed nothing"))
        return 1;

    if (!check(!editor.executeGuarded(
            makeCommand(value, 7, false, true),
            []() { return true; }),
            "redo exception rejected") ||
        !check(value == 0, "redo exception compensation"))
        return 1;

    if (!check(!editor.executeGuarded(
            makeCommand(value, 9, true),
            []() { return true; }),
            "false redo result rejected") ||
        !check(value == 0, "false redo compensation"))
        return 1;

    if (!check(!editor.executeGuarded(
            makeCommand(value, 11),
            []() { return true; },
            []() -> bool {
                throw std::runtime_error("postcondition exception");
            }),
            "postcondition exception rejected") ||
        !check(value == 0, "postcondition exception compensation"))
        return 1;

    if (!check(editor.executeGuarded(
            makeCommand(value, 3),
            []() { return true; },
            [&]() { return value == 3; }),
            "valid command accepted") ||
        !check(value == 3, "valid command applied") ||
        !check(editor.undo(), "valid command undo") ||
        !check(value == 0, "valid command restored") ||
        !check(editor.redo(), "valid command redo") ||
        !check(value == 3, "valid command reapplied"))
        return 1;

    std::cout
        << "Guarded command recovery OK: precondition exceptions, "
        << "redo exceptions, rejected redo, postcondition exceptions, "
        << "compensation, undo and redo passed.\n";

    return 0;
}
