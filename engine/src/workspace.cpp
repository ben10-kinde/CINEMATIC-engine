#include "cinematic/workspace.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {

bool WorkspaceRect::valid() const {
    return std::isfinite(x) &&
        std::isfinite(y) &&
        std::isfinite(width) &&
        std::isfinite(height) &&
        width >= 0.0f &&
        height >= 0.0f;
}

std::uint64_t WorkspaceManager::addPanel(
    const std::string& name,
    DockPosition position,
    const WorkspaceRect& bounds
) {
    if (name.empty() || !bounds.valid()) {
        return 0;
    }

    for (const auto& panel : panels_) {
        if (panel.name == name) {
            return 0;
        }
    }

    WorkspacePanel panel;
    panel.id = nextPanelId_++;
    panel.name = name;
    panel.position = position;
    panel.bounds = bounds;

    panels_.push_back(panel);
    return panel.id;
}

WorkspacePanel* WorkspaceManager::findPanel(std::uint64_t id) {
    for (auto& panel : panels_) {
        if (panel.id == id) return &panel;
    }
    return nullptr;
}

const WorkspacePanel* WorkspaceManager::findPanel(
    std::uint64_t id
) const {
    for (const auto& panel : panels_) {
        if (panel.id == id) return &panel;
    }
    return nullptr;
}

bool WorkspaceManager::removePanel(std::uint64_t id) {
    auto* panel = findPanel(id);
    if (!panel) return false;

    for (auto& group : tabGroups_) {
        group.panels.erase(
            std::remove(group.panels.begin(), group.panels.end(), id),
            group.panels.end()
        );

        if (group.activePanel == id) {
            group.activePanel = group.panels.empty()
                ? 0 : group.panels.front();
        }
    }

    tabGroups_.erase(
        std::remove_if(
            tabGroups_.begin(),
            tabGroups_.end(),
            [](const WorkspaceTabGroup& group) {
                return group.panels.empty();
            }
        ),
        tabGroups_.end()
    );

    splits_.erase(
        std::remove_if(
            splits_.begin(),
            splits_.end(),
            [id](const WorkspaceSplit& split) {
                return split.first == id || split.second == id;
            }
        ),
        splits_.end()
    );

    panels_.erase(
        std::remove_if(
            panels_.begin(),
            panels_.end(),
            [id](const WorkspacePanel& item) {
                return item.id == id;
            }
        ),
        panels_.end()
    );

    return true;
}

bool WorkspaceManager::setVisible(
    std::uint64_t id,
    bool visible
) {
    auto* panel = findPanel(id);
    if (!panel) return false;

    panel->visible = visible;

    if (!visible) {
        panel->active = false;

        for (auto& group : tabGroups_) {
            if (group.activePanel == id) {
                group.activePanel = 0;

                for (const auto candidate : group.panels) {
                    const auto* next = findPanel(candidate);
                    if (next && next->visible) {
                        group.activePanel = candidate;
                        break;
                    }
                }

                if (group.activePanel != 0) {
                    if (auto* next = findPanel(group.activePanel)) {
                        next->active = true;
                    }
                }
            }
        }
    }

    return true;
}

bool WorkspaceManager::setLocked(std::uint64_t id, bool locked) {
    auto* panel = findPanel(id);
    if (!panel) return false;

    panel->locked = locked;
    return true;
}

bool WorkspaceManager::movePanel(
    std::uint64_t id,
    DockPosition position
) {
    auto* panel = findPanel(id);
    if (!panel || panel->locked) return false;

    panel->position = position;
    return true;
}

bool WorkspaceManager::resizePanel(
    std::uint64_t id,
    const WorkspaceRect& bounds
) {
    auto* panel = findPanel(id);
    if (!panel || panel->locked || !bounds.valid()) {
        return false;
    }

    panel->bounds = bounds;
    return true;
}

bool WorkspaceManager::activatePanel(std::uint64_t id) {
    auto* panel = findPanel(id);
    if (!panel || !panel->visible) return false;

    for (auto& item : panels_) {
        item.active = false;
    }

    panel->active = true;

    for (auto& group : tabGroups_) {
        if (std::find(
            group.panels.begin(),
            group.panels.end(),
            id
        ) != group.panels.end()) {
            group.activePanel = id;
        }
    }

    return true;
}

std::uint64_t WorkspaceManager::createTabGroup() {
    WorkspaceTabGroup group;
    group.id = nextGroupId_++;

    tabGroups_.push_back(group);
    return group.id;
}

bool WorkspaceManager::addToTabGroup(
    std::uint64_t groupId,
    std::uint64_t panelId
) {
    auto* panel = findPanel(panelId);
    if (!panel) return false;

    WorkspaceTabGroup* group = nullptr;

    for (auto& candidate : tabGroups_) {
        if (candidate.id == groupId) {
            group = &candidate;
            break;
        }
    }

    if (!group) return false;

    if (std::find(
        group->panels.begin(),
        group->panels.end(),
        panelId
    ) != group->panels.end()) {
        return false;
    }

    for (auto& existing : tabGroups_) {
        existing.panels.erase(
            std::remove(
                existing.panels.begin(),
                existing.panels.end(),
                panelId
            ),
            existing.panels.end()
        );

        if (existing.activePanel == panelId) {
            existing.activePanel = existing.panels.empty()
                ? 0 : existing.panels.front();
        }
    }

    panel->tabGroup = groupId;
    group->panels.push_back(panelId);

    if (group->activePanel == 0) {
        group->activePanel = panelId;
    }

    return true;
}

bool WorkspaceManager::activateTab(
    std::uint64_t groupId,
    std::uint64_t panelId
) {
    for (auto& group : tabGroups_) {
        if (group.id != groupId) continue;

        if (std::find(
            group.panels.begin(),
            group.panels.end(),
            panelId
        ) == group.panels.end()) {
            return false;
        }

        auto* panel = findPanel(panelId);
        if (!panel || !panel->visible) return false;

        group.activePanel = panelId;
        return activatePanel(panelId);
    }

    return false;
}

bool WorkspaceManager::removeTabGroup(std::uint64_t groupId) {
    auto found = std::find_if(
        tabGroups_.begin(),
        tabGroups_.end(),
        [groupId](const WorkspaceTabGroup& group) {
            return group.id == groupId;
        }
    );

    if (found == tabGroups_.end()) return false;

    for (const auto id : found->panels) {
        if (auto* panel = findPanel(id)) {
            panel->tabGroup = 0;
        }
    }

    tabGroups_.erase(found);
    return true;
}

std::uint64_t WorkspaceManager::createSplit(
    SplitDirection direction,
    float ratio,
    std::uint64_t first,
    std::uint64_t second
) {
    if (first == 0 || second == 0 || first == second ||
        !std::isfinite(ratio) || ratio <= 0.0f || ratio >= 1.0f) {
        return 0;
    }

    if (!findPanel(first) || !findPanel(second)) {
        return 0;
    }

    WorkspaceSplit split;
    split.id = nextSplitId_++;
    split.direction = direction;
    split.ratio = ratio;
    split.first = first;
    split.second = second;

    splits_.push_back(split);
    return split.id;
}

bool WorkspaceManager::setSplitRatio(
    std::uint64_t splitId,
    float ratio
) {
    if (!std::isfinite(ratio) || ratio <= 0.0f || ratio >= 1.0f) {
        return false;
    }

    for (auto& split : splits_) {
        if (split.id == splitId) {
            split.ratio = ratio;
            return true;
        }
    }

    return false;
}

const WorkspaceSplit* WorkspaceManager::findSplit(
    std::uint64_t splitId
) const {
    for (const auto& split : splits_) {
        if (split.id == splitId) return &split;
    }

    return nullptr;
}

bool WorkspaceManager::applyPreset(const std::string& preset) {
    if (preset != "default" &&
        preset != "animation" &&
        preset != "modeling" &&
        preset != "minimal") {
        return false;
    }

    for (auto& panel : panels_) {
        panel.visible = true;
        panel.active = false;

        if (preset == "minimal") {
            panel.visible = panel.position == DockPosition::Center;
        }
    }

    if (preset == "animation") {
        for (auto& panel : panels_) {
            if (panel.name == "Timeline") {
                panel.visible = true;
                panel.position = DockPosition::Bottom;
            }
        }
    }

    if (preset == "modeling") {
        for (auto& panel : panels_) {
            if (panel.name == "Properties") {
                panel.visible = true;
                panel.position = DockPosition::Right;
            }
            if (panel.name == "Hierarchy") {
                panel.visible = true;
                panel.position = DockPosition::Left;
            }
        }
    }

    for (auto& group : tabGroups_) {
        group.activePanel = 0;

        for (const auto id : group.panels) {
            auto* panel = findPanel(id);
            if (panel && panel->visible) {
                group.activePanel = id;
                panel->active = true;
                break;
            }
        }
    }

    return true;
}

bool WorkspaceManager::validate() const {
    for (const auto& panel : panels_) {
        if (panel.id == 0 || panel.name.empty() ||
            !panel.bounds.valid()) {
            return false;
        }

        if (panel.tabGroup != 0) {
            bool found = false;

            for (const auto& group : tabGroups_) {
                if (group.id == panel.tabGroup &&
                    std::find(
                        group.panels.begin(),
                        group.panels.end(),
                        panel.id
                    ) != group.panels.end()) {
                    found = true;
                    break;
                }
            }

            if (!found) return false;
        }
    }

    for (const auto& group : tabGroups_) {
        if (group.id == 0) return false;

        for (const auto id : group.panels) {
            if (!findPanel(id)) return false;
        }

        if (group.activePanel != 0 &&
            std::find(
                group.panels.begin(),
                group.panels.end(),
                group.activePanel
            ) == group.panels.end()) {
            return false;
        }
    }

    for (const auto& split : splits_) {
        if (split.id == 0 ||
            !findPanel(split.first) ||
            !findPanel(split.second) ||
            split.first == split.second ||
            !std::isfinite(split.ratio) ||
            split.ratio <= 0.0f ||
            split.ratio >= 1.0f) {
            return false;
        }
    }

    return true;
}

void WorkspaceManager::clear() {
    panels_.clear();
    splits_.clear();
    tabGroups_.clear();

    nextPanelId_ = 1;
    nextSplitId_ = 1;
    nextGroupId_ = 1;
}

const std::vector<WorkspacePanel>& WorkspaceManager::panels() const {
    return panels_;
}

const std::vector<WorkspaceSplit>& WorkspaceManager::splits() const {
    return splits_;
}

const std::vector<WorkspaceTabGroup>& WorkspaceManager::tabGroups() const {
    return tabGroups_;
}

std::size_t WorkspaceManager::panelCount() const {
    return panels_.size();
}

std::size_t WorkspaceManager::visiblePanelCount() const {
    std::size_t count = 0;

    for (const auto& panel : panels_) {
        if (panel.visible) ++count;
    }

    return count;
}

}
