//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/TableView/Internal/IndexView.h"
#include "Morphglass/Feedback/SelectionFeedbackGenerator/SelectionFeedbackGenerator.h"
#include "Morphglass/Gestures/GestureRecognizer.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail::tableView {
namespace {
constexpr double titleSize = 11;
constexpr double lineHeight = 14;
constexpr double width = 15;
} // namespace

void IndexView::setTitles(std::vector<std::string> titles) {
    if (titles_ == titles) {
        return;
    }
    titles_ = std::move(titles);
    for (const auto &label : labels_) {
        label->removeFromSuperview();
    }
    labels_.clear();
    for (const auto &title : titles_) {
        auto label = std::make_shared<Label>();
        label->setText(title);
        label->setFont(Font::systemFont(titleSize, FontWeight::Semibold));
        label->setTextAlignment(TextAlignment::Center);
        label->setTextColor(color_.value_or(Color::tintColor()));
        addSubview(label);
        labels_.push_back(std::move(label));
    }
    setNeedsLayout();
}

void IndexView::setColor(std::optional<Color> color) {
    color_ = std::move(color);
    for (const auto &label : labels_) {
        label->setTextColor(color_.value_or(Color::tintColor()));
    }
}

lightmorph::Size IndexView::sizeThatFits(lightmorph::Size size) const {
    return {width, std::min(size.height, lineHeight * titles_.size())};
}

bool IndexView::gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) {
    return gestureRecognizer.view().get() == this && Control::gestureRecognizerShouldBegin(gestureRecognizer);
}

void IndexView::layoutSubviews() {
    Control::layoutSubviews();
    // In a table too short for every title, the index keeps the first, the last and as many between them as
    // fit, evenly.
    const auto size = bounds().size;
    const size_t fitting = std::max<size_t>(2, size_t(size.height / (lineHeight - 1)));
    const size_t step = labels_.size() > fitting ? (labels_.size() + fitting - 2) / (fitting - 1) : 1;
    size_t shown = 0;
    for (size_t index = 0; index < labels_.size(); ++index) {
        const bool visible = index % step == 0 || index + 1 == labels_.size();
        labels_[index]->setHidden(!visible);
        shown += visible;
    }
    const double line = shown ? size.height / shown : 0;
    double y = 0;
    for (const auto &label : labels_) {
        if (!label->isHidden()) {
            label->setFrame({0, y, size.width, line});
            y += line;
        }
    }
}

bool IndexView::beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    if (titles_.empty() || !Control::beginTracking(touch, event)) {
        return false;
    }
    feedback_ = SelectionFeedbackGenerator::create(std::static_pointer_cast<View>(shared_from_this()));
    chosen_.reset();
    choose(touch);
    return true;
}

bool IndexView::continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    choose(touch);
    return Control::continueTracking(touch, event);
}

void IndexView::endTracking(const std::shared_ptr<Touch> &touch, const Event &event) {
    // A quick slide may end before any of it was delivered.
    if (touch) {
        choose(touch);
    }
    Control::endTracking(touch, event);
}

void IndexView::choose(const std::shared_ptr<Touch> &touch) {
    const auto location = touch->locationInView(std::static_pointer_cast<View>(shared_from_this()));
    if (!location || bounds().size.height <= 0) {
        return;
    }
    const double fraction = std::clamp(location->y / bounds().size.height, 0.0, 1.0);
    const size_t index = std::min(titles_.size() - 1, size_t(fraction * titles_.size()));
    if (chosen_ == index) {
        return;
    }
    if (chosen_) {
        feedback_->selectionChanged();
    }
    chosen_ = index;
    if (handler_) {
        handler_(index);
    }
}
} // namespace morphglass::detail::tableView
