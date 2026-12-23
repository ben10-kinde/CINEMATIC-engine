#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {

enum class DockPosition {
    Left,
    Right,
    Top,
    Bottom,
    Center,
    Floating
};

enum class SplitDirection {
    Horizontal,
    Vertical
};

struct WorkspaceRect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    bool valid() const;
};

struct WorkspacePanel {
    std::uint64_t id = 0;
    std::string name;
    DockPosition position = DockPosition::Center;
    WorkspaceRect bounds;
    bool visible = true;
    bool active = false;
    bool locked = false;
    std::uint64_t tabGroup = 0;
};

struct WorkspaceSplit {
    std::uint64_t id = 0;
    SplitDirection direction = SplitDirection::Horizontal;
    float ratio = 0.5f;
    std::uint64_t first = 0;
    std::uint64_t second = 0;
};

struct WorkspaceTabGroup {
    std::uint64_t id = 0;
    std::vector<std::uint64_t> panels;
    std::uint64_t activePanel = 0;
};

class WorkspaceManager {
public:
    std::uint64_t addPanel(
        const std::string& name,
        DockPosition position,
        const WorkspaceRect& bounds
    );

    bool removePanel(std::uint64_t id);
    WorkspacePanel* findPanel(std::uint64_t id);
    const WorkspacePanel* findPanel(std::uint64_t id) const;

    bool setVisible(std::uint64_t id, bool visible);
    bool setLocked(std::uint64_t id, bool locked);
    bool movePanel(std::uint64_t id, DockPosition position);
    bool resizePanel(std::uint64_t id, const WorkspaceRect& bounds);
    bool activatePanel(std::uint64_t id);

    std::uint64_t createTabGroup();
    bool addToTabGroup(std::uint64_t groupId, std::uint64_t panelId);
    bool activateTab(std::uint64_t groupId, std::uint64_t panelId);
    bool removeTabGroup(std::uint64_t groupId);

    std::uint64_t createSplit(
        SplitDirection direction,
        float ratio,
        std::uint64_t first,
        std::uint64_t second
    );

    bool setSplitRatio(std::uint64_t splitId, float ratio);
    const WorkspaceSplit* findSplit(std::uint64_t splitId) const;

    bool applyPreset(const std::string& preset);
    bool validate() const;
    void clear();

    const std::vector<WorkspacePanel>& panels() const;
    const std::vector<WorkspaceSplit>& splits() const;
    const std::vector<WorkspaceTabGroup>& tabGroups() const;

    std::size_t panelCount() const;
    std::size_t visiblePanelCount() const;

private:
    std::vector<WorkspacePanel> panels_;
    std::vector<WorkspaceSplit> splits_;
    std::vector<WorkspaceTabGroup> tabGroups_;

    std::uint64_t nextPanelId_ = 1;
    std::uint64_t nextSplitId_ = 1;
    std::uint64_t nextGroupId_ = 1;
};

}
