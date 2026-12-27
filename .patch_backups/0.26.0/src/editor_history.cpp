#include "cinematic/editor_history.hpp"

#include <utility>

namespace cinematic {

EditorCommandHistory::EditorCommandHistory(std::size_t capacity)
    : capacity_(capacity == 0 ? 1 : capacity) {
    commands_.reserve(capacity_);
}

bool EditorCommandHistory::execute(EditorCommand command) {
    if (!command.redo || !command.undo)
        return false;

    try {
        if (!command.redo())
            return false;
    } catch (...) {
        return false;
    }

    if (position_ < commands_.size())
        commands_.erase(
            commands_.begin() + static_cast<std::ptrdiff_t>(position_),
            commands_.end());

    commands_.push_back(std::move(command));
    position_ = commands_.size();

    if (commands_.size() > capacity_) {
        commands_.erase(commands_.begin());
        --position_;
    }

    return true;
}

bool EditorCommandHistory::undo() {
    if (!canUndo())
        return false;

    try {
        if (!commands_[position_ - 1].undo())
            return false;
    } catch (...) {
        return false;
    }

    --position_;
    return true;
}

bool EditorCommandHistory::redo() {
    if (!canRedo())
        return false;

    try {
        if (!commands_[position_].redo())
            return false;
    } catch (...) {
        return false;
    }

    ++position_;
    return true;
}

void EditorCommandHistory::clear() {
    commands_.clear();
    position_ = 0;
}

bool EditorCommandHistory::canUndo() const {
    return position_ > 0;
}

bool EditorCommandHistory::canRedo() const {
    return position_ < commands_.size();
}

std::size_t EditorCommandHistory::size() const {
    return commands_.size();
}

std::size_t EditorCommandHistory::position() const {
    return position_;
}

std::size_t EditorCommandHistory::capacity() const {
    return capacity_;
}

const std::string* EditorCommandHistory::undoLabel() const {
    return canUndo() ? &commands_[position_ - 1].label : nullptr;
}

const std::string* EditorCommandHistory::redoLabel() const {
    return canRedo() ? &commands_[position_].label : nullptr;
}

}
