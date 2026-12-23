#include "cinematic/scene_editor.hpp"

#include <iostream>
#include <stdexcept>
#include <utility>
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
    bool failAfterMutation = false,
    bool throwAfterMutation = false,
    bool failUndo = false) {

    EditorCommand command;
    command.label = label;

    command.redo = [&value, amount, failAfterMutation,
                    throwAfterMutation]() {
        value += amount;

        if (throwAfterMutation)
            throw std::runtime_error("redo failed after mutation");

        return !failAfterMutation;
    };

    command.undo = [&value, amount, failUndo]() {
        if (failUndo)
            return false;

        value -= amount;
        return true;
    };

    // redo() mutates before reporting failure or throwing in this test.
    command.compensateRedo = [&value, amount]() {
        value -= amount;
        return true;
    };

    return command;
}

int main() {
    SceneEditor editor(32);

    int first = 0;
    int second = 0;
    int third = 0;

    std::vector<EditorCommand> failedRedo;
    failedRedo.push_back(makeCommand("First", first, 10));
    failedRedo.push_back(makeCommand("Second", second, 20, true));
    failedRedo.push_back(makeCommand("Third", third, 30));

    if (!check(!editor.executeTransaction(
                   "Partial redo failure", std::move(failedRedo)),
               "partial redo rejected") ||
        !check(first == 0, "first command rolled back") ||
        !check(second == 0, "partially failed command compensated") ||
        !check(third == 0, "later command never executed") ||
        !check(!editor.canUndo(), "failed transaction not recorded"))
        return 1;

    int exceptionValue = 0;

    std::vector<EditorCommand> failedException;
    failedException.push_back(
        makeCommand("Before exception", exceptionValue, 4));
    failedException.push_back(
        makeCommand("Throw after mutation", exceptionValue, 8,
                    false, true));

    if (!check(!editor.executeTransaction(
                   "Exception recovery", std::move(failedException)),
               "exception transaction rejected") ||
        !check(exceptionValue == 0,
               "exception and preceding command compensated"))
        return 1;

    int a = 0;
    int b = 0;
    int c = 0;

    std::vector<EditorCommand> undoFailure;
    undoFailure.push_back(makeCommand("A", a, 1));
    undoFailure.push_back(makeCommand("B", b, 2, false, false, true));
    undoFailure.push_back(makeCommand("C", c, 3));

    // C is undone successfully, then B rejects its undo.
    // Recovery must redo C while leaving A and B unchanged.
    if (!check(editor.executeTransaction(
                   "Undo recovery", std::move(undoFailure)),
               "initial transaction executes") ||
        !check(a == 1 && b == 2 && c == 3,
               "initial state applied") ||
        !check(!editor.undo(), "failed undo rejected") ||
        !check(a == 1 && b == 2 && c == 3,
               "already-undone steps restored"))
        return 1;

    std::cout
        << "Atomic transaction recovery OK: partial redo compensation, "
        << "exception recovery, failed undo restoration and history "
        << "integrity passed.\n";

    return 0;
}
