#pragma once

#include <cstdint>
#include <vector>

namespace cinematic {

using EditorObjectId = std::uint64_t;

class EditorSelection {
public:
    bool select(EditorObjectId id);
    bool add(EditorObjectId id);
    bool toggle(EditorObjectId id);
    bool remove(EditorObjectId id);

    bool selectMany(const std::vector<EditorObjectId>& ids);
    bool setActive(EditorObjectId id);

    void clear();

    bool contains(EditorObjectId id) const;
    bool empty() const;
    std::size_t size() const;

    EditorObjectId active() const;
    const std::vector<EditorObjectId>& objects() const;

private:
    std::vector<EditorObjectId> objects_;
    EditorObjectId active_ = 0;
};

}
