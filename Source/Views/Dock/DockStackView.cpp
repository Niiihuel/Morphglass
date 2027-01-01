//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Dock/DockStackView.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass::detail::dock {
namespace {
// Measured on macOS 27, with pictures of 64 points.
constexpr double fanRadius = 2968.0 / 64;
constexpr double fanStart = 82.0 / 64;
constexpr double fanTop = 120;
constexpr double fanLabelGap = 5;
constexpr double fanButton = 56.0 / 64;
constexpr double labelHeight = 26;
constexpr double labelInset = 13;
constexpr double labelSize = 13;
constexpr double cellSide = 128;
constexpr double cellPicture = 100;
constexpr double cellPictureMiddle = 56;
constexpr double cellLabelMiddle = 115;
constexpr double cellButton = 64;
constexpr double panelSide = 17;
constexpr double panelTop = 32;
constexpr double panelBottom = 12;
constexpr double panelTitle = 19;
constexpr double panelRadius = 27;
constexpr double panelMargin = 31;
constexpr double panelGap = 3;
// Of the button.
constexpr double arrowWidth = 32.0 / 64;
constexpr double arrowHeight = 29.0 / 64;

constexpr double fanOpening = 0.24;
constexpr double gridOpening = 0.2;
constexpr double appearing = 0.3;
// A fan stops halfway while it fades.
constexpr double closing = 0.15;
constexpr double fanClosed = 0.5;
constexpr double fanFading = 0.35;
constexpr double gridSmallest = 0.1;

std::shared_ptr<Label> makeLabel(const std::string &text) {
    auto label = std::make_shared<Label>();
    label->setFont(Font::systemFont(labelSize));
    label->setTextAlignment(TextAlignment::Center);
    label->setText(text);
    return label;
}

// An arrow that turns to what it opens.
Shape openShape() {
    return Shape::custom("dock open", [](lightmorph::Rect rect, const std::vector<double> &) {
        const auto at = [&](double x, double y) {
            return lightmorph::path::Vec2{
                rect.origin.x + x * rect.size.width, rect.origin.y + y * rect.size.height
            };
        };
        lightmorph::Path path;
        path.moveToPoint(at(0.5, 0.25));
        path.addCurveToPoint(at(0, 1), at(0.17, 0.27), at(0, 0.55));
        path.addCurveToPoint(at(0.5, 0.75), at(0.12, 0.8), at(0.28, 0.74));
        path.addLineToPoint(at(0.5, 0.96));
        path.addQuadCurveToPoint(at(0.56, 0.95), at(0.51, 1.02));
        path.addLineToPoint(at(0.98, 0.54));
        path.addQuadCurveToPoint(at(0.98, 0.46), at(1.02, 0.5));
        path.addLineToPoint(at(0.56, 0.05));
        path.addQuadCurveToPoint(at(0.5, 0.04), at(0.51, -0.02));
        path.closeSubpath();
        return path;
    });
}
} // namespace

Shape chevronShape() {
    return Shape::custom("dock chevron", [](lightmorph::Rect rect, const std::vector<double> &) {
        lightmorph::Path path;
        path.moveToPoint({rect.origin.x, rect.origin.y});
        path.addLineToPoint({rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height});
        path.addLineToPoint({rect.origin.x + rect.size.width, rect.origin.y});
        return path;
    });
}

// A picture with its name at a side or under it. The one without a picture opens the rest.
class StackView::Entry final : public Control {
    public:
    Entry(const DockStackItem &item, bool isInFan)
        : identifier(item.identifier), isInFan_(isInFan), picture_(std::make_shared<ImageView>(item.image)),
          label_(makeLabel(item.title)), title_(item.title) {
        picture_->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
        if (!item.image) {
            const auto black = [](float alpha) { return Color::black().withAlphaComponent(alpha); };
            const auto white = [](float alpha) { return Color::white().withAlphaComponent(alpha); };
            button_ = ShapeView::create(Shape::circle(), std::nullopt);
            arrow_ = ShapeView::create(
                openShape(), isInFan ? shade(black(0.66F), white(0.77F)) : shade(black(0.62F), white(0.89F))
            );
            if (isInFan) {
                button_->setFill(shade(white(0.5F), black(0.27F)));
                button_->setStroke(shade(black(0.08F), black(0.85F)));
            } else {
                button_->setStroke(shade(black(0.61F), white(0.87F)));
                button_->setStrokeStyle({.lineWidth = 2, .isInside = true});
            }
        }
        if (isInFan) {
            picture_->layer()->setShadowOpacity(0.26F);
            picture_->layer()->setShadowRadius(11);
            picture_->layer()->setShadowOffset({0, 14});
            glass_ =
                std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
            glass_->setContinuousCornerRadius(labelHeight / 2);
        }
    }

    void install() {
        for (const auto &part : std::initializer_list<std::shared_ptr<View>>{picture_, button_, glass_}) {
            if (part) {
                part->setUserInteractionEnabled(false);
                addSubview(part);
            }
        }
        if (arrow_) {
            button_->addSubview(arrow_);
        }
        (glass_ ? glass_->contentView() : std::static_pointer_cast<View>(shared_from_this()))
            ->addSubview(label_);
    }

    // The side of its picture, and how large its name is on its way.
    void place(double side, double labelScale) {
        const auto size = bounds().size;
        const double middle = isInFan_ ? size.height / 2 : cellPictureMiddle;
        const double x = isInFan_ ? size.width - side / 2 : size.width / 2;
        picture_->setFrame({x - side / 2, middle - side / 2, side, side});
        if (button_) {
            const double length = isInFan_ ? side * fanButton : cellButton;
            button_->setFrame({x - length / 2, middle - length / 2, length, length});
            const lightmorph::Size arrow{length * arrowWidth, length * arrowHeight};
            arrow_->setFrame(
                {(length - arrow.width) / 2, (length - arrow.height) / 2 - 1, arrow.width, arrow.height}
            );
        }
        const auto text = label_->sizeThatFits({1000, labelHeight});
        if (glass_) {
            const double width = labelWidth();
            glass_->setBounds({0, 0, width, labelHeight});
            glass_->setCenter({size.width - side - fanLabelGap - width * labelScale / 2, middle});
            glass_->setTransform(lightmorph::Transform3D::scale(labelScale, labelScale));
            label_->setFrame(
                {labelInset, (labelHeight - text.height) / 2, width - 2 * labelInset, text.height}
            );
        } else {
            label_->setFrame({4, std::round(cellLabelMiddle - text.height / 2), size.width - 8, text.height});
        }
    }

    double labelWidth() const {
        return std::ceil(label_->sizeThatFits({1000, labelHeight}).width) + 1 + 2 * labelInset;
    }

    const std::string identifier;

    protected:
    std::string defaultAccessibilityLabel() const override {
        return title_;
    }

    void stateDidChange() override {
        picture_->setAlpha(isHighlighted() ? 0.5 : 1);
    }

    private:
    bool isInFan_;
    std::shared_ptr<ImageView> picture_;
    std::shared_ptr<Label> label_;
    std::string title_;
    std::shared_ptr<VisualEffectView> glass_;
    std::shared_ptr<ShapeView> button_;
    std::shared_ptr<ShapeView> arrow_;
};

StackView::StackView(DockStack stack, Handlers handlers)
    : stack_(std::move(stack)), handlers_(std::move(handlers)) {
    layer()->setName("DockStack");
}

void StackView::install() {
    const auto tap = std::make_shared<TapGestureRecognizer>();
    const auto self = std::static_pointer_cast<StackView>(shared_from_this());
    tap->addTarget(self, &StackView::close);
    tap->setShouldReceive([weak = std::weak_ptr(self)](const PointerEvent &event) {
        const auto view = weak.lock();
        const auto point = view ? view->convertPointFromSuperview(event.location) : std::nullopt;
        return point && view->hitTest(*point) == view;
    });
    addGestureRecognizer(tap);
}

void StackView::addEntries(size_t count, size_t left) {
    const auto add = [&](const DockStackItem &item) {
        const auto entry = std::make_shared<Entry>(item, isFan_);
        entry->install();
        entry->addAction(
            [weak = weak_from_this(), identifier = item.identifier](const auto &) {
                if (const auto self = std::static_pointer_cast<StackView>(weak.lock())) {
                    self->select(identifier);
                }
            },
            ControlEvent::TouchUpInside
        );
        entries_.push_back(entry);
        // In a fan the shadow of one is under the next.
        (isFan_ ? std::static_pointer_cast<View>(shared_from_this()) : grid_)->insertSubview(entry, 0);
    };
    for (size_t index = 0; index < count; ++index) {
        add(stack_.items[index]);
    }
    if (stack_.openTitle) {
        add({.title = stack_.openTitle(left)});
    }
}

void StackView::open(ScreenEdge edge, lightmorph::Point origin, double glassEnd, double size) {
    edge_ = edge;
    origin_ = origin;
    glassEnd_ = glassEnd;
    size_ = size;
    const size_t total = stack_.items.size();
    // How many of a fan fit over the Dock, one of them to open the rest.
    const double room = edge == ScreenEdge::Bottom ? glassEnd - fanTop : 0;
    const size_t places = size_t(std::max(0.0, std::floor(room / size)));
    isFan_ = edge == ScreenEdge::Bottom && places > 1 &&
             (stack_.style == DockStackStyle::Fan ||
              (stack_.style == DockStackStyle::Automatic && total < places));
    if (isFan_) {
        const size_t count = std::min(total, stack_.openTitle ? places - 1 : places);
        addEntries(count, total - count);
    } else {
        const auto content = std::make_shared<View>();
        const auto title = makeLabel(stack_.title);
        title->setFrame({0, 0, 0, 0});
        content->addSubview(title);
        grid_ = std::make_shared<ScrollView>();
        content->addSubview(grid_);
        panel_ = std::make_shared<Balloon>(panelArrow, panelRadius);
        panel_->install(content);
        addSubview(panel_);
        addEntries(total, 0);
    }
    part_.go(1, time_, isFan_ ? fanOpening : gridOpening);
    part_.slows = !isFan_;
    alpha_.go(1, time_, appearing);
    becomeFirstResponder();
    setNeedsAnimationUpdate();
}

void StackView::close() {
    if (closing_) {
        return;
    }
    closing_ = true;
    setUserInteractionEnabled(false);
    part_.go(isFan_ ? fanClosed : 0, time_, closing);
    alpha_.go(0, time_, isFan_ ? fanFading : closing);
    handlers_.closes();
    setNeedsAnimationUpdate();
}

void StackView::select(const std::string &identifier) {
    if (!closing_) {
        close();
        handlers_.selected(identifier);
    }
}

bool StackView::handleKeyEvent(const KeyEvent &event) {
    if (event.key == Key::Escape && event.pressed) {
        close();
        return true;
    }
    return View::handleKeyEvent(event);
}

bool StackView::advanceAnimations(double timestamp) {
    bool runs = View::advanceAnimations(timestamp);
    time_ = timestamp;
    runs |= part_.advance(timestamp);
    runs |= alpha_.advance(timestamp);
    layoutSubviews();
    if (closing_ && !part_.isRunning() && !alpha_.isRunning()) {
        const auto lifetime = shared_from_this();
        removeFromSuperview();
        return false;
    }
    return runs;
}

void StackView::layoutSubviews() {
    const bool still = traitCollection().accessibilityReduceMotion;
    const double part = still ? 1 : part_.at(time_);
    View::performWithoutAnimation([&] {
        if (isFan_) {
            layoutFan(part, alpha_.at(time_));
        } else if (panel_) {
            layoutGrid(part, alpha_.at(time_));
        }
    });
}

// Along a circle that goes up from the Dock and bends away to the end.
void StackView::layoutFan(double part, double alpha) {
    const double radius = fanRadius * size_;
    for (size_t index = 0; index < entries_.size(); ++index) {
        const auto &entry = entries_[index];
        const double rise = (fanStart + index) * size_;
        const double angle = std::asin(std::min(1.0, rise / radius));
        const lightmorph::Point end{origin_.x + radius * (1 - std::cos(angle)), origin_.y - rise};
        const double width = size_ + fanLabelGap + entry->labelWidth();
        // It turns about its picture, which is at its end.
        entry->layer()->setAnchorPoint({1 - size_ / 2 / width, 0.5});
        entry->setBounds({0, 0, width, size_});
        entry->setCenter({std::lerp(origin_.x, end.x, part), std::lerp(origin_.y, end.y, part)});
        entry->setTransform(lightmorph::Transform3D::rotation(angle * part, 0, 0, 1));
        entry->setAlpha(alpha);
        entry->place(size_, std::max(0.01, part));
    }
}

void StackView::layoutGrid(double part, double alpha) {
    const auto size = bounds().size;
    const size_t count = std::max<size_t>(1, entries_.size());
    const double reserved = panelGap + panelArrow.length;
    const bool isBelow = edge_ == ScreenEdge::Bottom;
    const double wide = isBelow ? size.width - 2 * panelMargin
                                : size.width -
                                      std::abs(glassEnd_ - (edge_ == ScreenEdge::Left ? 0 : size.width)) -
                                      reserved - panelMargin;
    const double tall = (isBelow ? glassEnd_ - reserved : size.height) - 2 * panelMargin;
    const size_t most = size_t(std::max(1.0, std::floor((wide - 2 * panelSide) / cellSide)));
    const size_t columns =
        std::clamp<size_t>(size_t(std::ceil(std::sqrt(count * 2.0))), 1, std::min(most, count));
    const size_t rows = (count + columns - 1) / columns;
    const double width = columns * cellSide + 2 * panelSide;
    const double content = rows * cellSide;
    const double height =
        panelTop + panelBottom + std::min(content, std::max(cellSide, tall - panelTop - panelBottom));
    const auto within = [](double value, double length, double whole) {
        return std::round(
            std::clamp(value, panelMargin, std::max(panelMargin, whole - panelMargin - length))
        );
    };
    lightmorph::Rect frame{
        within(origin_.x - width / 2, width, size.width),
        within(origin_.y - height / 2, height, size.height),
        width,
        height
    };
    lightmorph::Point tip{origin_.x, glassEnd_ - panelGap};
    if (isBelow) {
        frame.origin.y = glassEnd_ - reserved - height;
    } else {
        const bool isLeft = edge_ == ScreenEdge::Left;
        tip = {glassEnd_ + (isLeft ? panelGap : -panelGap), origin_.y};
        frame.origin.x = isLeft ? glassEnd_ + reserved : glassEnd_ - reserved - width;
    }
    const double scale = std::lerp(gridSmallest, 1.0, part);
    // It grows from the end of its arrow.
    panel_->setBounds({0, 0, width, height});
    panel_->setCenter(
        {tip.x + (frame.origin.x + width / 2 - tip.x) * scale,
         tip.y + (frame.origin.y + height / 2 - tip.y) * scale}
    );
    panel_->setTransform(lightmorph::Transform3D::scale(scale, scale));
    panel_->setAlpha(alpha);
    panel_->pointTo(edge_, lightmorph::Point{tip.x - frame.origin.x, tip.y - frame.origin.y});
    const auto title = grid_->superview()->subviews().front();
    const auto text = title->sizeThatFits({width, panelTop});
    title->setFrame(
        {panelSide, std::round(panelTitle - text.height / 2), width - 2 * panelSide, text.height}
    );
    grid_->setFrame({panelSide, panelTop, columns * cellSide, height - panelTop - panelBottom});
    std::static_pointer_cast<ScrollView>(grid_)->setContentSize({columns * cellSide, content});
    for (size_t index = 0; index < entries_.size(); ++index) {
        entries_[index]->setFrame(
            {(index % columns) * cellSide, (index / columns) * cellSide, cellSide, cellSide}
        );
        entries_[index]->place(cellPicture, 1);
    }
}
} // namespace morphglass::detail::dock
