#include "cinematic/editor_group_transform.hpp"

#include <cmath>
#include <utility>
#include <vector>

namespace cinematic {
namespace {

struct Entry {
    EditorObjectId id;
    EditorTransformState before;
    EditorTransformState after;
};

bool finiteVec(const Vec3& v) {
    return std::isfinite(v.x) &&
           std::isfinite(v.y) &&
           std::isfinite(v.z);
}

bool validState(const EditorTransformState& s) {
    return finiteVec(s.position) &&
           finiteVec(s.rotation) &&
           finiteVec(s.scale);
}

bool validDelta(const EditorTransformDelta& d) {
    return finiteVec(d.translation) &&
           finiteVec(d.rotation) &&
           finiteVec(d.scaleFactor) &&
           d.scaleFactor.x != 0.0f &&
           d.scaleFactor.y != 0.0f &&
           d.scaleFactor.z != 0.0f;
}

Vec3 rotateXYZ(const Vec3& value, const Vec3& angles) {
    const float cx = std::cos(angles.x);
    const float sx = std::sin(angles.x);
    const float cy = std::cos(angles.y);
    const float sy = std::sin(angles.y);
    const float cz = std::cos(angles.z);
    const float sz = std::sin(angles.z);

    const float x1 = value.x;
    const float y1 = value.y * cx - value.z * sx;
    const float z1 = value.y * sx + value.z * cx;

    const float x2 = x1 * cy + z1 * sy;
    const float y2 = y1;
    const float z2 = -x1 * sy + z1 * cy;

    return {
        x2 * cz - y2 * sz,
        x2 * sz + y2 * cz,
        z2
    };
}

bool apply(
    const std::vector<Entry>& entries,
    bool useAfter,
    const EditorTransformReader& read,
    const EditorTransformWriter& write) {

    std::vector<EditorTransformState> rollback;
    rollback.reserve(entries.size());

    for (const auto& entry : entries) {
        EditorTransformState current;

        if (!read(entry.id, current) || !validState(current))
            return false;

        rollback.push_back(current);
    }

    std::size_t applied = 0;

    for (; applied < entries.size(); ++applied) {
        bool ok = false;

        try {
            ok = write(
                entries[applied].id,
                useAfter
                    ? entries[applied].after
                    : entries[applied].before);
        } catch (...) {
            ok = false;
        }

        if (!ok)
            break;
    }

    if (applied == entries.size())
        return true;

    while (applied > 0) {
        --applied;
        try {
            write(entries[applied].id, rollback[applied]);
        } catch (...) {
            // Best-effort restoration.
        }
    }

    return false;
}

}

EditorCommand EditorGroupTransform::createCommand(
    const EditorSelection& selection,
    EditorPivotMode pivotMode,
    const EditorTransformDelta& delta,
    EditorTransformReader read,
    EditorTransformWriter write,
    const std::string& label) {

    EditorCommand invalid;
    invalid.label = label;

    if (selection.empty() || !read || !write || !validDelta(delta))
        return invalid;

    std::vector<Entry> entries;
    entries.reserve(selection.size());

    Vec3 pivot{0, 0, 0};
    EditorTransformState activeState{};
    bool activeFound = false;

    for (EditorObjectId id : selection.objects()) {
        EditorTransformState state;

        try {
            if (!read(id, state) || !validState(state))
                return invalid;
        } catch (...) {
            return invalid;
        }

        entries.push_back({id, state, state});

        pivot.x += state.position.x;
        pivot.y += state.position.y;
        pivot.z += state.position.z;

        if (id == selection.active()) {
            activeState = state;
            activeFound = true;
        }
    }

    if (pivotMode == EditorPivotMode::ActiveObject) {
        if (!activeFound)
            return invalid;
        pivot = activeState.position;
    } else if (pivotMode == EditorPivotMode::MedianPoint) {
        const float count = static_cast<float>(entries.size());
        pivot.x /= count;
        pivot.y /= count;
        pivot.z /= count;
    } else if (pivotMode == EditorPivotMode::WorldOrigin) {
        pivot = {0, 0, 0};
    } else {
        return invalid;
    }

    for (auto& entry : entries) {
        const auto& original = entry.before;
        auto& result = entry.after;

        Vec3 offset{
            original.position.x - pivot.x,
            original.position.y - pivot.y,
            original.position.z - pivot.z
        };

        offset.x *= delta.scaleFactor.x;
        offset.y *= delta.scaleFactor.y;
        offset.z *= delta.scaleFactor.z;

        offset = rotateXYZ(offset, delta.rotation);

        result.position = {
            pivot.x + offset.x + delta.translation.x,
            pivot.y + offset.y + delta.translation.y,
            pivot.z + offset.z + delta.translation.z
        };

        result.rotation = {
            original.rotation.x + delta.rotation.x,
            original.rotation.y + delta.rotation.y,
            original.rotation.z + delta.rotation.z
        };

        result.scale = {
            original.scale.x * delta.scaleFactor.x,
            original.scale.y * delta.scaleFactor.y,
            original.scale.z * delta.scaleFactor.z
        };

        if (!validState(result))
            return invalid;
    }

    EditorCommand command;
    command.label = label;

    command.redo = [entries, read, write]() {
        return apply(entries, true, read, write);
    };

    command.undo = [entries, read, write]() {
        return apply(entries, false, read, write);
    };

    return command;
}

}
