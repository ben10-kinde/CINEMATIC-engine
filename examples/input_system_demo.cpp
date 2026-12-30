#include "cinematic/input_system.hpp"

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

    InputEventQueue queue(3);

    for (int i = 0; i < 4; ++i) {
        InputEvent event;
        event.code = i;
        queue.push(event);
    }

    InputEvent event;
    ok &= check(queue.size() == 3, "bounded event queue");
    ok &= check(queue.droppedEvents() == 1, "overflow tracking");
    ok &= check(queue.pop(event) && event.code == 1,
                "oldest event discarded on overflow");

    ActionMap map;

    ok &= check(
        map.bind({InputDevice::Keyboard, 87, "move_forward", 1.0f}),
        "keyboard action binding"
    );

    ok &= check(
        map.bind({InputDevice::Gamepad, 1, "jump", 1.0f}),
        "gamepad action binding"
    );

    InputEvent key;
    key.device = InputDevice::Keyboard;
    key.type = InputEventType::KeyDown;
    key.code = 87;

    auto states = map.process(key);

    ok &= check(
        states.size() == 1 &&
        states[0].pressed &&
        states[0].action == "move_forward",
        "keyboard action dispatch"
    );

    InputEvent axis;
    axis.device = InputDevice::Gamepad;
    axis.type = InputEventType::GamepadAxis;
    axis.code = 1;
    axis.value = 0.75f;

    states = map.process(axis);

    ok &= check(
        states.size() == 1 &&
        std::fabs(states[0].value - 0.75f) < 0.001f,
        "analog gamepad axis mapping"
    );

    InputContextStack contexts;
    contexts.push("editor");
    contexts.push("modal_dialog");

    ok &= check(
        contexts.active() == "modal_dialog",
        "top-level input context"
    );

    contexts.pop();

    ok &= check(
        contexts.active() == "editor",
        "input context restoration"
    );

    TouchGestureRecognizer gestures;

    InputEvent touch;
    touch.device = InputDevice::Touch;
    touch.type = InputEventType::TouchBegin;
    touch.pointerId = 7;
    touch.x = 100.0f;
    touch.y = 100.0f;
    touch.timestamp = 1.0;

    gestures.process(touch);

    touch.type = InputEventType::TouchEnd;
    touch.x = 104.0f;
    touch.y = 103.0f;
    touch.timestamp = 1.1;

    auto generated = gestures.process(touch);

    ok &= check(
        generated.size() == 1 &&
        generated[0].code == static_cast<int>(GestureType::Tap),
        "touch tap recognition"
    );

    touch.type = InputEventType::TouchBegin;
    touch.pointerId = 8;
    touch.x = 20.0f;
    touch.y = 20.0f;
    touch.timestamp = 2.0;
    gestures.process(touch);

    touch.type = InputEventType::TouchEnd;
    touch.x = 120.0f;
    touch.y = 25.0f;
    touch.timestamp = 2.2;

    generated = gestures.process(touch);

    ok &= check(
        generated.size() == 1 &&
        generated[0].code == static_cast<int>(GestureType::Swipe),
        "touch swipe recognition"
    );

    InputSystem system(8);
    system.actions().bind(
        {InputDevice::Keyboard, 32, "jump", 1.0f}
    );

    InputEvent jump;
    jump.device = InputDevice::Keyboard;
    jump.type = InputEventType::KeyDown;
    jump.code = 32;

    system.submit(jump);

    InputEvent received;
    bool receivedEvent = system.nextEvent(received);

    states = system.process(received);

    ok &= check(
        receivedEvent &&
        states.size() == 1 &&
        states[0].action == "jump",
        "integrated input system dispatch"
    );

    if (!ok) {
        std::cerr << "Input system regression FAILED\n";
        return 1;
    }

    std::cout << "\nInput system regression PASSED\n";
    return 0;
}
