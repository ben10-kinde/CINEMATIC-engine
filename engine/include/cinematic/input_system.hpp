#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace cinematic {

enum class InputDevice {
    Keyboard,
    Pointer,
    Touch,
    Gamepad,
    Gesture
};

enum class InputEventType {
    KeyDown,
    KeyUp,
    PointerMove,
    PointerDown,
    PointerUp,
    TouchBegin,
    TouchMove,
    TouchEnd,
    GamepadButtonDown,
    GamepadButtonUp,
    GamepadAxis,
    Gesture
};

enum class GestureType {
    Tap = 1,
    Swipe,
    Pinch,
    LongPress
};

struct InputEvent {
    InputDevice device = InputDevice::Keyboard;
    InputEventType type = InputEventType::KeyDown;
    int code = 0;
    int pointerId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float deltaX = 0.0f;
    float deltaY = 0.0f;
    float value = 0.0f;
    double timestamp = 0.0;
};

class InputEventQueue {
public:
    explicit InputEventQueue(std::size_t capacity = 1024);

    bool push(const InputEvent& event);
    bool pop(InputEvent& event);
    void clear();

    std::size_t size() const;
    std::size_t capacity() const;
    std::uint64_t droppedEvents() const;
    bool empty() const;

private:
    std::deque<InputEvent> events_;
    std::size_t capacity_;
    std::uint64_t dropped_ = 0;
};

struct InputBinding {
    InputDevice device = InputDevice::Keyboard;
    int code = 0;
    std::string action;
    float scale = 1.0f;
};

struct ActionState {
    std::string action;
    bool pressed = false;
    bool released = false;
    float value = 0.0f;
};

class ActionMap {
public:
    bool bind(const InputBinding& binding);
    bool unbind(InputDevice device, int code);

    std::vector<ActionState> process(const InputEvent& event) const;

    std::size_t bindingCount() const;
    void clear();

private:
    std::vector<InputBinding> bindings_;
};

class InputContextStack {
public:
    bool push(const std::string& context);
    bool pop();
    bool remove(const std::string& context);

    bool contains(const std::string& context) const;
    const std::string& active() const;
    std::size_t size() const;
    void clear();

private:
    std::vector<std::string> contexts_;
};

class TouchGestureRecognizer {
public:
    explicit TouchGestureRecognizer(
        float tapDistance = 12.0f,
        float swipeDistance = 45.0f
    );

    std::vector<InputEvent> process(const InputEvent& event);
    void reset();

private:
    struct TouchState {
        float startX = 0.0f;
        float startY = 0.0f;
        float x = 0.0f;
        float y = 0.0f;
        double startTime = 0.0;
    };

    std::map<int, TouchState> touches_;
    float tapDistance_;
    float swipeDistance_;
};

class InputSystem {
public:
    explicit InputSystem(std::size_t queueCapacity = 1024);

    bool submit(const InputEvent& event);
    bool nextEvent(InputEvent& event);

    InputEventQueue& queue();
    const InputEventQueue& queue() const;

    ActionMap& actions();
    const ActionMap& actions() const;

    InputContextStack& contexts();
    const InputContextStack& contexts() const;

    TouchGestureRecognizer& gestures();

    std::vector<ActionState> process(const InputEvent& event);

private:
    InputEventQueue queue_;
    ActionMap actions_;
    InputContextStack contexts_;
    TouchGestureRecognizer gestures_;
};

}
