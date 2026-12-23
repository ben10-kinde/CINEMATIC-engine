#include "cinematic/editor_history.hpp"

#include <iostream>
#include <string>

using namespace cinematic;

static bool check(bool condition, const char* message) {
    if (!condition)
        std::cerr << "FAILED: " << message << '\n';
    return condition;
}

int main() {
    int value = 0;
    EditorCommandHistory history(3);

    auto makeCommand = [&](const std::string& label, int next) {
        const int previous = value;
        return EditorCommand{
            label,
            [&value, next]() {
                value = next;
                return true;
            },
            [&value, previous]() {
                value = previous;
                return true;
            }
        };
    };

    if (!check(history.execute(makeCommand("Create object", 10)),
               "execute create") ||
        !check(history.execute(makeCommand("Move object", 20)),
               "execute move") ||
        !check(history.execute(makeCommand("Scale object", 30)),
               "execute scale") ||
        !check(value == 30, "commands applied") ||
        !check(history.undo() && value == 20, "undo scale") ||
        !check(history.undo() && value == 10, "undo move") ||
        !check(history.redo() && value == 20, "redo move") ||
        !check(history.execute(makeCommand("Rotate object", 40)),
               "execute new branch") ||
        !check(!history.canRedo(), "new command clears redo branch") ||
        !check(history.undo() && value == 20, "undo new branch") ||
        !check(history.redo() && value == 40, "redo new branch"))
        return 1;

    EditorCommand failing{
        "Rejected command",
        [] { return false; },
        [] { return true; }
    };

    if (!check(!history.execute(std::move(failing)),
               "failed command rejected") ||
        !check(value == 40, "failed command leaves state unchanged") ||
        !check(history.size() == 3, "history capacity bounded") ||
        !check(history.undoLabel() != nullptr,
               "undo label available"))
        return 1;

    history.clear();

    if (!check(history.size() == 0, "clear history") ||
        !check(!history.canUndo() && !history.canRedo(),
               "empty history state"))
        return 1;

    std::cout
        << "Editor history OK: execute, undo, redo, branch invalidation, "
           "bounded history, failed commands and clearing passed.\n";

    return 0;
}
