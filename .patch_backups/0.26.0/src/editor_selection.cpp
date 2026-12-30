#include "cinematic/editor_selection.hpp"

#include <algorithm>

namespace cinematic {

bool EditorSelection::select(EditorObjectId id) {
    if (id == 0)
        return false;

    objects_.clear();
    objects_.push_back(id);
    active_ = id;
    return true;
}

bool EditorSelection::add(EditorObjectId id) {
    if (id == 0)
        return false;

    if (!contains(id))
        objects_.push_back(id);

    active_ = id;
    return true;
}

bool EditorSelection::toggle(EditorObjectId id) {
    if (id == 0)
        return false;

    if (contains(id))
        return remove(id);

    return add(id);
}

bool EditorSelection::remove(EditorObjectId id) {
    const auto it = std::find(objects_.begin(), objects_.end(), id);

    if (it == objects_.end())
        return false;

    const bool wasActive = active_ == id;
    objects_.erase(it);

    if (wasActive)
        active_ = objects_.empty() ? 0 : objects_.back();

    return true;
}

bool EditorSelection::selectMany(
    const std::vector<EditorObjectId>& ids) {

    std::vector<EditorObjectId> next;
    next.reserve(ids.size());

    for (EditorObjectId id : ids) {
        if (id == 0)
            continue;

        if (std::find(next.begin(), next.end(), id) == next.end())
            next.push_back(id);
    }

    objects_ = std::move(next);
    active_ = objects_.empty() ? 0 : objects_.back();

    return !objects_.empty();
}

bool EditorSelection::setActive(EditorObjectId id) {
    if (!contains(id))
        return false;

    active_ = id;
    return true;
}

void EditorSelection::clear() {
    objects_.clear();
    active_ = 0;
}

bool EditorSelection::contains(EditorObjectId id) const {
    return std::find(objects_.begin(), objects_.end(), id)
        != objects_.end();
}

bool EditorSelection::empty() const {
    return objects_.empty();
}

std::size_t EditorSelection::size() const {
    return objects_.size();
}

EditorObjectId EditorSelection::active() const {
    return active_;
}

const std::vector<EditorObjectId>& EditorSelection::objects() const {
    return objects_;
}

}
