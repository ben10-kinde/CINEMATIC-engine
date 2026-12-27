#include "cinematic/editor_batch.hpp"

#include <cmath>
#include <utility>

namespace cinematic {
namespace {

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

EditorTransformState transformed(
    const EditorTransformState& original,
    const EditorTransformDelta& delta) {

    EditorTransformState result = original;

    result.position.x += delta.translation.x;
    result.position.y += delta.translation.y;
    result.position.z += delta.translation.z;

    result.rotation.x += delta.rotation.x;
    result.rotation.y += delta.rotation.y;
    result.rotation.z += delta.rotation.z;

    result.scale.x *= delta.scaleFactor.x;
    result.scale.y *= delta.scaleFactor.y;
    result.scale.z *= delta.scaleFactor.z;

    return result;
}

struct Snapshot {
    EditorObjectId id;
    EditorTransformState state;
};

bool applySnapshots(
    const std::vector<Snapshot>& targets,
    const EditorTransformReader& read,
    const EditorTransformWriter& write) {

    std::vector<Snapshot> rollback;
    rollback.reserve(targets.size());

    for (const auto& target : targets) {
        EditorTransformState current;

        if (!read(target.id, current) || !validState(current))
            return false;

        rollback.push_back({target.id, current});
    }

    std::size_t applied = 0;

    for (; applied < targets.size(); ++applied) {
        bool success = false;

        try {
            success = write(
                targets[applied].id,
                targets[applied].state);
        } catch (...) {
            success = false;
        }

        if (!success)
            break;
    }

    if (applied == targets.size())
        return true;

    while (applied > 0) {
        --applied;

        try {
            write(
                rollback[applied].id,
                rollback[applied].state);
        } catch (...) {
            // Best-effort rollback if an external writer throws.
        }
    }

    return false;
}

}

EditorCommand EditorBatchTransform::createCommand(
    const EditorSelection& selection,
    const EditorTransformDelta& delta,
    EditorTransformReader read,
    EditorTransformWriter write,
    const std::string& label) {

    EditorCommand invalid;
    invalid.label = label;

    if (selection.empty() || !read || !write || !validDelta(delta))
        return invalid;

    std::vector<Snapshot> before;
    std::vector<Snapshot> after;

    before.reserve(selection.size());
    after.reserve(selection.size());

    for (EditorObjectId id : selection.objects()) {
        EditorTransformState state;

        try {
            if (!read(id, state) || !validState(state))
                return invalid;
        } catch (...) {
            return invalid;
        }

        EditorTransformState next = transformed(state, delta);

        if (!validState(next))
            return invalid;

        before.push_back({id, state});
        after.push_back({id, next});
    }

    EditorCommand command;
    command.label = label;

    command.redo = [before, after, read, write]() {
        return applySnapshots(after, read, write);
    };

    command.undo = [before, read, write]() {
        return applySnapshots(before, read, write);
    };

    return command;
}

}
