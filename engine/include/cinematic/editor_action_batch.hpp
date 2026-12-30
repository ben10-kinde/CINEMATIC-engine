#pragma once

#include "cinematic/scene_editor.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace cinematic {

class EditorActionBatch {
public:
    EditorActionBatch(SceneEditor& editor, std::string label);

    bool add(EditorCommand command);
    bool valid() const;
    bool commit();
    void cancel();

    std::size_t size() const;
    bool empty() const;
    bool committed() const;

private:
    SceneEditor& editor_;
    std::string label_;
    std::vector<EditorCommand> commands_;
    bool committed_ = false;
};

} // namespace cinematic
