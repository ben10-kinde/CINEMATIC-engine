#include "cinematic/scene_hierarchy.hpp"

#include <iostream>

using namespace cinematic;

static bool check(bool value, const char* message) {
    if (!value)
        std::cerr << "FAILED: " << message << '\n';
    return value;
}

int main() {
    SceneHierarchy hierarchy;

    if (!check(hierarchy.add(1, "Environment"), "add root") ||
        !check(hierarchy.add(2, "Buildings", 1), "add child") ||
        !check(hierarchy.add(3, "Tower", 2), "add grandchild") ||
        !check(hierarchy.add(4, "Camera"), "add second root") ||
        !check(!hierarchy.add(1, "Duplicate"), "duplicate rejected") ||
        !check(!hierarchy.add(5, "Missing parent", 99),
               "missing parent rejected") ||
        !check(hierarchy.size() == 4, "node count"))
        return 1;

    if (!check(hierarchy.isAncestor(1, 3), "ancestor lookup") ||
        !check(hierarchy.isAncestor(2, 3), "direct ancestor") ||
        !check(!hierarchy.isAncestor(3, 1), "reverse ancestry") ||
        !check(!hierarchy.reparent(1, 3), "cycle rejected") ||
        !check(!hierarchy.reparent(2, 99), "invalid parent rejected") ||
        !check(hierarchy.reparent(3, 4), "reparent object") ||
        !check(!hierarchy.isAncestor(1, 3), "old ancestry removed") ||
        !check(hierarchy.isAncestor(4, 3), "new ancestry established"))
        return 1;

    if (!check(hierarchy.rename(3, "Tower_Main"), "rename") ||
        !check(hierarchy.get(3) &&
               hierarchy.get(3)->name == "Tower_Main",
               "renamed value") ||
        !check(hierarchy.setVisible(4, false), "hide parent") ||
        !check(!hierarchy.effectiveVisible(3),
               "visibility inherited") ||
        !check(hierarchy.setVisible(3, true),
               "child visibility enabled") ||
        !check(!hierarchy.effectiveVisible(3),
               "hidden parent still hides child") ||
        !check(hierarchy.setVisible(4, true),
               "show parent") ||
        !check(hierarchy.effectiveVisible(3),
               "child visible again") ||
        !check(hierarchy.setLocked(4, true), "lock parent") ||
        !check(hierarchy.effectiveLocked(3),
               "lock inherited") ||
        !check(hierarchy.setLocked(4, false),
               "unlock parent") ||
        !check(!hierarchy.effectiveLocked(3),
               "child unlocked"))
        return 1;

    if (!check(hierarchy.removeSubtree(2), "remove subtree") ||
        !check(!hierarchy.contains(2), "parent removed") ||
        !check(hierarchy.contains(3), "reparented object preserved") ||
        !check(hierarchy.contains(1), "unrelated root preserved") ||
        !check(hierarchy.size() == 3, "remaining node count"))
        return 1;

    if (!check(hierarchy.add(5, "Group", 1), "add subtree parent") ||
        !check(hierarchy.add(6, "Nested object", 5), "add subtree child") ||
        !check(hierarchy.removeSubtree(5), "remove actual subtree") ||
        !check(!hierarchy.contains(5), "subtree parent removed") ||
        !check(!hierarchy.contains(6), "actual descendant removed") ||
        !check(hierarchy.contains(3), "reparented object preserved") ||
        !check(hierarchy.size() == 3, "subtree removal count"))
        return 1;

    const auto rootList = hierarchy.roots();

    if (!check(rootList.size() == 2, "root listing") ||
        !check(!hierarchy.removeSubtree(99), "missing removal rejected"))
        return 1;

    hierarchy.clear();

    if (!check(hierarchy.size() == 0, "clear hierarchy"))
        return 1;

    std::cout
        << "Scene hierarchy OK: parenting, reparenting, cycle prevention, "
           "rename, inherited visibility and locking, subtree deletion "
           "and root listing passed.\n";

    return 0;
}
