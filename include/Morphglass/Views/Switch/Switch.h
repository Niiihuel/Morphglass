//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"

namespace morphglass {
class Label;

namespace detail {
class SwitchModernVisualElement;
class CheckboxVisualElement;
} // namespace detail

// A knob that slides, which is what Automatic is, or a box with a mark.
enum class SwitchStyle { Automatic, Checkbox, Sliding };

// Binary toggle control. Its visual element draws the switch and recognizes its gestures; the
// switch sends ValueChanged when the element reports a committed change and TouchUpInside when
// a tap toggles it.
class Switch : public Control {
    public:
    Switch();

    ~Switch() override;

    bool isOn() const;

    const std::optional<Color> &onTintColor() const;

    void setOnTintColor(std::optional<Color> color);

    // Of the well while it is off. By default that of a phone, which is darker than a Mac's.
    void setOffTintColor(std::optional<Color> color);

    void setOn(bool on, bool animated = false);

    // Null for a checkbox.
    std::shared_ptr<LiquidLensView> liquidLensView() const;

    void setPreferredStyle(SwitchStyle style);

    SwitchStyle preferredStyle() const {
        return preferredStyle_;
    }

    // What a checkbox says beside its box. A sliding switch shows none.
    void setTitle(std::string title);

    const std::string &title() const {
        return title_;
    }

    // A checkbox that stands for several things, only some of them on, shows a dash. A press turns them all
    // on, and any change of the state takes the dash away.
    void setMixed(bool mixed, bool animated = false);

    bool isMixed() const {
        return mixed_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    void performPress() override;

    std::optional<FocusEffect> focusEffect() const override;

    ControlEvent controlEventsForActionTriggered() const override {
        return ControlEvent::ValueChanged;
    }

    void setSemanticContentAttribute(SemanticContentAttribute attribute) override;

    protected:
    std::string defaultAccessibilityLabel() const override;

    std::string defaultAccessibilityValue() const override;

    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::ToggleButton;
    }

    void layoutSubviews() override;

    void stateDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void sendActionsForEvents(ControlEvent events, const Event *event) override;

    private:
    friend class detail::SwitchModernVisualElement;

    void ensureVisualElement();

    // On a television it is the word for its state, in a row that has the focus as a whole.
    bool isWord() const;

    void setOn(bool on, bool animated, bool notifyingVisualElement);

    void visualElement(detail::SwitchModernVisualElement &visualElement, bool transitionedToOn);

    void visualElementHadTouchUpInside(detail::SwitchModernVisualElement &visualElement);

    void updateCheckbox(bool animated);

    std::shared_ptr<detail::SwitchModernVisualElement> visualElement_;
    std::shared_ptr<detail::CheckboxVisualElement> checkbox_;
    std::shared_ptr<Label> word_;
    SwitchStyle preferredStyle_ = SwitchStyle::Automatic;
    std::string title_;
    bool mixed_ = false;
    bool on_ = false;
    std::optional<Color> onTintColor_;
    std::optional<Color> offTintColor_;
};
} // namespace morphglass
