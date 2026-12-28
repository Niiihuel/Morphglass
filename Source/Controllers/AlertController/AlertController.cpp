//
//  Created by ktiays on 2026/11/11.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Views/Control/Internal/ArrowStep.h"
#include "Source/Application/Internal/GlobalState.h"
#include "Source/Colors/Internal/MaterialFill.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Controllers/Presentation/PresentationController.h"
#include "Morphglass/Controllers/Transition/AnimatedTransitioning.h"
#include "Morphglass/Controllers/Transition/TransitionContext.h"
#include "Morphglass/Controllers/Transition/TransitioningDelegate.h"
#include "Morphglass/Gestures/LongPressGestureRecognizer/LongPressGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace morphglass {
namespace detail::alert {
namespace {
// Measured from UIKit in iOS 26.
constexpr double alertWidth = 320;
// Of an action sheet that comes out of its source, and of one with the room of a tablet.
constexpr double anchoredWidth = 240;
constexpr double regularAnchoredWidth = 288;
constexpr double contentInsetTop = 8;
constexpr double contentInsetSide = 24;
constexpr double labelHorizontalInset = 30;
constexpr double sequenceInset = 16;
constexpr double actionContentMargin = 12;
constexpr double rowSpacing = 8;
constexpr double transitionDuration = 0.404;
// Between two actions of a television's, which make it wider when they are in a row.
constexpr double televisionRowSpacing = 24;
constexpr double televisionRowWidth = 586;

// An alert of the Mac is smaller. Measured from AppKit in macOS 27.
struct Metrics {
    double width = alertWidth;
    double labelInset = labelHorizontalInset;
    double cornerRadius = 34;
    double actionHeight = 48;
    double actionMargin = 24;
    double stackSpacing = 8;
    // From the top, and from one baseline to the next, on top of the line's height; and below the last one.
    double firstBaseline = 18;
    double nextBaseline = 8;
    double belowBaseline = 8;
    // The fields of a phone are the rows of one capsule, which is a point wider than the actions.
    double fieldInset = 15;
    double fieldHeight = 48;
    double sequenceInset = alert::sequenceInset;
    double rowSpacing = alert::rowSpacing;
    double aboveFields = 12;
    double belowFields = 4;
    bool mac = false;
    bool television = false;

    bool isPhone() const {
        return !mac && !television;
    }

    static Metrics of(const TraitCollection &traits) {
        if (isTelevision(traits)) {
            return {
                .width = 502,
                .labelInset = 47,
                .cornerRadius = 64,
                .actionHeight = television::rowHeight,
                .actionMargin = 0,
                .stackSpacing = 16,
                .firstBaseline = 38,
                .nextBaseline = 19,
                .belowBaseline = 13,
                .fieldInset = 90,
                .fieldHeight = 70,
                .sequenceInset = 31,
                .rowSpacing = televisionRowSpacing,
                .aboveFields = 81,
                .belowFields = 43,
                .television = true
            };
        }
        if (traits.userInterfaceIdiom != UserInterfaceIdiom::Mac) {
            return {};
        }
        return {
            .width = 260,
            .labelInset = 22,
            .cornerRadius = 26,
            .actionHeight = 28,
            .actionMargin = 12,
            .stackSpacing = 6,
            .firstBaseline = 17,
            .nextBaseline = 10,
            .belowBaseline = 3,
            .fieldInset = 28,
            .fieldHeight = 24,
            .aboveFields = alert::sequenceInset,
            .belowFields = 0,
            .mac = true
        };
    }
};

// The Mac's text is of 13 points where a phone's is of 17.
Font macFont(FontWeight weight, const TraitCollection &traits) {
    const double body = Font::preferredFont(FontTextStyle::Body, traits).pointSize();
    return Font::systemFont(std::round(body * 13 / 17), weight);
}

// A television's grows from nine tenths as well, and is opaque before it stops.
constexpr double televisionPresentation = 0.333;
constexpr double televisionDismissal = 0.25;
constexpr double televisionSmallScale = 0.9;

// Of the line between two fields, which is stronger than other separators.
VibrancyEffect fieldSeparatorEffect() {
    VibrantColorMatrixConfiguration light;
    light.colorMatrix.m15 = light.colorMatrix.m25 = light.colorMatrix.m35 = -0.25f;
    VibrantColorMatrixConfiguration dark;
    dark.colorMatrix.m15 = dark.colorMatrix.m25 = dark.colorMatrix.m35 = 0.15f;
    return VibrancyEffect::vibrantEffect(light, dark, 1);
}

// The Mac's grows from nine tenths, a little past its size, and shrinks back to them. Measured from AppKit
// and SwiftUI in macOS 27.
constexpr double macTransitionDuration = 0.25;
constexpr double macSmallScale = 0.9;
constexpr double macLargeScale = 1.024;
// When it is largest and when it stays at its size, in seconds.
constexpr double macGrown = 0.16;
constexpr double macSettled = 0.23;

double macScale(double time) {
    if (time < macGrown) {
        return std::lerp(macSmallScale, macLargeScale, time * time / (macGrown * macGrown));
    }
    return std::lerp(macLargeScale, 1, std::min((time - macGrown) / (macSettled - macGrown), 1.0));
}

double springFraction(double progress) {
    static const Spring spring = Spring::fromSettlingDuration(transitionDuration, 1.0);
    const double clamped = std::clamp(progress, 0.0, 1.0);
    return clamped >= 1.0 ? 1.0 : spring.value(1.0, 0.0, transitionDuration * clamped);
}
} // namespace

// A capsule filled with tertiarySystemFill (or the tint color for the preferred action) whose fill
// fades to 0.4 while highlighted.
class AlertActionView final : public View {
    public:
    AlertActionView(std::shared_ptr<AlertAction> action, bool preferred)
        : action_(std::move(action)), preferred_(preferred) {
        layer()->setName("AlertAction");
        setUserInteractionEnabled(false);
        fill_ = std::make_shared<View>();
        fill_->layer()->setName("AlertActionBackground");
        label_ = std::make_shared<Label>();
        label_->setTextAlignment(TextAlignment::Center);
        label_->setLineBreakMode(LineBreakMode::TruncatingMiddle);
        label_->setAdjustsFontSizeToFitWidth(true);
        label_->setMinimumScaleFactor(0.58);
        label_->setText(action_->title());
    }

    // Subviews are added once the view is owned by a shared pointer.
    void install() {
        addSubview(fill_);
        addSubview(label_);
        updateStyle();
    }

    const std::shared_ptr<AlertAction> &action() const {
        return action_;
    }

    std::function<void()> chosen;

    bool accessibilityActivate() override {
        if (!action_->isEnabled() || !chosen) {
            return false;
        }
        chosen();
        return true;
    }

    // The width the title needs with the content margins.
    double fittingWidth() const {
        return std::ceil(label_->sizeThatFits({1e9, 1e9}).width) + 2 * actionContentMargin;
    }

    void setHighlighted(bool highlighted) {
        if (highlighted == highlighted_) {
            return;
        }
        highlighted_ = highlighted;
        const auto fill = fill_;
        const double alpha = highlighted ? 0.4 : 1;
        View::animate(0.1, 0, AnimationOptions(), [fill, alpha] { fill->setAlpha(alpha); });
    }

    bool isHighlighted() const {
        return highlighted_;
    }

    // The remote of a television moves the focus through them.
    bool canBecomeFocused() const override {
        return isTelevision(traitCollection()) && action_->isEnabled();
    }

    std::optional<FocusEffect> focusEffect() const override {
        return capsuleFocusEffect(*this);
    }

    void focusDidChange(bool focused) override {
        View::focusDidChange(focused);
        updateStyle();
    }

    void updateStyle() {
        const auto &traits = traitCollection();
        if (isTelevision(traits)) {
            setUserInteractionEnabled(true);
            const bool destroys = action_->style() == AlertAction::Style::Destructive;
            label_->setFont(Font::preferredFont(FontTextStyle::Body, traits));
            label_->setTextColor(
                !action_->isEnabled() ? Color::tertiaryLabel()
                : destroys            ? Color::systemRed()
                                      : Color::label()
            );
            fill_->setContentEffects({});
            fill_->setBackgroundColor(
                (destroys ? Color::systemRed() : Color::label()).withAlphaComponent(destroys ? 0.2f : 0.1f)
            );
            fill_->setHidden(isFocused());
            return;
        }
        setUserInteractionEnabled(false);
        fill_->setHidden(false);
        // Regular actions use medium Body; the preferred action uses semibold Body.
        const auto weight = preferred_ ? FontWeight::Semibold : FontWeight::Medium;
        label_->setFont(
            Metrics::of(traits).mac ? macFont(FontWeight::Medium, traits)
                                    : Font::preferredFont(FontTextStyle::Body, traits).withWeight(weight)
        );
        // Resolve title color and pill background from enabled, destructive, and preferred state.
        const bool destructive = action_->style() == AlertAction::Style::Destructive;
        if (!action_->isEnabled()) {
            label_->setTextColor(Color::tertiaryLabel());
        } else if (destructive) {
            label_->setTextColor(Color::systemRed());
        } else {
            label_->setTextColor(preferred_ ? Color::white() : Color::label());
        }
        if (preferred_ && action_->isEnabled() && !destructive) {
            fill_->setContentEffects({});
            fill_->setBackgroundColor(tintColor());
        } else if (destructive && action_->isEnabled() && Metrics::of(traits).mac) {
            fill_->setContentEffects({});
            fill_->setBackgroundColor(Color::systemRed().withAlphaComponent(0.26f));
        } else {
            detail::fillWithMaterial(*fill_, Color::tertiarySystemFill());
        }
    }

    protected:
    bool isAccessibilityElementByDefault() const override {
        return true;
    }

    AccessibilityTraits defaultAccessibilityTraits() const override {
        return action_->isEnabled() ? AccessibilityTraits::Button
                                    : AccessibilityTraits::Button | AccessibilityTraits::NotEnabled;
    }

    void layoutSubviews() override {
        const auto bounds = this->bounds();
        fill_->setFrame(bounds);
        fill_->layer()->setCornerRadius(bounds.size.height / 2);
        const double verticalMargin = Metrics::of(traitCollection()).actionMargin / 2;
        label_->setFrame({
            actionContentMargin,
            verticalMargin,
            std::max(0.0, bounds.size.width - 2 * actionContentMargin),
            std::max(0.0, bounds.size.height - 2 * verticalMargin),
        });
    }

    void tintColorDidChange() override {
        View::tintColorDidChange();
        updateStyle();
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        updateStyle();
    }

    private:
    std::shared_ptr<AlertAction> action_;
    bool preferred_;
    bool highlighted_ = false;
    std::shared_ptr<View> fill_;
    std::shared_ptr<Label> label_;
};

// The glass card with the header and the action buttons.
class AlertView final : public View {
    public:
    explicit AlertView(std::weak_ptr<AlertController> controller) : controller_(std::move(controller)) {
        layer()->setName("AlertView");
        // Regular glass behind the card, whose corners are also on the card's own layer so the flex glow
        // follows them.
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        glass_ = std::make_shared<glass::GlassGroupView>();
        glass_->layer()->setName("AlertGlassGroup");
        glass_->setUserInteractionEnabled(false);
        shape_ = std::make_shared<View>();
        shape_->setUserInteractionEnabled(false);
        shape_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        scroll_ = std::make_shared<ScrollView>();
        scroll_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
        scroll_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        scroll_->setDelaysContentTouches(false);
        title_ = std::make_shared<Label>();
        message_ = std::make_shared<Label>();
        for (const auto &label : {title_, message_}) {
            label->setNumberOfLines(0);
            label->setUserInteractionEnabled(false);
        }
        // Action views live in their own group view below the header, sized to the action sequence
        // with its insets.
        actionGroup_ = std::make_shared<View>();
        actionGroup_->layer()->setName("AlertActionGroup");
        fieldGroup_ = std::make_shared<View>();
        fieldFill_ = std::make_shared<View>();
        fieldFill_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        TraitCollection onGlass;
        onGlass.vibrancy = UserInterfaceVibrancy::Vibrant;
        onGlass.userInterfaceRenderingMode = UserInterfaceRenderingMode::Materials;
        scroll_->setTraitOverrides(onGlass);
        selection_ = std::make_shared<LongPressGestureRecognizer>();
        selection_->setMinimumPressDuration(0);
        selection_->setAllowableMovement(std::numeric_limits<double>::max());
        selection_->setCancelsTouchesInView(false);
        flex_ = std::make_shared<FlexInteraction>();
        flex_->setPreferredVariant(FlexVariant::Automatic);
        flex_->setPreferredActivationMode(FlexActivationMode::Automatic);
        flex_->setPreferredFlexSources(FlexSources::All);
    }

    void install() {
        addSubview(glass_);
        addSubview(shape_);
        glass_->addTrackedElement(shape_);
        addSubview(scroll_);
        scroll_->addSubview(title_);
        scroll_->addSubview(message_);
        scroll_->addSubview(fieldGroup_);
        fieldGroup_->addSubview(fieldFill_);
        scroll_->addSubview(actionGroup_);
        selection_->setSimultaneousRecognition(
            [pan = std::weak_ptr(scroll_->panGestureRecognizer())](auto other) { return other == pan.lock(); }
        );
        selection_->addTarget(
            std::static_pointer_cast<AlertView>(shared_from_this()),
            &AlertView::handleActionSelectionGestureRecognizer
        );
        actionGroup_->addGestureRecognizer(selection_);
        addInteraction(flex_);
        // Resolves the glass again in the next layout.
        glassTintSubscription_ = GlobalState::shared().observeGlassTintAmount([this] {
            glassSize_ = {};
            setNeedsLayout();
        });
    }

    void reload() {
        const auto controller = controller_.lock();
        if (!controller) {
            return;
        }
        for (const auto &view : actionViews_) {
            view->removeFromSuperview();
        }
        actionViews_.clear();
        // What it comes out of has its own glass around it.
        const bool anchored = controller->isAnchored();
        glass_->setHidden(anchored);
        flex_->setFlexEnabled(!anchored);
        flex_->setGlowEnabled(!anchored);
        for (const auto &action : orderedActions(*controller, false)) {
            auto view = std::make_shared<AlertActionView>(action, action == controller->preferredAction());
            view->chosen = [weak = controller_, action] {
                if (const auto controller = weak.lock()) {
                    controller->dismissAnimated(true, action);
                }
            };
            actionGroup_->addSubview(view);
            view->install();
            actionViews_.push_back(view);
        }
        const bool hasTitle = !controller->title().empty();
        const bool hasMessage = !controller->message().empty();
        const auto &traits = traitCollection();
        const auto metrics = Metrics::of(traits);
        for (const auto &view : {std::static_pointer_cast<View>(scroll_), shape_}) {
            view->layer()->setCornerRadius(metrics.cornerRadius);
        }
        layer()->setCornerRadius(metrics.cornerRadius);
        // Title uses Headline (or Body when there is no message); message uses Subheadline in
        // secondaryLabel (or Body in label when there is no title).
        title_->setFont(
            metrics.television
                ? Font::preferredFont(FontTextStyle::Callout, traits).withWeight(FontWeight::Bold)
            : metrics.mac
                ? macFont(FontWeight::Bold, traits)
                : Font::preferredFont(hasMessage ? FontTextStyle::Headline : FontTextStyle::Body, traits)
        );
        title_->setTextColor(Color::label());
        title_->setText(controller->title());
        title_->setHidden(!hasTitle);
        message_->setFont(
            metrics.television ? Font::preferredFont(FontTextStyle::Caption1, traits)
            : metrics.mac
                ? macFont(FontWeight::Regular, traits)
                : Font::preferredFont(hasTitle ? FontTextStyle::Subheadline : FontTextStyle::Body, traits)
        );
        message_->setTextColor(hasTitle && !metrics.mac ? Color::secondaryLabel() : Color::label());
        for (const auto &line : separators_) {
            line->removeFromSuperview();
        }
        separators_.clear();
        fieldFill_->setHidden(!metrics.isPhone());
        detail::fillWithMaterial(*fieldFill_, Color::tertiarySystemFill());
        for (const auto &field : controller->textFields()) {
            if (field->superview() != fieldGroup_) {
                fieldGroup_->addSubview(field);
            }
            field->setBorderStyle(
                metrics.isPhone() ? TextFieldBorderStyle::None : TextFieldBorderStyle::RoundedRect
            );
            // Unless the app has chosen another one. The traits may come after the view.
            const auto smaller = macFont(FontWeight::Regular, traits);
            if (metrics.television) {
                field->setFont(Font::preferredFont(FontTextStyle::Body, traits));
            } else if (field->font() == (metrics.mac ? Font() : smaller)) {
                field->setFont(metrics.mac ? smaller : Font());
            }
            if (metrics.isPhone() && field != controller->textFields().front()) {
                const auto line = std::make_shared<View>();
                fieldGroup_->addSubview(line);
                line->setContentEffects({fieldSeparatorEffect()});
                line->setBackgroundColor(Color::black());
                separators_.push_back(line);
            }
        }
        message_->setText(controller->message());
        message_->setHidden(!hasMessage);
        setNeedsLayout();
    }

    // The ordered actions: the cancel action first in a row, last in a stack. On the Mac a stack begins with
    // the default one, and a row has the same actions from its end.
    static std::vector<std::shared_ptr<AlertAction>>
    orderedActions(const AlertController &controller, bool horizontal) {
        std::vector<std::shared_ptr<AlertAction>> actions;
        std::shared_ptr<AlertAction> cancel;
        for (const auto &action : controller.actions()) {
            if (action->style() == AlertAction::Style::Cancel) {
                cancel = action;
            } else {
                actions.push_back(action);
            }
        }
        const auto preferred = std::ranges::find(actions, controller.preferredAction());
        const bool mac = Metrics::of(controller.traitCollection()).mac;
        if (preferred != actions.end() && mac) {
            std::rotate(actions.begin(), preferred, preferred + 1);
        }
        // A tap outside of what comes out of a source is its cancel action.
        if (cancel && !controller.isAnchored()) {
            if (horizontal && !mac) {
                actions.insert(actions.begin(), cancel);
            } else {
                actions.push_back(cancel);
            }
        }
        if (horizontal && mac) {
            std::ranges::reverse(actions);
        }
        return actions;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override {
        const auto controller = controller_.lock();
        const auto &traits = traitCollection();
        const bool roomy = traits.userInterfaceIdiom == UserInterfaceIdiom::Pad &&
                           traits.horizontalSizeClass == UserInterfaceSizeClass::Regular;
        const double anchored = roomy ? regularAnchoredWidth : anchoredWidth;
        const auto metrics = Metrics::of(traits);
        const bool wide = metrics.television && isRow(televisionRowWidth);
        const double width = std::clamp(
            available.width,
            0.0,
            controller && controller->isAnchored() ? anchored
            : wide                                 ? televisionRowWidth
                                                   : metrics.width
        );
        return {width, const_cast<AlertView *>(this)->measure(width, false)};
    }

    // What has the focus of a television first, which destroys nothing.
    std::shared_ptr<View> preferredFocusedView() const {
        const auto controller = controller_.lock();
        if (!controller) {
            return nullptr;
        }
        if (!controller->textFields().empty()) {
            return controller->textFields().front();
        }
        if (const auto preferred = viewFor(controller->preferredAction())) {
            return preferred;
        }
        const auto order = orderedActions(*controller, isRow(bounds().size.width));
        const auto safe = std::ranges::find_if(order, [](const auto &action) {
            return action->isEnabled() && action->style() != AlertAction::Style::Destructive;
        });
        return safe == order.end() ? nullptr : viewFor(*safe);
    }

    protected:
    void layoutSubviews() override {
        measure(bounds().size.width, true);
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        if (previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory ||
            previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom ||
            previous.hasDifferentColorAppearance(traitCollection())) {
            reload();
            glassSize_ = {};
        }
    }

    private:
    double itemWidth(double width) const {
        const auto metrics = Metrics::of(traitCollection());
        const auto count = static_cast<double>(actionViews_.size());
        return count > 0 ? (width - 2 * metrics.sequenceInset - (count - 1) * metrics.rowSpacing) / count : 0;
    }

    // Fewer than three actions are in one when every title fits the item width. One of a television's is as
    // wide as a stack.
    bool isRow(double width) const {
        const auto controller = controller_.lock();
        const bool alone = Metrics::of(traitCollection()).television && actionViews_.size() == 1;
        return controller && controller->preferredStyle() == AlertController::Style::Alert &&
               !actionViews_.empty() && actionViews_.size() < 3 && !alone &&
               std::ranges::all_of(
                   actionViews_, [&](const auto &view) { return view->fittingWidth() <= itemWidth(width); }
               );
    }

    // Lays the header and the actions out (or only measures), returning the card's height.
    double measure(double width, bool apply) {
        const auto controller = controller_.lock();
        if (!controller) {
            return 0;
        }
        const auto metrics = Metrics::of(traitCollection());
        const double labelWidth = std::max(1.0, width - 2 * metrics.labelInset);
        const bool hasTitle = !controller->title().empty();
        const bool hasMessage = !controller->message().empty();
        const bool hasActions = !actionViews_.empty() || !controller->textFields().empty();
        // Baseline-based header: top to the first baseline is 18 + lineHeight (30 with no message and
        // no actions); between labels is message lineHeight + 8; last baseline to header bottom is 8
        // with actions, else 30.
        std::vector<std::shared_ptr<Label>> labels;
        if (hasTitle) {
            labels.push_back(title_);
        }
        if (hasMessage) {
            labels.push_back(message_);
        }
        // A label's baselines come from its text laid out in its bounds, so each label takes its size at the
        // label width before they are read: measured with its previous bounds (none before the first layout),
        // a message that wraps counted as one line, and the card grew by a line in the next layout.
        std::vector<lightmorph::Size> sizes;
        for (const auto &label : labels) {
            const auto fitted = label->sizeThatFits({labelWidth, 1e9});
            const lightmorph::Size size{labelWidth, std::ceil(fitted.height)};
            if (const auto current = label->bounds().size; current != size) {
                const auto center = label->center();
                label->setFrame(
                    {center.x - current.width / 2, center.y - current.height / 2, size.width, size.height}
                );
            }
            sizes.push_back(size);
        }
        double header = 0;
        double baseline = 0;
        std::vector<std::pair<std::shared_ptr<Label>, double>> placed;
        for (size_t i = 0; i < labels.size(); ++i) {
            const auto &label = labels[i];
            const double lineHeight = label->font().lineHeight();
            if (i == 0) {
                baseline = (labels.size() == 1 && !hasActions ? 30 : metrics.firstBaseline) + lineHeight;
            } else {
                baseline += lineHeight + metrics.nextBaseline;
            }
            const double top = baseline - label->firstBaselineOffsetFromTop();
            placed.push_back({label, top});
            baseline = top + label->lastBaselineOffsetFromTop();
        }
        if (!labels.empty()) {
            header = baseline + (hasActions ? metrics.belowBaseline : metrics.labelInset);
        }
        // The text is at the leading side, except for one line on its own. On the Mac both texts may have
        // one, unless there are fields.
        bool alone = metrics.mac          ? controller->textFields().empty()
                     : metrics.television ? true
                                          : labels.size() == 1;
        for (size_t i = 0; i < labels.size(); ++i) {
            alone = alone && std::round(sizes[i].height / labels[i]->font().lineHeight()) <= 1;
        }
        if (apply) {
            for (size_t i = 0; i < placed.size(); ++i) {
                const auto &[label, top] = placed[i];
                label->setFrame({metrics.labelInset, top, labelWidth, sizes[i].height});
                label->setTextAlignment(alone ? TextAlignment::Center : TextAlignment::Natural);
            }
        }
        fieldGroup_->setHidden(controller->textFields().empty());
        if (!controller->textFields().empty()) {
            header += metrics.aboveFields;
            const double groupWidth = std::max(0.0, width - 2 * metrics.fieldInset);
            // A row of a phone has the field in its middle and a line below it, both as wide as the labels.
            const double inset = metrics.isPhone() ? metrics.labelInset - metrics.fieldInset : 0;
            const double margin = metrics.isPhone() ? 6.5 : 0;
            const double spacing = metrics.mac ? 8 : metrics.television ? televisionRowSpacing : 0;
            double y = 0;
            size_t row = 0;
            for (const auto &field : controller->textFields()) {
                const double height = std::max(
                    metrics.fieldHeight, std::ceil(field->sizeThatFits({width, 1e9}).height) + 2 * margin
                );
                if (apply) {
                    const double lineWidth = std::max(0.0, groupWidth - 2 * inset);
                    field->setFrame({inset, y + margin, lineWidth, height - 2 * margin});
                    if (row < separators_.size()) {
                        separators_[row++]->setFrame({inset, y + height - 1, lineWidth, 1});
                    }
                }
                y += height + spacing;
            }
            y -= spacing;
            if (apply) {
                fieldGroup_->setFrame({metrics.fieldInset, header, groupWidth, y});
                fieldFill_->setFrame({0, 0, groupWidth, y});
                fieldFill_->layer()->setCornerRadius(metrics.fieldHeight / 2);
            }
            header += y + (actionViews_.empty() ? metrics.sequenceInset : metrics.belowFields);
        }
        const size_t count = actionViews_.size();
        const double inset = metrics.sequenceInset;
        const auto body = metrics.mac ? macFont(FontWeight::Medium, traitCollection())
                                      : Font::preferredFont(FontTextStyle::Body, traitCollection());
        const double rowHeight =
            std::max(metrics.actionHeight, std::ceil(body.lineHeight()) + metrics.actionMargin);
        const double itemWidth = this->itemWidth(width);
        const bool horizontal = isRow(width);
        const double spacing = horizontal ? metrics.rowSpacing : metrics.stackSpacing;
        double height = header;
        if (count > 0) {
            const auto order = orderedActions(*controller, horizontal);
            // Action frames are in the group view, whose top is the header's bottom.
            double y = inset;
            for (size_t index = 0; index < order.size(); ++index) {
                const auto view = viewFor(order[index]);
                if (!view) {
                    continue;
                }
                if (apply) {
                    const double x = horizontal ? inset + index * (itemWidth + spacing) : inset;
                    view->setFrame(
                        {x, y, std::max(0.0, horizontal ? itemWidth : width - 2 * inset), rowHeight}
                    );
                }
                if (!horizontal) {
                    y += rowHeight + spacing;
                }
            }
            const double group = horizontal ? 2 * inset + rowHeight : y - spacing + inset;
            if (apply) {
                actionGroup_->setFrame({0, header, width, group});
            }
            height = header + group;
        } else if (apply) {
            actionGroup_->setFrame({0, header, width, 0});
        }
        height = std::max(height, 44.0);
        if (apply) {
            const auto bounds = this->bounds();
            scroll_->setFrame(bounds);
            scroll_->setContentSize({width, height});
            scroll_->setScrollEnabled(height > bounds.size.height);
            shape_->setFrame(bounds);
            glass_->setFrame(bounds);
            if (glassSize_ != bounds.size) {
                glassSize_ = bounds.size;
                glass_->setResolvedGlass(
                    glass::GlassMaterialProvider::resolve(
                        {glass::GlassVariant::Regular,
                         bounds.size,
                         traitCollection().userInterfaceStyle,
                         std::nullopt,
                         traitCollection().displayScale > 0 ? traitCollection().displayScale : 3,
                         std::nullopt,
                         traitCollection().accessibilityReduceTransparency,
                         traitCollection().accessibilityContrast == AccessibilityContrast::High}
                    )
                );
            }
        }
        return height;
    }

    std::shared_ptr<AlertActionView> viewFor(const std::shared_ptr<AlertAction> &action) const {
        for (const auto &view : actionViews_) {
            if (view->action() == action) {
                return view;
            }
        }
        return nullptr;
    }

    // The first action view containing the recognizer's location in the group view.
    std::shared_ptr<AlertActionView> actionViewAtCurrentLocation(const GestureRecognizer &recognizer) const {
        const auto location = recognizer.locationInView(actionGroup_);
        if (!location) {
            return nullptr;
        }
        const auto point = *location;
        for (const auto &view : actionViews_) {
            const auto center = view->center();
            const auto size = view->bounds().size;
            const lightmorph::Rect frame{
                center.x - size.width / 2, center.y - size.height / 2, size.width, size.height
            };
            if (point.x >= frame.origin.x && point.x < frame.origin.x + frame.size.width &&
                point.y >= frame.origin.y && point.y < frame.origin.y + frame.size.height) {
                return view;
            }
        }
        return nullptr;
    }

    void handleActionSelectionGestureRecognizer(LongPressGestureRecognizer &recognizer) {
        if (!actionGroup_->window()) {
            return;
        }
        if (scroll_->isDragging() || scroll_->isDecelerating()) {
            cancelledByScroll_ = true;
        } else if (recognizer.state() == GestureState::Began) {
            cancelledByScroll_ = false;
        }
        const auto under = cancelledByScroll_ ? nullptr : actionViewAtCurrentLocation(recognizer);
        const bool enabled = under && under->action()->isEnabled();
        const bool accessibilitySize =
            isAccessibilityCategory(actionGroup_->traitCollection().preferredContentSizeCategory);
        const auto highlight = [&] {
            if (enabled) {
                under->setHighlighted(true);
            }
        };
        const auto unhighlight = [&](bool all) {
            for (const auto &view : actionViews_) {
                if (all || view != under) {
                    view->setHighlighted(false);
                }
            }
        };
        switch (recognizer.state()) {
            case GestureState::Began:
                highlight();
                break;
            case GestureState::Changed: {
                // At accessibility sizes a finger that moves onto an action highlights it only while another
                // action is highlighted.
                bool anyHighlighted = false;
                for (const auto &view : actionViews_) {
                    anyHighlighted = anyHighlighted || view->isHighlighted();
                }
                unhighlight(false);
                if (!accessibilitySize || anyHighlighted) {
                    highlight();
                }
                break;
            }
            case GestureState::Ended: {
                if (!enabled) {
                    unhighlight(true);
                    break;
                }
                const bool highlighted = under->isHighlighted();
                unhighlight(true);
                if (highlighted) {
                    if (const auto controller = controller_.lock()) {
                        controller->dismissAnimated(true, under->action());
                    }
                }
                break;
            }
            case GestureState::Cancelled:
                unhighlight(true);
                break;
            default:
                break;
        }
    }

    std::weak_ptr<AlertController> controller_;
    std::shared_ptr<glass::GlassGroupView> glass_;
    std::shared_ptr<View> shape_;
    std::shared_ptr<ScrollView> scroll_;
    bool cancelledByScroll_ = false;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> message_;
    std::shared_ptr<View> fieldGroup_;
    std::shared_ptr<View> fieldFill_;
    std::vector<std::shared_ptr<View>> separators_;
    std::shared_ptr<View> actionGroup_;
    std::vector<std::shared_ptr<AlertActionView>> actionViews_;
    std::shared_ptr<LongPressGestureRecognizer> selection_;
    std::shared_ptr<FlexInteraction> flex_;
    lightmorph::Size glassSize_;
    Subscription glassTintSubscription_;
};

// A tap on the dimming view cancels a sheet and leaves an alert alone.
class AlertPresentationController final : public PresentationController {
    public:
    using PresentationController::PresentationController;

    std::shared_ptr<View> dimmingView() const {
        return dimming_;
    }

    bool dimsTint() const override {
        return true;
    }

    lightmorph::Rect frameOfPresentedViewInContainerView() const override {
        const auto container = containerView();
        const auto presented = std::static_pointer_cast<AlertController>(presentedViewController());
        if (!container || !presented) {
            return {};
        }
        const auto bounds = container->bounds();
        const auto safe = container->safeAreaInsets();
        const double top = std::max(contentInsetTop, safe.top);
        const double bottom = std::max(contentInsetTop, safe.bottom);
        const double left = std::max(contentInsetSide, safe.left);
        const double width = std::max(0.0, bounds.size.width - left - std::max(contentInsetSide, safe.right));
        const double height = std::max(0.0, bounds.size.height - top - bottom);
        auto size = presented->view()->sizeThatFits({width, height});
        size.height = std::min(size.height, height);
        const double y = top + (height - size.height) / 2;
        return {
            bounds.origin.x + left + (width - size.width) / 2, bounds.origin.y + y, size.width, size.height
        };
    }

    bool shouldRemovePresentersView() const override {
        return false;
    }

    void presentationTransitionWillBegin() override {
        const auto container = containerView();
        if (!dimming_) {
            dimming_ = std::make_shared<View>();
            dimming_->layer()->setName("AlertDimmingView");
            auto alert = std::static_pointer_cast<AlertController>(presentedViewController());
            if (alert->preferredStyle() == AlertController::Style::ActionSheet) {
                auto tap = std::make_shared<TapGestureRecognizer>();
                tap->addTarget(alert, &AlertController::cancel);
                dimming_->addGestureRecognizer(tap);
            }
        }
        container->insertSubview(dimming_, 0);
        layoutDimming();
        dimming_->setAlpha(0);
    }

    void presentationTransitionDidEnd(bool completed) override {
        if (completed && dimming_) {
            dimming_->setAlpha(1);
            presentedView()->setAlpha(1);
            presentedView()->setTransform({});
        }
    }

    void dismissalTransitionDidEnd(bool completed) override {
        if (completed && dimming_) {
            dimming_->removeFromSuperview();
            presentedView()->setAlpha(1);
            presentedView()->setTransform({});
        }
    }

    void containerViewWillLayoutSubviews() override {
        layoutDimming();
        if (const auto presented = presentedViewController(); presented && presented->isViewLoaded()) {
            const auto view = presented->view();
            if (view->superview() == containerView()) {
                const auto frame = frameOfPresentedViewInContainerView();
                const auto transform = view->transform();
                View::performWithoutAnimation([&] {
                    view->setTransform({});
                    view->setFrame(frame);
                    view->setTransform(transform);
                });
            }
        }
    }

    private:
    void layoutDimming() {
        const auto container = containerView();
        if (!container || !dimming_) {
            return;
        }
        const auto &traits = container->traitCollection();
        const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        const bool mac = traits.userInterfaceIdiom == UserInterfaceIdiom::Mac;
        View::performWithoutAnimation([&] {
            dimming_->setFrame(container->bounds());
            dimming_->setBackgroundColor(Color(
                0,
                0,
                0,
                isTelevision(traits) ? 0.45
                : dark && !mac       ? 0.48
                                     : 0.2
            ));
        });
    }

    std::shared_ptr<View> dimming_;
};

class AlertTransitionAnimator final : public AnimatedTransitioning {
    public:
    explicit AlertTransitionAnimator(bool presenting) : presenting_(presenting) {}

    double transitionDuration(const TransitionContext &context) const override {
        const auto view = context.containerView();
        if (view && isTelevision(view->traitCollection())) {
            return presenting_ ? televisionPresentation : televisionDismissal;
        }
        return view && Metrics::of(view->traitCollection()).mac ? detail::alert::macTransitionDuration
                                                                : detail::alert::transitionDuration;
    }

    void animateTransition(const std::shared_ptr<TransitionContext> &context) override {
        const auto key = presenting_ ? TransitionKey::To : TransitionKey::From;
        const auto view = context->viewForKey(key);
        const auto controller = context->viewControllerForKey(key);
        const auto presentation =
            controller
                ? std::dynamic_pointer_cast<AlertPresentationController>(controller->presentationController())
                : nullptr;
        const auto dimming = presentation ? presentation->dimmingView() : nullptr;
        const bool presenting = presenting_;
        const double duration = transitionDuration(*context);
        // With less motion it only fades.
        const bool grows = view && !view->traitCollection().accessibilityReduceMotion;
        if (view && isTelevision(view->traitCollection())) {
            context->animate(duration, [view, dimming, presenting, grows, duration](double progress) {
                static const auto growth = AnimationOptions().withTimingCurve({0.13, 0.38, 0.18, 1});
                static const auto fade = AnimationOptions().withTimingCurve({0.35, 0, 0.18, 1});
                const double faded = fade.progress(std::min(1.0, progress * duration / televisionDismissal));
                const double alpha = presenting ? faded : 1 - faded;
                const double grown = presenting ? growth.progress(progress) : 1 - growth.progress(progress);
                const double scale = grows ? std::lerp(televisionSmallScale, 1.0, grown) : 1;
                View::performWithoutAnimation([&] {
                    view->setAlpha(alpha);
                    view->setTransform(lightmorph::Transform3D::scale(scale, scale));
                    if (dimming) {
                        dimming->setAlpha(alpha);
                    }
                });
            });
            return;
        }
        if (duration == detail::alert::macTransitionDuration) {
            context->animate(duration, [view, dimming, presenting, grows](double progress) {
                const double time = progress * detail::alert::macTransitionDuration;
                View::performWithoutAnimation([&] {
                    if (view) {
                        // It is whole when it is largest.
                        view->setAlpha(
                            presenting ? std::min(time / detail::alert::macGrown, 1.0) : 1 - progress
                        );
                        const double scale = !grows ? 1
                                             : presenting
                                                 ? detail::alert::macScale(time)
                                                 : std::lerp(1, detail::alert::macSmallScale, progress);
                        view->setTransform(lightmorph::Transform3D::scale(scale, scale));
                    }
                    if (dimming) {
                        dimming->setAlpha(presenting ? progress : 1 - progress);
                    }
                });
            });
            return;
        }
        context->animate(duration, [view, dimming, presenting, grows](double progress) {
            const double fraction = springFraction(progress);
            const double alpha = presenting ? fraction : 1 - fraction;
            View::performWithoutAnimation([&] {
                if (view) {
                    view->setAlpha(alpha);
                    const double scale = presenting && grows ? 1.2 + (1 - 1.2) * fraction : 1;
                    view->setTransform(lightmorph::Transform3D::scale(scale, scale));
                }
                if (dimming) {
                    dimming->setAlpha(alpha);
                }
            });
        });
    }

    private:
    bool presenting_;
};

// An action sheet with a source is a popover, which has a presentation and an animation of its own.
class AlertTransitioningDelegate final : public TransitioningDelegate {
    public:
    std::shared_ptr<AnimatedTransitioning> animationControllerForPresentedController(
        const std::shared_ptr<ViewController> &,
        const std::shared_ptr<ViewController> &,
        const std::shared_ptr<ViewController> &
    ) override {
        return presentation_.expired() ? nullptr : std::make_shared<AlertTransitionAnimator>(true);
    }

    std::shared_ptr<AnimatedTransitioning>
    animationControllerForDismissedController(const std::shared_ptr<ViewController> &) override {
        return presentation_.expired() ? nullptr : std::make_shared<AlertTransitionAnimator>(false);
    }

    std::shared_ptr<PresentationController> presentationControllerForPresentedController(
        const std::shared_ptr<ViewController> &presented,
        const std::shared_ptr<ViewController> &presenting,
        const std::shared_ptr<ViewController> &
    ) override {
        auto presentation =
            std::make_shared<AlertPresentationController>(presented, presenting, PresentationStyle::Custom);
        presentation_ = presentation;
        return presentation;
    }

    private:
    std::weak_ptr<PresentationController> presentation_;
};
} // namespace detail::alert

std::shared_ptr<AlertAction> AlertAction::create(std::string title, Style style, Handler handler) {
    return std::shared_ptr<AlertAction>(new AlertAction(std::move(title), style, std::move(handler)));
}

void AlertAction::setEnabled(bool enabled) {
    enabled_ = enabled;
    if (const auto controller = controller_.lock()) {
        controller->contentChanged();
    }
}

std::shared_ptr<AlertController>
AlertController::create(std::string title, std::string message, Style style) {
    return std::shared_ptr<AlertController>(new AlertController(std::move(title), std::move(message), style));
}

AlertController::AlertController(std::string title, std::string message, Style style)
    : message_(std::move(message)), style_(style),
      transitioningDelegate_(std::make_shared<detail::alert::AlertTransitioningDelegate>()) {
    setTitle(std::move(title));
    // Present the alert using its built-in custom transitioning delegate, and so an action sheet without a
    // source.
    setModalPresentationStyle(
        style == Style::ActionSheet ? PresentationStyle::Popover : PresentationStyle::Custom
    );
    setTransitioningDelegate(transitioningDelegate_);
}

AlertController::~AlertController() = default;

std::shared_ptr<TextField>
AlertController::addTextField(std::function<void(const std::shared_ptr<TextField> &)> configure) {
    if (style_ != Style::Alert) {
        throw std::invalid_argument("Only alerts support text fields");
    }
    auto field = std::make_shared<TextField>();
    if (configure) {
        configure(field);
    }
    const std::weak_ptr<AlertController> weak = std::static_pointer_cast<AlertController>(shared_from_this());
    field->addAction(
        [weak](const auto &sender) {
            const auto alert = weak.lock();
            if (!alert || !alert->presentingViewController()) {
                return;
            }
            const auto &fields = alert->textFields();
            auto it = std::find(fields.begin(), fields.end(), sender);
            while (it != fields.end() && ++it != fields.end()) {
                if ((*it)->becomeFirstResponder()) {
                    return;
                }
            }
            alert->submit();
        },
        ControlEvent::EditingDidEndOnExit
    );
    textFields_.push_back(field);
    contentChanged();
    return field;
}

bool AlertController::isAnchored() const {
    // A television has it in the middle.
    if (detail::isTelevision(traitCollection())) {
        return false;
    }
    const auto popover = const_cast<AlertController *>(this)->popoverPresentationController();
    return style_ == Style::ActionSheet && popover && popover->sourceView();
}

void AlertController::viewWillAppear(bool animated) {
    ViewController::viewWillAppear(animated);
    // It may have got its source after its view.
    alertView_->reload();
}

void AlertController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    if (detail::isTelevision(traitCollection())) {
        // A field is edited once it is chosen.
        return;
    }
    for (const auto &field : textFields_) {
        if (field->becomeFirstResponder()) {
            return;
        }
    }
    becomeFirstResponder();
}

void AlertController::viewWillDisappear(bool animated) {
    ViewController::viewWillDisappear(animated);
    if (const auto returnFocus = std::exchange(returnsFocus_, {})) {
        returnFocus();
    }
}

std::shared_ptr<View> AlertController::preferredFocusedView() {
    return alertView_ ? alertView_->preferredFocusedView() : nullptr;
}

void AlertController::submit() {
    auto action = preferredAction_;
    if (!action && actions_.size() == 1 && actions_.front()->style() == AlertAction::Style::Default) {
        action = actions_.front();
    }
    if (action && action->isEnabled()) {
        dismissAnimated(true, action);
    }
}

void AlertController::cancel() {
    for (const auto &action : actions_) {
        if (action->style() == AlertAction::Style::Cancel) {
            if (action->isEnabled()) {
                dismissAnimated(true, action);
            }
            return;
        }
    }
    if (style_ == Style::ActionSheet) {
        dismissAnimated(true, nullptr);
    }
}

bool AlertController::handleKeyEvent(const KeyEvent &event) {
    if (event.pressed && !event.repeats) {
        if (event.key == Key::Escape) {
            cancel();
            return true;
        }
        if (event.key == Key::Return) {
            submit();
            return true;
        }
    }
    return ViewController::handleKeyEvent(event);
}

void AlertController::setMessage(std::string message) {
    message_ = std::move(message);
    contentChanged();
}

void AlertController::addAction(const std::shared_ptr<AlertAction> &action) {
    if (!action) {
        throw std::invalid_argument("An alert action must not be null");
    }
    if (action->style() == AlertAction::Style::Cancel) {
        for (const auto &existing : actions_) {
            if (existing->style() == AlertAction::Style::Cancel) {
                throw std::invalid_argument("An alert has at most one cancel action");
            }
        }
    }
    action->controller_ = std::static_pointer_cast<AlertController>(shared_from_this());
    actions_.push_back(action);
    contentChanged();
}

void AlertController::setPreferredAction(const std::shared_ptr<AlertAction> &action) {
    if (action && std::find(actions_.begin(), actions_.end(), action) == actions_.end()) {
        throw std::invalid_argument("The preferred action must be one of the alert's actions");
    }
    preferredAction_ = action;
    contentChanged();
}

void AlertController::loadView() {
    alertView_ = std::make_shared<detail::alert::AlertView>(
        std::static_pointer_cast<AlertController>(shared_from_this())
    );
    alertView_->install();
    alertView_->reload();
    setView(alertView_);
}

void AlertController::contentChanged() {
    if (alertView_) {
        alertView_->reload();
        if (const auto superview = alertView_->superview()) {
            superview->setNeedsLayout();
        }
    }
}

void AlertController::dismissAnimated(bool animated, const std::shared_ptr<AlertAction> &triggeringAction) {
    // Run the triggering action's handler once, after the dismissal animation completes.
    const auto &action = triggeringAction;
    if (dismissing_ || isTransitioning()) {
        return;
    }
    dismissing_ = true;
    const auto presenting = presentingViewController();
    const auto self = std::static_pointer_cast<AlertController>(shared_from_this());
    const auto run = [self, action](bool completed) {
        self->dismissing_ = false;
        if (completed && action && action->handler_) {
            action->handler_(*action);
        }
    };
    if (presenting) {
        presenting->dismiss(animated, run);
    } else {
        run(true);
    }
}
} // namespace morphglass
