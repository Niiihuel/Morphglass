//
//  Created by ktiays on 2026/11/13.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/Stepper/Internal/StepperHorizontalVisualElement.h"
#include "Source/Menus/ContextMenu/Internal/SelectionView.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Images/ImageConfiguration.h"
#include "Morphglass/Views/Stepper/Stepper.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace morphglass::detail {
namespace {

constexpr double capsuleCornerRadius = 16.0;
constexpr double customBackgroundCornerRadius = 8.0;

constexpr double defaultDividerWidth = 1.0;

constexpr double dividerPillInsetY = 4.0;
constexpr double dividerPillCornerRadius = 0.5;

constexpr double defaultStepperSymbolPointSize = 15.0;

constexpr double mostlyInsideOutset = 70.0;

constexpr double tierOneRepeatDelay = 0.5;
constexpr double tierTwoRepeatDelay = 0.1;
constexpr double tierThreeRepeatDelay = 0.05;

// Used when custom images are active.
constexpr double disabledElementAlpha = 0.5;

// What a held half loses, in both modes.
constexpr float highlightAmount = -0.08f;

uint64_t normalizedStateKey(ControlState state) {
    auto value = static_cast<uint64_t>(state);
    constexpr auto highlightedBit = static_cast<uint64_t>(ControlState::Highlighted);
    constexpr auto disabledBit = static_cast<uint64_t>(ControlState::Disabled);
    if ((value & highlightedBit) != 0 && (value & disabledBit) != 0) {
        value &= ~disabledBit;
    }
    return value;
}

Color capsuleFillColor() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        if (traits.accessibilityContrast == AccessibilityContrast::High) {
            return dark ? Color(235 / 255.0f, 235 / 255.0f, 245 / 255.0f, 0.2f)
                        : Color(60 / 255.0f, 60 / 255.0f, 67 / 255.0f, 0.4f);
        }
        if (dark) {
            return Color(118.0f / 255.0f, 118.0f / 255.0f, 128.0f / 255.0f, 0.15f);
        }
        return Color(118.0f / 255.0f, 118.0f / 255.0f, 128.0f / 255.0f, 0.12f);
    });
    return color;
}

} // namespace

StepperButton::StepperButton() : Button(ButtonType::Custom) {
    setUserInteractionEnabled(false);
}

void StepperButton::setLeft(bool left) {
    if (left_ == left) {
        return;
    }
    left_ = left;
    invalidateContent();
}

lightmorph::Rect StepperButton::imageRectForContentRect(lightmorph::Rect contentRect) const {
    contentRect.origin.x += left_ ? 1.0 : 0.5;
    contentRect.size.width = std::max(0.0, contentRect.size.width - 1.5);
    const auto image = currentImage();
    if (!image) {
        return {};
    }
    const auto imageSize = image->size();
    const double scale = std::max(1.0, traitCollection().displayScale);
    const auto roundToScale = [scale](double coordinate) { return std::round(coordinate * scale) / scale; };
    return {
        roundToScale(contentRect.origin.x + (contentRect.size.width - imageSize.width) * 0.5),
        roundToScale(contentRect.origin.y + (contentRect.size.height - imageSize.height) * 0.5),
        imageSize.width,
        imageSize.height
    };
}

std::shared_ptr<StepperHorizontalVisualElement> StepperHorizontalVisualElement::create() {
    auto element = std::make_shared<StepperHorizontalVisualElement>();
    const auto size = initialSize();
    element->setFrame({0.0, 0.0, size.width, size.height});
    element->commonStepperInit();
    return element;
}

StepperHorizontalVisualElement::StepperHorizontalVisualElement() {
    layer()->setName("StepperVisualElement");
}

StepperHorizontalVisualElement::~StepperHorizontalVisualElement() {
    stopTimer();
}

void StepperHorizontalVisualElement::commonStepperInit() {
    layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);

    capsule_ = std::make_shared<View>();
    capsule_->setUserInteractionEnabled(false);
    capsule_->setClipsToBounds(true);
    capsule_->layer()->setName("StepperCapsule");
    capsule_->layer()->setCornerRadius(capsuleCornerRadius);
    capsule_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    capsule_->setBackgroundColor(capsuleFillColor());
    addSubview(capsule_);
    highlight_ = std::make_shared<contextMenu::SelectionView>(highlightAmount, highlightAmount);
    highlight_->layer()->setName("StepperHighlight");
    capsule_->addSubview(highlight_);

    leftBackground_ = std::make_shared<ImageView>();
    leftBackground_->layer()->setName("StepperLeftBackground");
    leftBackground_->setContentGravity(lightmorph::ContentGravity::Resize);
    addSubview(leftBackground_);

    rightBackground_ = std::make_shared<ImageView>();
    rightBackground_->layer()->setName("StepperRightBackground");
    rightBackground_->setContentGravity(lightmorph::ContentGravity::Resize);
    addSubview(rightBackground_);

    middleView_ = std::make_shared<ImageView>();
    middleView_->layer()->setName("StepperDivider");
    middleView_->setContentGravity(lightmorph::ContentGravity::Resize);
    dividerPillView_ = std::make_shared<View>();
    dividerPillView_->setUserInteractionEnabled(false);
    dividerPillView_->layer()->setName("StepperDividerPill");
    dividerPillView_->layer()->setCornerRadius(dividerPillCornerRadius);
    dividerPillView_->layer()->setCornerCurve(lightmorph::CornerCurve::Circular);
    dividerPillView_->setBackgroundColor(Color::tertiaryLabel());
    middleView_->addSubview(dividerPillView_);
    addSubview(middleView_);

    minusButton_ = std::make_shared<StepperButton>();
    minusButton_->layer()->setName("StepperDecrementButton");
    minusButton_->setAccessibilityElementsHidden(true);
    addSubview(minusButton_);

    plusButton_ = std::make_shared<StepperButton>();
    plusButton_->layer()->setName("StepperIncrementButton");
    plusButton_->setAccessibilityElementsHidden(true);
    addSubview(plusButton_);

    setIncrementImage(nullptr, ControlState::Normal);
    setDecrementImage(nullptr, ControlState::Normal);
    updateButtonEnabled();
    updateElementAlphaAndCornerRadius();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

void StepperHorizontalVisualElement::setValue(double value) {
    if (value_ == value) {
        return;
    }
    value_ = value;
    updateButtonEnabled();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

void StepperHorizontalVisualElement::setMinimumValue(double minimumValue) {
    if (minimumValue_ == minimumValue) {
        return;
    }
    minimumValue_ = minimumValue;
    updateButtonEnabled();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

void StepperHorizontalVisualElement::setMaximumValue(double maximumValue) {
    if (maximumValue_ == maximumValue) {
        return;
    }
    maximumValue_ = maximumValue;
    updateButtonEnabled();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

void StepperHorizontalVisualElement::setStepValue(double stepValue) {
    if (stepValue == stepValue_) {
        return;
    }
    if (!(stepValue > 0.0)) {
        throw std::invalid_argument("Stepper step value must be positive");
    }
    stepValue_ = stepValue;
}

void StepperHorizontalVisualElement::setAutorepeat(bool autorepeat) {
    if (autorepeat_ == autorepeat) {
        return;
    }
    autorepeat_ = autorepeat;
    if (!autorepeat_) {
        stopTimer();
    }
}

void StepperHorizontalVisualElement::setWraps(bool wraps) {
    if (wraps_ == wraps) {
        return;
    }
    wraps_ = wraps;
    updateButtonEnabled();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

void StepperHorizontalVisualElement::setEnabled(bool enabled) {
    enabled_ = enabled;
    if (!enabled) {
        stopTimer();
        if (plusButton_ && plusButton_->isHighlighted()) {
            plusButton_->setHighlighted(false);
        }
        if (minusButton_ && minusButton_->isHighlighted()) {
            minusButton_->setHighlighted(false);
        }
    }
    updateButtonEnabled();
    updateElementAlphaAndCornerRadius();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

void StepperHorizontalVisualElement::setBackgroundImage(
    std::shared_ptr<const Image> image, ControlState state
) {
    const auto key = normalizedStateKey(state);
    if (image) {
        backgroundImages_[key] = std::move(image);
    } else {
        backgroundImages_.erase(key);
    }
    updateElementAlphaAndCornerRadius();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
    setNeedsLayout();
}

std::shared_ptr<const Image> StepperHorizontalVisualElement::backgroundImage(ControlState state) const {
    const auto key = normalizedStateKey(state);
    if (const auto it = backgroundImages_.find(key); it != backgroundImages_.end()) {
        return it->second;
    }
    if (key != 0) {
        if (const auto normal = backgroundImages_.find(0); normal != backgroundImages_.end()) {
            return normal->second;
        }
    }
    return nullptr;
}

void StepperHorizontalVisualElement::setDividerImage(
    std::shared_ptr<const Image> image, ControlState leftState, ControlState rightState
) {
    const DividerKey key{normalizedStateKey(leftState), normalizedStateKey(rightState)};
    if (image) {
        dividerImages_[key] = std::move(image);
    } else {
        dividerImages_.erase(key);
    }
    updateElementAlphaAndCornerRadius();
    updateDividerImageForButtonState();
    setNeedsLayout();
}

std::shared_ptr<const Image>
StepperHorizontalVisualElement::dividerImage(ControlState leftState, ControlState rightState) const {
    const DividerKey key{normalizedStateKey(leftState), normalizedStateKey(rightState)};
    if (const auto it = dividerImages_.find(key); it != dividerImages_.end()) {
        return it->second;
    }
    if (key != DividerKey{0, 0}) {
        if (const auto normal = dividerImages_.find({0, 0}); normal != dividerImages_.end()) {
            return normal->second;
        }
    }
    return nullptr;
}

// Default stepper glyph styling: 17.0 pt Semibold system symbol tinted with Color::label when enabled
// and Color::tertiaryLabel when disabled.
void StepperHorizontalVisualElement::applyDefaultSymbolImages(StepperButton &button, const char *symbolName) {
    button.setTintColor(std::nullopt);
    const auto config =
        ImageSymbolConfiguration::withPointSize(defaultStepperSymbolPointSize, ImageSymbolWeight::Semibold);
    const auto base = Image::systemNamed(symbolName, config);
    if (base) {
        button.setImage(base->withTintColor(Color::label()), ControlState::Normal);
        button.setImage(base->withTintColor(Color::tertiaryLabel()), ControlState::Disabled);
    } else {
        button.setImage(nullptr, ControlState::Normal);
        button.setImage(nullptr, ControlState::Disabled);
    }
}

void StepperHorizontalVisualElement::setIncrementImage(
    std::shared_ptr<const Image> image, ControlState state
) {
    const auto key = normalizedStateKey(state);
    if (image) {
        const bool wasDefault = customIncrementImages_.empty();
        customIncrementImages_[key] = image;
        plusButton_->setTintColor(std::nullopt);
        if (wasDefault && key != normalizedStateKey(ControlState::Disabled)) {
            plusButton_->setImage(nullptr, ControlState::Disabled);
        }
        plusButton_->setImage(std::move(image), state);
    } else {
        customIncrementImages_.erase(key);
        if (customIncrementImages_.empty()) {
            applyDefaultSymbolImages(*plusButton_, "plus");
        } else {
            plusButton_->setImage(nullptr, state);
        }
    }
    updateElementAlphaAndCornerRadius();
}

std::shared_ptr<const Image> StepperHorizontalVisualElement::incrementImage(ControlState state) const {
    return plusButton_ ? plusButton_->imageForState(state) : nullptr;
}

void StepperHorizontalVisualElement::setDecrementImage(
    std::shared_ptr<const Image> image, ControlState state
) {
    const auto key = normalizedStateKey(state);
    if (image) {
        const bool wasDefault = customDecrementImages_.empty();
        customDecrementImages_[key] = image;
        minusButton_->setTintColor(std::nullopt);
        if (wasDefault && key != normalizedStateKey(ControlState::Disabled)) {
            minusButton_->setImage(nullptr, ControlState::Disabled);
        }
        minusButton_->setImage(std::move(image), state);
    } else {
        customDecrementImages_.erase(key);
        if (customDecrementImages_.empty()) {
            applyDefaultSymbolImages(*minusButton_, "minus");
        } else {
            minusButton_->setImage(nullptr, state);
        }
    }
    updateElementAlphaAndCornerRadius();
}

std::shared_ptr<const Image> StepperHorizontalVisualElement::decrementImage(ControlState state) const {
    return minusButton_ ? minusButton_->imageForState(state) : nullptr;
}

lightmorph::Size StepperHorizontalVisualElement::sizeThatFitsForControl(lightmorph::Size) const {
    return initialSize();
}

bool StepperHorizontalVisualElement::pointMostlyInside(lightmorph::Point point, const Event *) const {
    const auto area = bounds();
    const double minX = area.origin.x - mostlyInsideOutset;
    const double minY = area.origin.y - mostlyInsideOutset;
    const double maxX = area.origin.x + area.size.width + mostlyInsideOutset;
    const double maxY = area.origin.y + area.size.height + mostlyInsideOutset;
    if (point.x >= minX && point.x < maxX && point.y >= minY && point.y < maxY) {
        return true;
    }
    return pointInside(point);
}

std::shared_ptr<View> StepperHorizontalVisualElement::hitTest(lightmorph::Point point) {
    if (View::hitTest(point)) {
        return shared_from_this();
    }
    return nullptr;
}

void StepperHorizontalVisualElement::updateButtonEnabled() {
    if (!plusButton_ || !minusButton_) {
        return;
    }
    const bool plusEnabled = enabled_ && (wraps_ || value_ < maximumValue_);
    if (!plusEnabled && plusButton_->isHighlighted()) {
        plusButton_->setHighlighted(false);
    }
    plusButton_->setEnabled(plusEnabled);

    const bool minusEnabled = enabled_ && (wraps_ || value_ > minimumValue_);
    if (!minusEnabled && minusButton_->isHighlighted()) {
        minusButton_->setHighlighted(false);
    }
    minusButton_->setEnabled(minusEnabled);

    if (!plusButton_->isHighlighted() && !minusButton_->isHighlighted()) {
        stopTimer();
    }
}

double StepperHorizontalVisualElement::dividerWidth() const {
    if (const auto customNormal = dividerImage(ControlState::Normal, ControlState::Normal)) {
        return customNormal->size().width;
    }
    return defaultDividerWidth;
}

const std::shared_ptr<StepperButton> &StepperHorizontalVisualElement::leftOrderedButton() const {
    return shouldReverseLayoutDirection() ? plusButton_ : minusButton_;
}

const std::shared_ptr<StepperButton> &StepperHorizontalVisualElement::rightOrderedButton() const {
    return shouldReverseLayoutDirection() ? minusButton_ : plusButton_;
}

std::shared_ptr<StepperButton> StepperHorizontalVisualElement::buttonAtPoint(lightmorph::Point point) const {
    if (!pointMostlyInside(point, nullptr)) {
        return nullptr;
    }
    const auto area = bounds();
    const double midpointX = area.origin.x + area.size.width * 0.5;
    return point.x < midpointX ? leftOrderedButton() : rightOrderedButton();
}

ControlState StepperHorizontalVisualElement::segmentStateForButton(const StepperButton &button) const {
    if (!enabled_ || !button.isEnabled()) {
        return ControlState::Disabled;
    }
    if (button.isHighlighted()) {
        return ControlState::Highlighted;
    }
    return ControlState::Normal;
}

void StepperHorizontalVisualElement::updateElementAlphaAndCornerRadius() {
    // The images are clipped, and the capsule clips itself.
    setClipsToBounds(hasCustomBackgroundImages());
    layer()->setCornerRadius(hasCustomBackgroundImages() ? customBackgroundCornerRadius : 0);
    if (enabled_) {
        setAlpha(1.0);
    } else if (hasCustomImages()) {
        setAlpha(disabledElementAlpha);
    } else {
        setAlpha(1.0);
    }
}

void StepperHorizontalVisualElement::updateBackgroundForButtonState() {
    if (!leftBackground_ || !rightBackground_ || !plusButton_ || !minusButton_) {
        return;
    }
    const auto &leftButton = leftOrderedButton();
    const auto &rightButton = rightOrderedButton();

    const bool custom = hasCustomBackgroundImages();
    capsule_->setHidden(custom);
    leftBackground_->setImage(custom ? backgroundImage(segmentStateForButton(*leftButton)) : nullptr);
    rightBackground_->setImage(custom ? backgroundImage(segmentStateForButton(*rightButton)) : nullptr);

    const bool left = segmentStateForButton(*leftButton) == ControlState::Highlighted;
    const bool right = segmentStateForButton(*rightButton) == ControlState::Highlighted;
    // A held half shows it at once, and stops at once.
    View::performWithoutAnimation([&] {
        const auto size = capsule_->bounds().size;
        const double middle = onPixel(initialSize().width / 2) - onPixel(defaultDividerWidth / 2);
        highlight_->setFrame(
            left ? lightmorph::Rect{0, 0, middle, size.height}
                 : lightmorph::Rect{middle, 0, std::max(0.0, size.width - middle), size.height}
        );
        highlight_->setAlpha(left || right ? 1 : 0);
    });
}

void StepperHorizontalVisualElement::updateDividerImageForButtonState() {
    if (!middleView_ || !dividerPillView_ || !plusButton_ || !minusButton_) {
        return;
    }
    const auto leftState = segmentStateForButton(*leftOrderedButton());
    const auto rightState = segmentStateForButton(*rightOrderedButton());
    if (const auto customDivider = dividerImage(leftState, rightState)) {
        middleView_->setBackgroundColor(Color::clear());
        dividerPillView_->setHidden(true);
        middleView_->setImage(customDivider);
    } else {
        middleView_->setImage(nullptr);
        middleView_->setBackgroundColor(Color::clear());
        dividerPillView_->setHidden(false);
    }
}

void StepperHorizontalVisualElement::layoutSubviews() {
    const auto size = sizeThatFitsForControl(bounds().size);
    const double w = size.width;
    const double h = size.height;
    const double divW = dividerWidth();
    const double leftW = (w - divW) * 0.5;
    const double rightX = leftW + divW;
    const double rightW = w - leftW - divW;

    // Its ends are half a divider inside, and all is on whole pixels.
    const double start = onPixel(defaultDividerWidth / 2);
    capsule_->setFrame({start, 0, onPixel(w - defaultDividerWidth / 2) - start, h});
    leftBackground_->setFrame({0.0, 0.0, leftW, h});
    middleView_->setFrame({onPixel(leftW), 0.0, divW, h});
    dividerPillView_->setFrame({0.0, dividerPillInsetY, divW, std::max(0.0, h - 2.0 * dividerPillInsetY)});
    rightBackground_->setFrame({rightX, 0.0, rightW, h});

    const auto &leftButton = leftOrderedButton();
    const auto &rightButton = rightOrderedButton();
    leftButton->setLeft(true);
    rightButton->setLeft(false);
    leftButton->setFrame({0.0, 0.0, leftW, h});
    rightButton->setFrame({rightX, 0.0, rightW, h});

    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

double StepperHorizontalVisualElement::onPixel(double position) const {
    const double scale = std::max(1.0, traitCollection().displayScale);
    return std::round(position * scale) / scale;
}

void StepperHorizontalVisualElement::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.layoutDirection != traitCollection().layoutDirection ||
        previous.displayScale != traitCollection().displayScale ||
        previous.hasDifferentColorAppearance(traitCollection())) {
        setNeedsLayout();
    }
}

bool StepperHorizontalVisualElement::beginTracking(const std::shared_ptr<Touch> &touch, const Event &) {
    const auto lifetime = shared_from_this();
    stopTimer();
    repeatCount_ = 0;
    didStepDuringTracking_ = false;

    const auto point = touch->locationInView(lifetime);
    if (!point) {
        return false;
    }
    const auto targetButton = buttonAtPoint(*point);
    plusButton_->setHighlighted(targetButton == plusButton_ && plusButton_->isEnabled());
    minusButton_->setHighlighted(targetButton == minusButton_ && minusButton_->isEnabled());
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();

    if (autorepeat_ && targetButton && targetButton->isEnabled()) {
        startTimer();
    }
    return true;
}

bool StepperHorizontalVisualElement::continueTracking(const std::shared_ptr<Touch> &touch, const Event &) {
    const auto lifetime = shared_from_this();
    const auto point = touch->locationInView(lifetime);
    const auto targetButton = point ? buttonAtPoint(*point) : nullptr;
    const bool plusActive = targetButton == plusButton_ && plusButton_->isEnabled();
    const bool minusActive = targetButton == minusButton_ && minusButton_->isEnabled();
    const bool changed =
        (plusButton_->isHighlighted() != plusActive) || (minusButton_->isHighlighted() != minusActive);

    if (changed) {
        plusButton_->setHighlighted(plusActive);
        minusButton_->setHighlighted(minusActive);
        updateBackgroundForButtonState();
        updateDividerImageForButtonState();
        stopTimer();
        if (autorepeat_ && (plusActive || minusActive)) {
            startTimer();
        }
    }
    return true;
}

void StepperHorizontalVisualElement::endTracking(const std::shared_ptr<Touch> &touch, const Event &) {
    const auto lifetime = shared_from_this();
    stopTimer();

    const auto point = touch->locationInView(lifetime);
    const auto targetButton = point ? buttonAtPoint(*point) : nullptr;
    if (repeatCount_ == 0 && targetButton && targetButton->isEnabled()) {
        applyStep(targetButton == plusButton_);
    }

    const bool shouldEmitDeferredChange = !continuous_ && didStepDuringTracking_;
    didStepDuringTracking_ = false;
    repeatCount_ = 0;

    plusButton_->setHighlighted(false);
    minusButton_->setHighlighted(false);
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();

    if (shouldEmitDeferredChange) {
        if (const auto stepper = stepperControl_.lock()) {
            stepper->visualElementSendValueChangedEvent(*this);
        }
    }
}

void StepperHorizontalVisualElement::cancelTracking(const Event *) {
    const auto lifetime = shared_from_this();
    stopTimer();
    didStepDuringTracking_ = false;
    repeatCount_ = 0;

    if (plusButton_) {
        plusButton_->setHighlighted(false);
    }
    if (minusButton_) {
        minusButton_->setHighlighted(false);
    }
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();
}

void StepperHorizontalVisualElement::startTimer() {
    stopTimer();
    repeatCount_ = 0;
    scheduleTimer(tierOneRepeatDelay);
}

void StepperHorizontalVisualElement::scheduleTimer(double delay) {
    const auto dispatcher = EventDispatcher::eventDispatcherForView(*this);
    if (!dispatcher) {
        return;
    }
    const std::weak_ptr<StepperHorizontalVisualElement> weakSelf =
        std::static_pointer_cast<StepperHorizontalVisualElement>(shared_from_this());
    auto timer = Timer::create(delay, false, [weakSelf](Timer &) {
        if (const auto self = weakSelf.lock()) {
            self->updateCount();
        }
    });
    repeatTimer_ = timer;
    dispatcher->addTimer(timer);
}

void StepperHorizontalVisualElement::stopTimer() {
    if (!repeatTimer_) {
        return;
    }
    const auto timer = std::move(repeatTimer_);
    timer->invalidate();
}

void StepperHorizontalVisualElement::updateCount() {
    const auto lifetime = shared_from_this();
    repeatTimer_.reset();

    if (!enabled_) {
        return;
    }
    const bool incrementing = plusButton_ && plusButton_->isHighlighted() && plusButton_->isEnabled();
    const bool decrementing = minusButton_ && minusButton_->isHighlighted() && minusButton_->isEnabled();
    if (!incrementing && !decrementing) {
        return;
    }

    const int previousCount = repeatCount_;
    repeatCount_ = previousCount + 1;
    applyStep(incrementing);

    const bool stillActive = enabled_ && autorepeat_ &&
                             ((plusButton_ && plusButton_->isHighlighted() && plusButton_->isEnabled()) ||
                              (minusButton_ && minusButton_->isHighlighted() && minusButton_->isEnabled()));
    if (!stillActive) {
        return;
    }

    double nextDelay = tierThreeRepeatDelay;
    if (previousCount <= 3) {
        nextDelay = tierOneRepeatDelay;
    } else if (previousCount <= 18) {
        nextDelay = tierTwoRepeatDelay;
    }
    scheduleTimer(nextDelay);
}

void StepperHorizontalVisualElement::applyStep(bool incrementing) {
    double next = value_ + (incrementing ? stepValue_ : -stepValue_);
    if (wraps_) {
        if (next > maximumValue_) {
            next = minimumValue_;
        } else if (next < minimumValue_) {
            next = maximumValue_;
        }
    } else {
        next = std::clamp(next, minimumValue_, maximumValue_);
    }

    if (next == value_) {
        return;
    }
    value_ = next;
    didStepDuringTracking_ = true;
    updateButtonEnabled();
    updateBackgroundForButtonState();
    updateDividerImageForButtonState();

    if (const auto stepper = stepperControl_.lock()) {
        stepper->visualElementDidSetValue(*this);
        if (continuous_) {
            stepper->visualElementSendValueChangedEvent(*this);
        }
    }
}

void StepperHorizontalVisualElement::didMoveFromWindow(
    const std::shared_ptr<View> &fromWindow, const std::shared_ptr<View> &toWindow
) {
    View::didMoveFromWindow(fromWindow, toWindow);
    if (!toWindow) {
        stopTimer();
    }
}

} // namespace morphglass::detail
