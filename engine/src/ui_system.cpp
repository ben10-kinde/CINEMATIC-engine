#include "cinematic/ui_system.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {

bool UIRect::contains(UIVec2 point) const {
    return valid() &&
        point.x >= x &&
        point.y >= y &&
        point.x <= x + width &&
        point.y <= y + height;
}

bool UIRect::valid() const {
    return std::isfinite(x) &&
        std::isfinite(y) &&
        std::isfinite(width) &&
        std::isfinite(height) &&
        width >= 0.0f &&
        height >= 0.0f;
}

std::uint64_t UISystem::create(
    UIElementType type,
    const std::string& name,
    const UIRect& bounds,
    std::uint64_t parentId
) {
    if (name.empty() || !bounds.valid()) {
        return 0;
    }

    if (parentId != 0 && !find(parentId)) {
        return 0;
    }

    UIElement element;
    element.id = nextId_++;
    element.type = type;
    element.name = name;
    element.bounds = bounds;
    element.parentId = parentId;
    element.focusable =
        type == UIElementType::Button ||
        type == UIElementType::Slider ||
        type == UIElementType::TextField ||
        type == UIElementType::Checkbox;

    elements_.push_back(element);
    return element.id;
}

bool UISystem::isDescendantOf(
    std::uint64_t child,
    std::uint64_t parent
) const {
    const UIElement* current = find(child);

    while (current && current->parentId != 0) {
        if (current->parentId == parent) {
            return true;
        }

        current = find(current->parentId);
    }

    return false;
}

bool UISystem::remove(std::uint64_t id) {
    if (!find(id)) {
        return false;
    }

    std::vector<std::uint64_t> removal{id};

    for (std::size_t i = 0; i < removal.size(); ++i) {
        const auto parent = removal[i];

        for (const auto& element : elements_) {
            if (element.parentId == parent) {
                removal.push_back(element.id);
            }
        }
    }

    elements_.erase(
        std::remove_if(
            elements_.begin(),
            elements_.end(),
            [&removal](const UIElement& element) {
                return std::find(
                    removal.begin(),
                    removal.end(),
                    element.id
                ) != removal.end();
            }
        ),
        elements_.end()
    );

    if (std::find(removal.begin(), removal.end(), focusedId_) != removal.end()) {
        focusedId_ = 0;
    }

    if (std::find(removal.begin(), removal.end(), capturedId_) != removal.end()) {
        capturedId_ = 0;
    }

    if (std::find(removal.begin(), removal.end(), lastActivatedId_) != removal.end()) {
        lastActivatedId_ = 0;
    }

    return true;
}

UIElement* UISystem::find(std::uint64_t id) {
    for (auto& element : elements_) {
        if (element.id == id) {
            return &element;
        }
    }

    return nullptr;
}

const UIElement* UISystem::find(std::uint64_t id) const {
    for (const auto& element : elements_) {
        if (element.id == id) {
            return &element;
        }
    }

    return nullptr;
}

bool UISystem::setVisible(std::uint64_t id, bool visible) {
    auto* element = find(id);
    if (!element) return false;

    element->visible = visible;

    if (!visible) {
        if (focusedId_ == id || isDescendantOf(focusedId_, id)) {
            focusedId_ = 0;
        }

        if (capturedId_ == id || isDescendantOf(capturedId_, id)) {
            capturedId_ = 0;
        }
    }

    return true;
}

bool UISystem::setEnabled(std::uint64_t id, bool enabled) {
    auto* element = find(id);
    if (!element) return false;

    element->enabled = enabled;

    if (!enabled && focusedId_ == id) {
        focusedId_ = 0;
    }

    return true;
}

bool UISystem::setText(std::uint64_t id, const std::string& text) {
    auto* element = find(id);
    if (!element) return false;

    element->text = text;
    return true;
}

bool UISystem::setValue(std::uint64_t id, float value) {
    auto* element = find(id);
    if (!element || !std::isfinite(value)) return false;

    element->value = std::max(
        element->minimum,
        std::min(element->maximum, value)
    );

    return true;
}

bool UISystem::setChecked(std::uint64_t id, bool checked) {
    auto* element = find(id);
    if (!element || element->type != UIElementType::Checkbox) {
        return false;
    }

    element->checked = checked;
    return true;
}

bool UISystem::setBounds(std::uint64_t id, const UIRect& bounds) {
    auto* element = find(id);
    if (!element || !bounds.valid()) return false;

    element->bounds = bounds;
    return true;
}

bool UISystem::isEffectivelyVisible(const UIElement& element) const {
    const UIElement* current = &element;

    while (current) {
        if (!current->visible || !current->enabled) {
            return false;
        }

        if (current->parentId == 0) {
            return true;
        }

        current = find(current->parentId);
    }

    return false;
}

void UISystem::updateSlider(UIElement& element, float x) {
    if (element.bounds.width <= 0.0f) return;

    const float ratio = std::max(
        0.0f,
        std::min(
            1.0f,
            (x - element.bounds.x) / element.bounds.width
        )
    );

    element.value =
        element.minimum +
        ratio * (element.maximum - element.minimum);
}

bool UISystem::handle(const UIEvent& event) {
    lastActivatedId_ = 0;

    if (event.type == UIEventType::FocusLost) {
        if (auto* old = find(focusedId_)) {
            old->focused = false;
        }

        if (auto* old = find(capturedId_)) {
            old->pressed = false;
        }

        focusedId_ = 0;
        capturedId_ = 0;
        return true;
    }

    if (event.type == UIEventType::TextInput) {
        auto* focused = find(focusedId_);

        if (!focused ||
            focused->type != UIElementType::TextField ||
            !isEffectivelyVisible(*focused)) {
            return false;
        }

        focused->text += event.text;
        return true;
    }

    if (event.type == UIEventType::PointerDown) {
        capturedId_ = 0;

        for (auto it = elements_.rbegin(); it != elements_.rend(); ++it) {
            if (!isEffectivelyVisible(*it) ||
                !it->bounds.contains(event.position)) {
                continue;
            }

            if (focusedId_ != 0) {
                if (auto* old = find(focusedId_)) {
                    old->focused = false;
                }
            }

            focusedId_ = it->focusable ? it->id : 0;
            it->focused = it->focusable;
            it->pressed = true;
            capturedId_ = it->id;

            if (it->type == UIElementType::Slider) {
                updateSlider(*it, event.position.x);
            }

            return true;
        }

        if (auto* old = find(focusedId_)) {
            old->focused = false;
        }

        focusedId_ = 0;
        return false;
    }

    if (event.type == UIEventType::PointerMove) {
        auto* captured = find(capturedId_);

        if (captured && isEffectivelyVisible(*captured) &&
            captured->type == UIElementType::Slider &&
            captured->pressed) {
            updateSlider(*captured, event.position.x);
            return true;
        }

        return captured != nullptr;
    }

    if (event.type == UIEventType::PointerUp) {
        auto* captured = find(capturedId_);
        if (!captured) return false;

        const bool inside =
            isEffectivelyVisible(*captured) &&
            captured->bounds.contains(event.position);

        captured->pressed = false;

        if (inside) {
            if (captured->type == UIElementType::Button) {
                lastActivatedId_ = captured->id;
            } else if (captured->type == UIElementType::Checkbox) {
                captured->checked = !captured->checked;
                lastActivatedId_ = captured->id;
            } else if (captured->type == UIElementType::Slider) {
                updateSlider(*captured, event.position.x);
                lastActivatedId_ = captured->id;
            }
        }

        capturedId_ = 0;
        return true;
    }

    return false;
}

std::uint64_t UISystem::focusedElement() const {
    return focusedId_;
}

std::uint64_t UISystem::capturedElement() const {
    return capturedId_;
}

std::uint64_t UISystem::lastActivatedElement() const {
    return lastActivatedId_;
}

const std::vector<UIElement>& UISystem::elements() const {
    return elements_;
}

std::size_t UISystem::size() const {
    return elements_.size();
}

void UISystem::clear() {
    elements_.clear();
    focusedId_ = 0;
    capturedId_ = 0;
    lastActivatedId_ = 0;
}

}
