#include "cinematic/scene_editor.hpp"

#include <utility>
#include <memory>

namespace cinematic {

SceneEditor::SceneEditor(std::size_t historyCapacity)
    : history_(historyCapacity) {}

bool SceneEditor::select(EditorObjectId id) {
    return selection_.select(id);
}

bool SceneEditor::addSelection(EditorObjectId id) {
    return selection_.add(id);
}

bool SceneEditor::toggleSelection(EditorObjectId id) {
    return selection_.toggle(id);
}

bool SceneEditor::removeSelection(EditorObjectId id) {
    return selection_.remove(id);
}

bool SceneEditor::selectMany(
    const std::vector<EditorObjectId>& ids) {
    return selection_.selectMany(ids);
}

void SceneEditor::clearSelection() {
    selection_.clear();
}

const EditorSelection& SceneEditor::selection() const {
    return selection_;
}

const EditorCommandHistory& SceneEditor::history() const {
    return history_;
}

bool SceneEditor::execute(EditorCommand command) {
    return history_.execute(std::move(command));
}

bool SceneEditor::executeGuarded(
    EditorCommand command,
    std::function<bool()> precondition,
    std::function<bool()> postcondition) {

    if (!precondition || !command.redo || !command.undo)
        return false;

    auto sharedCommand =
        std::make_shared<EditorCommand>(std::move(command));

    EditorCommand guarded;
    guarded.label = sharedCommand->label;

    guarded.redo = [sharedCommand, precondition, postcondition]() {
        bool operationAttempted = false;
        bool compensationAttempted = false;

        auto compensate = [&]() {
            if (!operationAttempted || compensationAttempted)
                return;

            compensationAttempted = true;

            try {
                sharedCommand->undo();
            } catch (...) {
                // Preserve failure result; compensation was attempted.
            }
        };

        try {
            if (!precondition())
                return false;

            operationAttempted = true;

            if (!sharedCommand->redo()) {
                compensate();
                return false;
            }

            if (postcondition && !postcondition()) {
                compensate();
                return false;
            }

            return true;
        } catch (...) {
            compensate();
            return false;
        }
    };

    guarded.undo = [sharedCommand]() {
        try {
            return sharedCommand->undo();
        } catch (...) {
            return false;
        }
    };

    return history_.execute(std::move(guarded));
}

bool SceneEditor::executeTransaction(
    const std::string& label,
    std::vector<EditorCommand> commands) {

    if (label.empty() || commands.empty())
        return false;

    for (const auto& command : commands) {
        if (!command.redo || !command.undo)
            return false;
    }

    auto steps = std::make_shared<std::vector<EditorCommand>>(
        std::move(commands));

    EditorCommand transaction;
    transaction.label = label;

    transaction.redo = [steps]() {
        std::size_t index = 0;

        for (; index < steps->size(); ++index) {
            bool succeeded = false;

            try {
                succeeded = (*steps)[index].redo();
            } catch (...) {
                succeeded = false;
            }

            if (succeeded)
                continue;

            // Only compensate the failed operation when it explicitly
            // provides recovery for a possible partial mutation.
            if ((*steps)[index].compensateRedo) {
                try {
                    (*steps)[index].compensateRedo();
                } catch (...) {
                    // Continue attempting rollback.
                }
            }

            // Roll back only operations whose redo completed successfully.
            while (index > 0) {
                --index;
                try {
                    (*steps)[index].undo();
                } catch (...) {
                    // Continue attempting rollback.
                }
            }

            return false;
        }

        return true;
    };

    transaction.undo = [steps]() {
        std::size_t index = steps->size();

        while (index > 0) {
            --index;

            bool succeeded = false;

            try {
                succeeded = (*steps)[index].undo();
            } catch (...) {
                succeeded = false;
            }

            if (succeeded)
                continue;

            // Compensate the failed undo only when explicitly supplied.
            if ((*steps)[index].compensateUndo) {
                try {
                    (*steps)[index].compensateUndo();
                } catch (...) {
                    // Continue best-effort restoration.
                }
            }

            // Restore every later step whose undo already succeeded.
            for (std::size_t restore = index + 1;
                 restore < steps->size(); ++restore) {
                try {
                    (*steps)[restore].redo();
                } catch (...) {
                    // Continue best-effort restoration.
                }
            }

            return false;
        }

        return true;
    };

    return history_.execute(std::move(transaction));
}

bool SceneEditor::executeHierarchyOperation(
    const std::string& label,
    std::function<bool()> redoAction,
    std::function<bool()> undoAction) {

    if (!redoAction || !undoAction)
        return false;

    EditorCommand command;
    command.label = label;
    command.redo = std::move(redoAction);
    command.undo = std::move(undoAction);

    return history_.execute(std::move(command));
}

bool SceneEditor::executeSelectedOperation(
    const OperationFactory& factory) {

    if (!factory || selection_.empty())
        return false;

    EditorCommand command = factory(selection_.objects());

    if (!command.redo || !command.undo)
        return false;

    return history_.execute(std::move(command));
}

bool SceneEditor::undo() {
    return history_.undo();
}

bool SceneEditor::redo() {
    return history_.redo();
}

void SceneEditor::clearHistory() {
    history_.clear();
}

bool SceneEditor::canUndo() const {
    return history_.canUndo();
}

bool SceneEditor::canRedo() const {
    return history_.canRedo();
}

} // namespace cinematic
