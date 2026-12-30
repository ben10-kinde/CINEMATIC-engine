#include "cinematic/ui_system.hpp"

#include <cmath>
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
    UISystem ui;

    const auto panel = ui.create(
        UIElementType::Panel,
        "MainToolbar",
        {0, 0, 800, 100}
    );

    const auto button = ui.create(
        UIElementType::Button,
        "CreateObject",
        {20, 20, 120, 45},
        panel
    );

    const auto slider = ui.create(
        UIElementType::Slider,
        "Zoom",
        {200, 20, 200, 30},
        panel
    );

    const auto field = ui.create(
        UIElementType::TextField,
        "ObjectName",
        {420, 20, 200, 35},
        panel
    );

    const auto checkbox = ui.create(
        UIElementType::Checkbox,
        "EnableGrid",
        {650, 20, 100, 35},
        panel
    );

    ok &= check(
        panel != 0 && button != 0 && slider != 0 &&
        field != 0 && checkbox != 0,
        "UI element creation and hierarchy"
    );

    ok &= check(
        ui.create(UIElementType::Button, "Invalid", {-1, 0, 10, 10}) == 0,
        "invalid UI geometry rejected"
    );

    UIEvent pointer;
    pointer.type = UIEventType::PointerDown;
    pointer.position = {50, 40};

    ok &= check(ui.handle(pointer), "button pointer down");

    pointer.type = UIEventType::PointerUp;

    ok &= check(
        ui.handle(pointer) &&
        ui.lastActivatedElement() == button,
        "button activation"
    );

    pointer.type = UIEventType::PointerDown;
    pointer.position = {250, 30};
    ui.handle(pointer);

    pointer.type = UIEventType::PointerMove;
    pointer.position = {350, 30};
    ui.handle(pointer);

    const auto* zoom = ui.find(slider);

    ok &= check(
        zoom && std::fabs(zoom->value - 0.75f) < 0.001f,
        "continuous slider interaction"
    );

    pointer.type = UIEventType::PointerUp;
    pointer.position = {350, 30};
    ui.handle(pointer);

    pointer.type = UIEventType::PointerDown;
    pointer.position = {450, 30};
    ui.handle(pointer);

    UIEvent text;
    text.type = UIEventType::TextInput;
    text.text = "Camera";

    ok &= check(
        ui.handle(text) &&
        ui.find(field)->text == "Camera",
        "text field input"
    );

    pointer.type = UIEventType::PointerUp;
    pointer.position = {450, 30};
    ui.handle(pointer);

    pointer.type = UIEventType::PointerDown;
    pointer.position = {680, 30};
    ui.handle(pointer);

    pointer.type = UIEventType::PointerUp;
    pointer.position = {680, 30};
    ui.handle(pointer);

    ok &= check(
        ui.find(checkbox)->checked,
        "checkbox interaction"
    );

    ui.setVisible(panel, false);

    ok &= check(
        !ui.handle(UIEvent{
            UIEventType::PointerDown,
            {50, 40},
            "",
            0
        }),
        "hidden parent blocks child interaction"
    );

    ui.setVisible(panel, true);

    ok &= check(
        ui.remove(panel) && ui.size() == 0,
        "recursive UI hierarchy removal"
    );

    if (!ok) {
        std::cerr << "UI system regression FAILED\n";
        return 1;
    }

    std::cout << "\nUI system regression PASSED\n";
    return 0;
}
