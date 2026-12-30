#include "cinematic/editor_action_batch.hpp"

#include <utility>

namespace cinematic {

EditorActionBatch::EditorActionBatch(
    SceneEditor& editor,
    std::string label)
    : editor_(editor), label_(std::move(label)) {}

bool EditorActionBatch::add(EditorCommand command) {
    if (committed_ || !command.redo || !command.undo)
        return false;

    commands_.push_back(std::move(command));
    return true;
}

bool EditorActionBatch::valid() const {
    if (committed_ || label_.empty() || commands_.empty())
        return false;

    for (const auto& command : commands_) {
        if (!command.redo || !command.undo)
            return false;
    }

    return true;
}

bool EditorActionBatch::commit() {
    if (!valid())
        return false;

    if (!editor_.executeTransaction(label_, commands_))
        return false;

    committed_ = true;
    return true;
}

void EditorActionBatch::cancel() {
    if (!committed_)
        commands_.clear();
}

std::size_t EditorActionBatch::size() const {
    return commands_.size();
}

bool EditorActionBatch::empty() const {
    return commands_.empty();
}

bool EditorActionBatch::committed() const {
    return committed_;
}

} // namespace cinematic
