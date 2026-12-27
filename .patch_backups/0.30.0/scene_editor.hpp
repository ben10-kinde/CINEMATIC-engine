#pragma once

#include "cinematic/editor_history.hpp"
#include "cinematic/editor_selection.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace cinematic {

class SceneEditor {
public:
    using OperationFactory =
        std::function<EditorCommand(const std::vector<EditorObjectId>&)>;

    explicit SceneEditor(std::size_t historyCapacity = 256);

    bool select(EditorObjectId id);
    bool addSelection(EditorObjectId id);
    bool toggleSelection(EditorObjectId id);
    bool removeSelection(EditorObjectId id);
    bool selectMany(const std::vector<EditorObjectId>& ids);
    void clearSelection();

    const EditorSelection& selection() const;
    const EditorCommandHistory& history() const;

    bool execute(EditorCommand command);
    bool executeGuarded(
        EditorCommand command,
        std::function<bool()> precondition,
        std::function<bool()> postcondition = {});
    bool executeTransaction(
        const std::string& label,
        std::vector<EditorCommand> commands);

    bool executeHierarchyOperation(
        const std::string& label,
        std::function<bool()> redo,
        std::function<bool()> undo);

    bool executeSelectedOperation(const OperationFactory& factory);

    bool undo();
    bool redo();
    void clearHistory();

    bool canUndo() const;
    bool canRedo() const;

private:
    EditorSelection selection_;
    EditorCommandHistory history_;
};

} // namespace cinematic
