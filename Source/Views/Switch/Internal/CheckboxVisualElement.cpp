//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/Switch/Internal/CheckboxVisualElement.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail {
namespace {
// The proportions of the box of macOS, 14 points beside text of 13. From memory: not measured.
constexpr double sidePerPointSize = 14.0 / 13;
constexpr double cornerPerSide = 0.26;
constexpr double linePerSide = 0.13;
constexpr double titleGap = 7;
constexpr double markDuration = 0.22;

const std::vector<double> check{0.27, 0.53, 0.43, 0.69, 0.74, 0.33};
const std::vector<double> dash{0.28, 0.5, 0.5, 0.5, 0.72, 0.5};

Shape markShape(const std::vector<double> &points) {
    return Shape::custom(
        "checkbox.mark",
        [](lightmorph::Rect rect, const std::vector<double> &points) {
            lightmorph::Path path;
            for (size_t index = 0; index + 1 < points.size(); index += 2) {
                const lightmorph::path::Vec2 point{
                    rect.origin.x + points[index] * rect.size.width,
                    rect.origin.y + points[index + 1] * rect.size.height
                };
                if (index == 0) {
                    path.moveToPoint(point);
                } else {
                    path.addLineToPoint(point);
                }
            }
            return path;
        },
        points
    );
}

Color byStyle(Color light, Color dark) {
    return Color::dynamic([light, dark](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? dark : light;
    });
}
} // namespace

std::shared_ptr<CheckboxVisualElement> CheckboxVisualElement::create() {
    auto view = std::make_shared<CheckboxVisualElement>();
    view->setUserInteractionEnabled(false);
    view->box_ = ShapeView::create(Shape::rectangle());
    view->mark_ = ShapeView::create(markShape(check), std::nullopt);
    view->mark_->setStroke(Color::white());
    view->mark_->setTrim(0, 0);
    view->press_ = ShapeView::create(
        Shape::rectangle(),
        byStyle(Color::black().withAlphaComponent(0.12), Color::white().withAlphaComponent(0.18))
    );
    view->press_->setAlpha(0);
    view->title_ = std::make_shared<Label>();
    view->title_->setNumberOfLines(0);
    view->addSubview(view->box_);
    view->addSubview(view->mark_);
    view->addSubview(view->press_);
    view->addSubview(view->title_);
    view->updateColors();
    return view;
}

double CheckboxVisualElement::side() const {
    return std::round(title_->font().pointSize() * sidePerPointSize);
}

void CheckboxVisualElement::updateColors() {
    if (shown_ != Mark::None) {
        box_->setFill(onTintColor_.value_or(Color::tintColor()));
        box_->setStroke(
            byStyle(Color::black().withAlphaComponent(0.06), Color::white().withAlphaComponent(0.1))
        );
    } else {
        box_->setFill(byStyle(Color::white(), Color::white().withAlphaComponent(0.1)));
        box_->setStroke(
            byStyle(Color::black().withAlphaComponent(0.22), Color::white().withAlphaComponent(0.24))
        );
    }
}

void CheckboxVisualElement::setOnTintColor(std::optional<Color> color) {
    onTintColor_ = std::move(color);
    updateColors();
}

void CheckboxVisualElement::setMark(Mark mark, bool animated) {
    if (mark == shown_) {
        return;
    }
    const auto previous = std::exchange(shown_, mark);
    const auto &points = mark == Mark::Dash ? dash : check;
    // From nothing it is drawn as a pen does; from another mark it turns into it.
    if (previous == Mark::None) {
        View::performWithoutAnimation([&] {
            mark_->setShape(markShape(points));
            mark_->setTrim(0, 0);
            mark_->setAlpha(1);
        });
    }
    const auto changes = [&] {
        updateColors();
        if (mark == Mark::None) {
            mark_->setAlpha(0);
        } else {
            mark_->setShape(markShape(points));
            mark_->setTrim(0, 1);
        }
    };
    if (animated) {
        View::animate(markDuration, 0, {AnimationCurve::EaseOut}, changes);
    } else {
        View::performWithoutAnimation(changes);
    }
}

void CheckboxVisualElement::setTitle(const std::string &title) {
    title_->setText(title);
    setNeedsLayout();
}

void CheckboxVisualElement::setPressed(bool pressed) {
    press_->setAlpha(pressed ? 1 : 0);
}

lightmorph::Size CheckboxVisualElement::sizeThatFits(lightmorph::Size availableSize) const {
    const double box = side();
    if (title_->text().empty()) {
        return {box, box};
    }
    const double room = availableSize.width > 0 ? std::max(1.0, availableSize.width - box - titleGap) : 0;
    const auto text = title_->sizeThatFits({room, 0});
    return {box + titleGap + text.width, std::max(box, text.height)};
}

lightmorph::Rect CheckboxVisualElement::boxFrame() const {
    const double box = side();
    const auto size = bounds().size;
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    // On the first line of the title, or in the middle.
    const double line = title_->text().empty() ? size.height : title_->font().lineHeight();
    const double top =
        title_->text().empty() ? 0 : std::max(0.0, (size.height - title_->bounds().size.height) / 2);
    return {rtl ? size.width - box : 0, std::max(0.0, top + (line - box) / 2), box, box};
}

void CheckboxVisualElement::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    const double box = side();
    const double room = std::max(1.0, size.width - box - titleGap);
    const auto text = title_->sizeThatFits({room, 0});
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double width = std::min(room, text.width);
    title_->setFrame(
        {rtl ? size.width - box - titleGap - width : box + titleGap,
         (size.height - text.height) / 2,
         width,
         text.height}
    );
    const auto frame = boxFrame();
    const auto shape = Shape::roundedRectangle(box * cornerPerSide);
    for (const auto &view : {box_, press_}) {
        view->setFrame(frame);
        view->setShape(shape);
    }
    box_->setStrokeStyle({.lineWidth = 1, .isInside = true});
    mark_->setFrame(frame);
    mark_->setStrokeStyle(
        {.lineWidth = box * linePerSide,
         .lineCap = lightmorph::path::LineCap::Round,
         .lineJoin = lightmorph::path::LineJoin::Round}
    );
}
} // namespace morphglass::detail
