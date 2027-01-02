//
//  Created by niihuel on 2027/1/1.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/WindowButtons/WindowButtons.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Canvas/Canvas.h"
#include "Morphglass/Views/Control/Control.h"

namespace morphglass {
namespace {
// Of what takes a press, which is a little more than the light.
constexpr double side = 16;
constexpr double light = 14;
constexpr double step = 23;
// What is around it has room in its drawing.
constexpr double bleed = 6;
constexpr double edgeWidth = 0.5;
constexpr double pressedScale = 1.12;

// The glass of a light, which is brighter at its foot, where the light that goes into it at the top comes out.
struct Glass {
    Color top;
    Color middle;
    Color foot;
    // At the sides, and at the top and the foot.
    Color edge;
    Color rim;
};

struct Look {
    const char *name;
    const char *symbol;
    double symbolSize;
    Glass onLight;
    Glass onDark;
    Color sign;
};

Color hex(uint32_t value) {
    const auto part = [&](int shift) { return static_cast<float>(value >> shift & 0xFF) / 255; };
    return Color(part(16), part(8), part(0));
}

const Look &lookOf(WindowButtons::Kind kind) {
    static const std::array looks{
        Look{
            "Close",
            "xmark",
            7.5,
            {hex(0xFE6F64), hex(0xFA7269), hex(0xF79088), hex(0xC50A0B), hex(0xF2766E)},
            {hex(0xF9665B), hex(0xF45047), hex(0xEF6962), hex(0xEA574C), hex(0xF6C4BA)},
            hex(0x6B0D08)
        },
        Look{
            "Minimize",
            "minus",
            8.5,
            {hex(0xFCBB2A), hex(0xFEC32F), hex(0xFFD445), hex(0x9E0A0A), hex(0xF1B736)},
            {hex(0xFBB401), hex(0xFCB400), hex(0xFECF34), hex(0xF4B702), hex(0xF6F574)},
            hex(0x7A4500)
        },
        Look{
            "Full Screen",
            "arrow.up.left.and.arrow.down.right",
            6.5,
            {hex(0x61CF29), hex(0x78D34B), hex(0x9DDF7D), hex(0x0A540A), hex(0x70C848)},
            {hex(0x4BC621), hex(0x00BC00), hex(0x52C43D), hex(0x15B803), hex(0xABF68E)},
            hex(0x085403)
        },
    };
    return looks[static_cast<size_t>(kind)];
}

} // namespace

class WindowButtons::Light final : public Control {
    public:
    void install(Kind kind, std::function<void()> action) {
        look_ = &lookOf(kind);
        setEnabled(action != nullptr);
        setAccessibilityLabel(Localization::text(look_->name));
        drawing_ = Canvas::create([this](GraphicsContext &context, lightmorph::Size size) {
            draw(context, size);
        });
        drawing_->setUserInteractionEnabled(false);
        drawing_->setFrame({-bleed, -bleed, side + 2 * bleed, side + 2 * bleed});
        addSubview(drawing_);
        if (action) {
            addAction([action](const auto &) { action(); }, ControlEvent::TouchUpInside);
        }
    }

    void show(bool isColored, bool hasSign, bool isEdited) {
        isColored = isColored && isEnabled();
        if (isColored_ != isColored || hasSign_ != hasSign || isEdited_ != isEdited) {
            isColored_ = isColored;
            hasSign_ = hasSign;
            isEdited_ = isEdited;
            drawing_->setNeedsDisplay();
        }
    }

    protected:
    void stateDidChange() override {
        Control::stateDidChange();
        // Glass grows under a press.
        const double scale = isHighlighted() ? pressedScale : 1;
        View::animate(0.15, [&] { setTransform(lightmorph::Transform3D::scale(scale, scale)); });
    }

    private:
    void draw(GraphicsContext &context, lightmorph::Size size) const {
        using lightmorph::Path;
        const bool isDark = context.traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark;
        const lightmorph::Rect box{(size.width - light) / 2, (size.height - light) / 2, light, light};
        const Path disc = Path::ellipse(box);
        const double inset = edgeWidth / 2;
        const Path edge = Path::ellipse(
            {box.origin.x + inset, box.origin.y + inset, light - edgeWidth, light - edgeWidth}
        );
        StrokeStyle line;
        line.lineWidth = edgeWidth;
        if (!isColored_) {
            const Color ink = isDark ? Color::white() : Color::black();
            context.fill(disc, ink.withAlphaComponent(isDark ? 0.2F : 0.13F));
            context.stroke(edge, ink.withAlphaComponent(isDark ? 0.12F : 0.05F), line);
            return;
        }
        const Glass &glass = isDark ? look_->onDark : look_->onLight;
        if (!isDark) {
            // Its color goes through it to what is under it.
            auto under = context;
            under.setShadow(GraphicsContext::Shadow{glass.middle.withAlphaComponent(0.3F), 2, {0, 1}});
            under.fill(disc, glass.middle);
        }
        context.fill(disc, Gradient::linear({{glass.top, 0.05}, {glass.middle, 0.45}}));
        context.fill(
            disc,
            Gradient::radial(
                {{glass.foot, isDark ? 0.2 : 0.35}, {glass.foot.withAlphaComponent(0), 1}},
                0,
                light * (isDark ? 0.42 : 0.6),
                {0.5, isDark ? 0.8 : 0.9}
            )
        );
        context.stroke(
            edge,
            Gradient::linear(
                {{glass.rim, 0}, {glass.edge, isDark ? 0.35 : 0.5}, {glass.edge, isDark ? 0.65 : 0.5}, {glass.rim, 1}}
            ),
            line
        );
        const lightmorph::Point middle{size.width / 2, size.height / 2};
        if (hasSign_) {
            const auto sign = Image::systemNamed(
                look_->symbol,
                ImageSymbolConfiguration::withPointSize(look_->symbolSize, ImageSymbolWeight::Bold)
            );
            context.draw(sign->withTintColor(look_->sign), middle);
        } else if (isEdited_) {
            context.fill(Path::ellipse({middle.x - 2, middle.y - 2, 4, 4}), look_->sign);
        }
    }

    const Look *look_ = nullptr;
    bool isColored_ = true;
    bool hasSign_ = false;
    bool isEdited_ = false;
    std::shared_ptr<Canvas> drawing_;
};

std::shared_ptr<WindowButtons> WindowButtons::create(Handlers handlers, double margin) {
    std::shared_ptr<WindowButtons> buttons(new WindowButtons);
    const std::array actions{handlers.close, handlers.minimize, handlers.zoom};
    for (size_t index = 0; index < actions.size(); ++index) {
        const auto light = std::make_shared<Light>();
        light->install(static_cast<Kind>(index), actions[index]);
        light->setFrame({step * static_cast<double>(index), 0, side, side});
        buttons->addSubview(light);
        buttons->lights_[index] = light;
    }
    buttons->setFrame({margin, margin, 2 * step + side, side});
    const auto hover = std::make_shared<HoverGestureRecognizer>();
    hover->addTarget(buttons, &WindowButtons::hovered);
    buttons->addGestureRecognizer(hover);
    buttons->update();
    return buttons;
}

std::shared_ptr<View> WindowButtons::button(Kind kind) const {
    return lights_[static_cast<size_t>(kind)];
}

void WindowButtons::setActive(bool isActive) {
    isActive_ = isActive;
    update();
}

void WindowButtons::setEdited(bool isEdited) {
    if (isEdited_ != isEdited) {
        isEdited_ = isEdited;
        update();
    }
}

void WindowButtons::hovered(HoverGestureRecognizer &gesture) {
    isHovered_ = gesture.state() != GestureState::Ended && gesture.state() != GestureState::Cancelled;
    update();
}

void WindowButtons::update() {
    for (const auto &light : lights_) {
        // The pointer brings the colors back to those of another window.
        light->show(isActive_ || isHovered_, isHovered_, isEdited_ && light == lights_.front());
    }
}

} // namespace morphglass
