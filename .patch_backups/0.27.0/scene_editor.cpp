#include "cinematic/scene_editor.hpp"

#include <utility>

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
