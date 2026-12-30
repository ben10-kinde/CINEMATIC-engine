#include "cinematic/input_system.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cinematic {

InputEventQueue::InputEventQueue(std::size_t capacity)
    : capacity_(capacity == 0 ? 1 : capacity) {}

bool InputEventQueue::push(const InputEvent& event) {
    if (events_.size() >= capacity_) {
        events_.pop_front();
        ++dropped_;
    }

    events_.push_back(event);
    return true;
}

bool InputEventQueue::pop(InputEvent& event) {
    if (events_.empty()) {
        return false;
    }

    event = events_.front();
    events_.pop_front();
    return true;
}

void InputEventQueue::clear() {
    events_.clear();
}

std::size_t InputEventQueue::size() const {
    return events_.size();
}

std::size_t InputEventQueue::capacity() const {
    return capacity_;
}

std::uint64_t InputEventQueue::droppedEvents() const {
    return dropped_;
}

bool InputEventQueue::empty() const {
    return events_.empty();
}

bool ActionMap::bind(const InputBinding& binding) {
    if (binding.action.empty()) {
        return false;
    }

    for (auto& existing : bindings_) {
        if (existing.device == binding.device &&
            existing.code == binding.code) {
            existing = binding;
            return true;
        }
    }

    bindings_.push_back(binding);
    return true;
}

bool ActionMap::unbind(InputDevice device, int code) {
    const auto oldSize = bindings_.size();

    bindings_.erase(
        std::remove_if(
            bindings_.begin(),
            bindings_.end(),
            [device, code](const InputBinding& binding) {
                return binding.device == device && binding.code == code;
            }
        ),
        bindings_.end()
    );

    return bindings_.size() != oldSize;
}

std::vector<ActionState> ActionMap::process(
    const InputEvent& event
) const {
    std::vector<ActionState> result;

    for (const auto& binding : bindings_) {
        if (binding.device != event.device ||
            binding.code != event.code) {
            continue;
        }

        ActionState state;
        state.action = binding.action;

        switch (event.type) {
            case InputEventType::KeyDown:
            case InputEventType::PointerDown:
            case InputEventType::TouchBegin:
            case InputEventType::GamepadButtonDown:
                state.pressed = true;
                state.value = binding.scale;
                break;

            case InputEventType::KeyUp:
            case InputEventType::PointerUp:
            case InputEventType::TouchEnd:
            case InputEventType::GamepadButtonUp:
                state.released = true;
                break;

            case InputEventType::GamepadAxis:
                state.value = event.value * binding.scale;
                break;

            default:
                continue;
        }

        result.push_back(state);
    }

    return result;
}

std::size_t ActionMap::bindingCount() const {
    return bindings_.size();
}

void ActionMap::clear() {
    bindings_.clear();
}

bool InputContextStack::push(const std::string& context) {
    if (context.empty()) {
        return false;
    }

    contexts_.push_back(context);
    return true;
}

bool InputContextStack::pop() {
    if (contexts_.empty()) {
        return false;
    }

    contexts_.pop_back();
    return true;
}

bool InputContextStack::remove(const std::string& context) {
    const auto oldSize = contexts_.size();

    contexts_.erase(
        std::remove(contexts_.begin(), contexts_.end(), context),
        contexts_.end()
    );

    return contexts_.size() != oldSize;
}

bool InputContextStack::contains(const std::string& context) const {
    return std::find(
        contexts_.begin(),
        contexts_.end(),
        context
    ) != contexts_.end();
}

const std::string& InputContextStack::active() const {
    static const std::string emptyContext;
    return contexts_.empty() ? emptyContext : contexts_.back();
}

std::size_t InputContextStack::size() const {
    return contexts_.size();
}

void InputContextStack::clear() {
    contexts_.clear();
}

TouchGestureRecognizer::TouchGestureRecognizer(
    float tapDistance,
    float swipeDistance
)
    : tapDistance_(std::max(0.0f, tapDistance)),
      swipeDistance_(std::max(tapDistance_, swipeDistance)) {}

std::vector<InputEvent> TouchGestureRecognizer::process(
    const InputEvent& event
) {
    std::vector<InputEvent> result;

    if (event.device != InputDevice::Touch) {
        return result;
    }

    if (event.type == InputEventType::TouchBegin) {
        TouchState state;
        state.startX = event.x;
        state.startY = event.y;
        state.x = event.x;
        state.y = event.y;
        state.startTime = event.timestamp;

        touches_[event.pointerId] = state;
        return result;
    }

    auto found = touches_.find(event.pointerId);
    if (found == touches_.end()) {
        return result;
    }

    found->second.x = event.x;
    found->second.y = event.y;

    if (event.type != InputEventType::TouchEnd) {
        return result;
    }

    const TouchState state = found->second;
    touches_.erase(found);

    const float dx = event.x - state.startX;
    const float dy = event.y - state.startY;
    const float distance = std::sqrt(dx * dx + dy * dy);

    InputEvent gesture;
    gesture.device = InputDevice::Gesture;
    gesture.type = InputEventType::Gesture;
    gesture.pointerId = event.pointerId;
    gesture.x = event.x;
    gesture.y = event.y;
    gesture.deltaX = dx;
    gesture.deltaY = dy;
    gesture.timestamp = event.timestamp;

    if (distance <= tapDistance_) {
        gesture.code = static_cast<int>(GestureType::Tap);
        result.push_back(gesture);
    } else if (distance >= swipeDistance_) {
        gesture.code = static_cast<int>(GestureType::Swipe);
        gesture.value = distance;
        result.push_back(gesture);
    }

    return result;
}

void TouchGestureRecognizer::reset() {
    touches_.clear();
}

InputSystem::InputSystem(std::size_t queueCapacity)
    : queue_(queueCapacity) {}

bool InputSystem::submit(const InputEvent& event) {
    return queue_.push(event);
}

bool InputSystem::nextEvent(InputEvent& event) {
    return queue_.pop(event);
}

InputEventQueue& InputSystem::queue() {
    return queue_;
}

const InputEventQueue& InputSystem::queue() const {
    return queue_;
}

ActionMap& InputSystem::actions() {
    return actions_;
}

const ActionMap& InputSystem::actions() const {
    return actions_;
}

InputContextStack& InputSystem::contexts() {
    return contexts_;
}

const InputContextStack& InputSystem::contexts() const {
    return contexts_;
}

TouchGestureRecognizer& InputSystem::gestures() {
    return gestures_;
}

std::vector<ActionState> InputSystem::process(
    const InputEvent& event
) {
    return actions_.process(event);
}

}
