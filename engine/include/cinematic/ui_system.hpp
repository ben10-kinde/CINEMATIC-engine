#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {

struct UIVec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct UIRect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    bool contains(UIVec2 point) const;
    bool valid() const;
};

enum class UIElementType {
    Panel,
    Button,
    Label,
    Slider,
    TextField,
    Checkbox
};

enum class UIEventType {
    PointerDown,
    PointerUp,
    PointerMove,
    TextInput,
    FocusLost
};

struct UIEvent {
    UIEventType type = UIEventType::PointerDown;
    UIVec2 position;
    std::string text;
    int pointerId = 0;
};

struct UIElement {
    std::uint64_t id = 0;
    UIElementType type = UIElementType::Panel;
    std::string name;
    std::string text;
    UIRect bounds;
    bool visible = true;
    bool enabled = true;
    bool focusable = false;
    bool focused = false;
    bool pressed = false;
    bool checked = false;
    float value = 0.0f;
    float minimum = 0.0f;
    float maximum = 1.0f;
    std::uint64_t parentId = 0;
};

class UISystem {
public:
    std::uint64_t create(
        UIElementType type,
        const std::string& name,
        const UIRect& bounds,
        std::uint64_t parentId = 0
    );

    bool remove(std::uint64_t id);
    UIElement* find(std::uint64_t id);
    const UIElement* find(std::uint64_t id) const;

    bool setVisible(std::uint64_t id, bool visible);
    bool setEnabled(std::uint64_t id, bool enabled);
    bool setText(std::uint64_t id, const std::string& text);
    bool setValue(std::uint64_t id, float value);
    bool setChecked(std::uint64_t id, bool checked);
    bool setBounds(std::uint64_t id, const UIRect& bounds);

    bool handle(const UIEvent& event);

    std::uint64_t focusedElement() const;
    std::uint64_t capturedElement() const;
    std::uint64_t lastActivatedElement() const;

    const std::vector<UIElement>& elements() const;
    std::size_t size() const;
    void clear();

private:
    bool isEffectivelyVisible(const UIElement& element) const;
    bool isDescendantOf(std::uint64_t child, std::uint64_t parent) const;
    void updateSlider(UIElement& element, float x);

    std::vector<UIElement> elements_;
    std::uint64_t nextId_ = 1;
    std::uint64_t focusedId_ = 0;
    std::uint64_t capturedId_ = 0;
    std::uint64_t lastActivatedId_ = 0;
};

}
