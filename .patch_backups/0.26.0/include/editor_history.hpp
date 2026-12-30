#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace cinematic {

struct EditorCommand {
    std::string label;
    std::function<bool()> redo;
    std::function<bool()> undo;
};

class EditorCommandHistory {
public:
    explicit EditorCommandHistory(std::size_t capacity = 256);

    bool execute(EditorCommand command);
    bool undo();
    bool redo();

    void clear();

    bool canUndo() const;
    bool canRedo() const;

    std::size_t size() const;
    std::size_t position() const;
    std::size_t capacity() const;

    const std::string* undoLabel() const;
    const std::string* redoLabel() const;

private:
    std::vector<EditorCommand> commands_;
    std::size_t position_ = 0;
    std::size_t capacity_;
};

}
