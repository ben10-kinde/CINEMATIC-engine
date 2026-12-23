#include "cinematic/editor_action_batch.hpp"

#include <iostream>
#include <utility>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

static EditorCommand command(
    const char* label,
    int& value,
    int amount,
    bool shouldFail = false) {

    EditorCommand result;
    result.label = label;
    result.redo = [&value, amount, shouldFail]() {
        if (shouldFail)
            return false;
        value += amount;
        return true;
    };
    result.undo = [&value, amount]() {
        value -= amount;
        return true;
    };
    return result;
}

int main() {
    SceneEditor editor(32);

    int position = 0;
    int rotation = 0;
    int scale = 0;

    EditorActionBatch batch(editor, "Combined object edit");

    if (!check(batch.add(command("Move", position, 4)),
               "add move command") ||
        !check(batch.add(command("Rotate", rotation, 45)),
               "add rotation command") ||
        !check(batch.add(command("Scale", scale, 2)),
               "add scale command") ||
        !check(batch.size() == 3, "batch command count") ||
        !check(batch.valid(), "batch validation") ||
        !check(batch.commit(), "batch commit") ||
        !check(batch.committed(), "committed state") ||
        !check(position == 4 && rotation == 45 && scale == 2,
               "all commands executed") ||
        !check(!batch.add(command("Late command", position, 1)),
               "reject command after commit") ||
        !check(!batch.commit(), "reject duplicate commit") ||
        !check(editor.undo(), "undo batch") ||
        !check(position == 0 && rotation == 0 && scale == 0,
               "batch undo restored values") ||
        !check(editor.redo(), "redo batch") ||
        !check(position == 4 && rotation == 45 && scale == 2,
               "batch redo restored edits"))
        return 1;

    int first = 0;
    int second = 0;

    EditorActionBatch failing(editor, "Failing batch");

    if (!check(failing.add(command("First", first, 10)),
               "add first failing-batch command") ||
        !check(failing.add(command("Second", second, 20, true)),
               "add failing command") ||
        !check(!failing.commit(), "failed batch rejected") ||
        !check(first == 0 && second == 0,
               "failed batch rolled back") ||
        !check(!failing.committed(), "failed batch remains uncommitted") ||
        !check(failing.size() == 2, "failed batch remains available"))
        return 1;

    failing.cancel();

    if (!check(failing.empty(), "cancel clears pending commands") ||
        !check(!failing.valid(), "cancelled batch invalid"))
        return 1;

    EditorActionBatch emptyBatch(editor, "Empty");

    if (!check(!emptyBatch.commit(), "empty batch rejected"))
        return 1;

    std::cout
        << "Editor action batches OK: command staging, validation, "
        << "single undoable commit, duplicate protection, failure "
        << "rollback and cancellation passed.\n";

    return 0;
}
