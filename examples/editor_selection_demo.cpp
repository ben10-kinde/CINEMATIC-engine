#include "cinematic/editor_selection.hpp"

#include <iostream>
#include <vector>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

int main() {
    EditorSelection selection;

    if (!check(selection.select(10), "single selection") ||
        !check(selection.active() == 10, "active object") ||
        !check(selection.add(20), "add object") ||
        !check(selection.add(30), "add second object") ||
        !check(selection.size() == 3, "three selected objects") ||
        !check(selection.active() == 30, "latest object active") ||
        !check(selection.setActive(10), "change active object") ||
        !check(selection.active() == 10, "active object changed") ||
        !check(selection.toggle(20), "toggle removes existing") ||
        !check(!selection.contains(20), "removed object absent") ||
        !check(selection.toggle(40), "toggle adds missing") ||
        !check(selection.contains(40), "new object present"))
        return 1;

    if (!check(selection.selectMany({5, 5, 6, 0, 7, 6}),
               "bulk selection") ||
        !check(selection.size() == 3, "duplicates and zero filtered") ||
        !check(selection.active() == 7, "bulk active object") ||
        !check(selection.remove(7), "remove active object") ||
        !check(selection.active() == 6, "active fallback") ||
        !check(!selection.remove(99), "missing removal rejected") ||
        !check(!selection.setActive(99), "unselected active rejected") ||
        !check(!selection.select(0), "invalid ID rejected"))
        return 1;

    selection.clear();

    if (!check(selection.empty(), "clear selection") ||
        !check(selection.active() == 0, "clear active object") ||
        !check(!selection.selectMany({0, 0}), "empty bulk selection"))
        return 1;

    std::cout
        << "Editor selection OK: single and multi-selection, toggle, "
           "deduplication, active object, removal and clearing passed.\n";

    return 0;
}
