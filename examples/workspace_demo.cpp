#include "cinematic/workspace.hpp"

#include <iostream>
#include <string>

using namespace cinematic;

static bool check(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        return false;
    }

    std::cout << "PASS: " << message << '\n';
    return true;
}

int main() {
    bool ok = true;
    WorkspaceManager workspace;

    const auto viewport = workspace.addPanel(
        "Viewport", DockPosition::Center, {200, 50, 800, 500}
    );

    const auto hierarchy = workspace.addPanel(
        "Hierarchy", DockPosition::Left, {0, 50, 200, 500}
    );

    const auto properties = workspace.addPanel(
        "Properties", DockPosition::Right, {1000, 50, 250, 500}
    );

    const auto timeline = workspace.addPanel(
        "Timeline", DockPosition::Bottom, {200, 550, 800, 150}
    );

    ok &= check(
        viewport && hierarchy && properties && timeline &&
        workspace.panelCount() == 4,
        "workspace panel registration"
    );

    ok &= check(
        workspace.addPanel(
            "Viewport", DockPosition::Center, {0, 0, 10, 10}
        ) == 0,
        "duplicate panel rejection"
    );

    ok &= check(
        !workspace.addPanel(
            "Invalid", DockPosition::Center, {0, 0, -10, 10}
        ),
        "invalid panel geometry rejection"
    );

    ok &= check(
        workspace.movePanel(hierarchy, DockPosition::Floating),
        "panel docking position change"
    );

    ok &= check(
        workspace.resizePanel(
            hierarchy, {20, 30, 300, 400}
        ),
        "panel resizing"
    );

    workspace.setLocked(properties, true);

    ok &= check(
        !workspace.movePanel(properties, DockPosition::Floating),
        "locked panel movement rejection"
    );

    const auto group = workspace.createTabGroup();

    ok &= check(
        workspace.addToTabGroup(group, hierarchy) &&
        workspace.addToTabGroup(group, properties),
        "tab group creation"
    );

    ok &= check(
        workspace.activateTab(group, properties) &&
        workspace.findPanel(properties)->active,
        "tab activation"
    );

    ok &= check(
        !workspace.activateTab(group, 99999),
        "invalid tab activation rejection"
    );

    const auto split = workspace.createSplit(
        SplitDirection::Horizontal,
        0.35f,
        viewport,
        timeline
    );

    ok &= check(
        split != 0 &&
        workspace.setSplitRatio(split, 0.6f),
        "resizable split management"
    );

    ok &= check(
        !workspace.setSplitRatio(split, 1.5f),
        "invalid split ratio rejection"
    );

    ok &= check(
        workspace.applyPreset("animation") &&
        workspace.findPanel(timeline)->visible &&
        workspace.findPanel(timeline)->position == DockPosition::Bottom,
        "animation workspace preset"
    );

    ok &= check(
        workspace.applyPreset("modeling") &&
        workspace.findPanel(properties)->position == DockPosition::Right,
        "modeling workspace preset"
    );

    ok &= check(
        !workspace.applyPreset("unknown"),
        "unknown preset rejection"
    );

    ok &= check(
        workspace.validate(),
        "workspace structural validation"
    );

    ok &= check(
        workspace.setVisible(hierarchy, false) &&
        !workspace.findPanel(hierarchy)->visible,
        "panel visibility management"
    );

    ok &= check(
        workspace.removePanel(timeline) &&
        workspace.findPanel(timeline) == nullptr,
        "panel removal and split cleanup"
    );

    ok &= check(
        workspace.validate(),
        "workspace validation after removal"
    );

    std::cout << "Workspace panels: "
              << workspace.panelCount() << '\n';

    std::cout << "Visible panels: "
              << workspace.visiblePanelCount() << '\n';

    if (!ok) {
        std::cerr << "Workspace regression FAILED\n";
        return 1;
    }

    std::cout << "\nWorkspace regression PASSED\n";
    return 0;
}
