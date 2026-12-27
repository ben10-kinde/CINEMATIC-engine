#pragma once

#include "cinematic/editor_history.hpp"
#include "cinematic/editor_selection.hpp"
#include "cinematic/math.hpp"

#include <functional>
#include <string>
#include <vector>

namespace cinematic {

struct EditorTransformState {
    Vec3 position{0, 0, 0};
    Vec3 rotation{0, 0, 0};
    Vec3 scale{1, 1, 1};
};

struct EditorTransformDelta {
    Vec3 translation{0, 0, 0};
    Vec3 rotation{0, 0, 0};
    Vec3 scaleFactor{1, 1, 1};
};

using EditorTransformReader =
    std::function<bool(EditorObjectId, EditorTransformState&)>;

using EditorTransformWriter =
    std::function<bool(EditorObjectId, const EditorTransformState&)>;

class EditorBatchTransform {
public:
    static EditorCommand createCommand(
        const EditorSelection& selection,
        const EditorTransformDelta& delta,
        EditorTransformReader read,
        EditorTransformWriter write,
        const std::string& label = "Batch transform");
};

}
