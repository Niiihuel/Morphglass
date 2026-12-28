//
//  ControlTile.h
//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Control/Control.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class FlexInteraction;
class GradientView;
class HoverGestureRecognizer;
class ImageView;
class Label;
class VisualEffectView;

namespace detail::controlTile {
class Disc;
} // namespace detail::controlTile

// One place of a grid with only the symbol, two beside each other with its texts, or four.
enum class ControlTileSize { Small, Medium, Large };

// A control on its own piece of glass, as those of the Control Center. A press turns it on or off, and sends
// ValueChanged, unless it is only a button. It is as large as `sizeThatFits` says, or as its frame. On a Mac
// it is lighter under the pointer.
class ControlTile final : public Control {
    public:
    // Between the tiles of a grid.
    static constexpr double spacing = 12;

    static std::shared_ptr<ControlTile>
    create(std::string symbol, std::string title, ControlTileSize size = ControlTileSize::Small);

    ControlTileSize tileSize() const {
        return size_;
    }

    void setTileSize(ControlTileSize size);

    const std::string &symbol() const {
        return symbol_;
    }

    void setSymbol(std::string symbol);

    // A small one only says it to assistive technologies.
    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title);

    // What it is at now, such as the name of a network.
    const std::string &subtitle() const {
        return subtitle_;
    }

    void setSubtitle(std::string subtitle);

    bool isOn() const {
        return on_;
    }

    void setOn(bool on, bool animated = false);

    // Behind the symbol while it is on. Without one it is the system's blue, or white in a small one, whose
    // symbol is black then.
    const std::optional<Color> &onTintColor() const {
        return tint_;
    }

    void setOnTintColor(std::optional<Color> color);

    // Whether a press turns it on or off. A button sends TouchUpInside and stays as it is.
    bool isToggle() const {
        return toggle_;
    }

    void setToggle(bool toggle);

    // With it, a press on a medium one calls it, and only one on the disc of its symbol is the control's. On
    // a Mac an arrow says so under the pointer. The other sizes have no use for it.
    void setDetailHandler(std::function<void()> handler);

    // Without glass it is a dark shade of what is behind, for a panel that is of glass already. Its text is
    // white then, whatever the style.
    bool showsGlass() const {
        return showsGlass_;
    }

    void setShowsGlass(bool shows);

    // What fills it without glass, at rest and under the pointer, in place of the dark shade: a card of the
    // app's, say. `setOverrideUserInterfaceStyle` after `setShowsGlass` gives its text another style.
    void setFillColor(Color rest, Color hovered);

    // The backdrop group of its glass, as `VisualEffectView`'s. Set it before it is in a window.
    void setBackdropGroupName(std::optional<std::string> name);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    void performPress() override;

    std::optional<FocusEffect> focusEffect() const override;

    ControlEvent controlEventsForActionTriggered() const override {
        return toggle_ ? ControlEvent::ValueChanged : ControlEvent::TouchUpInside;
    }

    protected:
    std::string defaultAccessibilityLabel() const override;

    std::string defaultAccessibilityValue() const override;

    AccessibilityTraits accessibilityRole() const override;

    void layoutSubviews() override;

    void stateDidChange() override;

    void sendActionsForEvents(ControlEvent events, const Event *event) override;

    private:
    friend class detail::controlTile::Disc;

    void install();

    void installGlass(std::optional<std::string> backdropGroupName);

    bool hasDetails() const;

    void hovered(HoverGestureRecognizer &recognizer);

    void press(const Event *event);

    void update();

    void updateFade();

    bool showsArrow() const;

    ControlTileSize size_ = ControlTileSize::Small;
    std::string symbol_;
    std::string title_;
    std::string subtitle_;
    bool on_ = false;
    bool toggle_ = true;
    bool showsGlass_ = true;
    bool hovered_ = false;
    std::optional<Color> tint_;
    // The shade of the Control Center of macOS 26.
    Color fill_ = Color::black().withAlphaComponent(0.72F);
    Color hoveredFill_ = Color::black().withAlphaComponent(0.63F);
    std::function<void()> detailHandler_;

    std::shared_ptr<VisualEffectView> glass_;
    // The shade, or what the pointer adds to the glass.
    std::shared_ptr<View> surface_;
    std::shared_ptr<FlexInteraction> flex_;
    std::shared_ptr<detail::controlTile::Disc> disc_;
    // The words, and what fades them beside the arrow.
    std::shared_ptr<View> texts_;
    std::shared_ptr<GradientView> fade_;
    std::shared_ptr<Label> titleLabel_;
    std::shared_ptr<Label> subtitleLabel_;
    std::shared_ptr<ImageView> arrow_;
};
} // namespace morphglass
