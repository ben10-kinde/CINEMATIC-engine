#pragma once

#include "cinematic/editor_batch.hpp"

namespace cinematic {

enum class EditorPivotMode {
    ActiveObject,
    MedianPoint,
    WorldOrigin
};

class EditorGroupTransform {
public:
    static EditorCommand createCommand(
        const EditorSelection& selection,
        EditorPivotMode pivotMode,
        const EditorTransformDelta& delta,
        EditorTransformReader read,
        EditorTransformWriter write,
        const std::string& label = "Group transform");
};

}
