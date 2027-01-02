//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Morphglass/Views/Widget/WidgetView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include "Scene/ColorMatrixFilter.h"
#include <algorithm>
#include <utility>

namespace morphglass {
namespace {
using Clock = std::chrono::system_clock;
using Seconds = std::chrono::duration<double>;

// Measured on macOS 27. A place for a small one is 180 points, and the others take two or four of them.
constexpr double place = 180;
constexpr double gap = 16;
constexpr double margin = 18;
constexpr double cornerRadius = 27.5;
// A timeline that ends at once is not asked for again sooner.
constexpr double shortestReload = 1;

// Of a widget that steps back: its content, all of it in one white.
constexpr double dimDuration = 0.45;
constexpr float whiteAlpha = 0.747F;
// A brighter part adds as much white, and lets more of what is behind through.
constexpr float accentWhite = 0.749F;
constexpr float accentAlpha = 0.603F;
constexpr const char *accentName = "WidgetAccent";

bool isAccentable(const View &view) {
    return view.layer()->name() == accentName;
}

bool hasAccentable(const View &view) {
    return isAccentable(view) ||
           std::ranges::any_of(view.subviews(), [](const auto &each) { return hasAccentable(*each); });
}

// The dark line at its sides, which ends where its corners turn to the light.
constexpr float edgeLight = 0.58F;
constexpr float edgeDark = 0.89F;
constexpr double edgeStart = 27;
constexpr double edgeEnd = 45;

Gradient edge(double height, const TraitCollection &traits) {
    const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
    const Color line(lightmorph::Color{0, 0, 0, dark ? edgeDark : edgeLight});
    const Color none(lightmorph::Color{0, 0, 0, 0});
    const double start = edgeStart / height;
    const double end = edgeEnd / height;
    return Gradient::linear({{none, start}, {line, end}, {line, 1 - end}, {none, 1 - start}});
}

// What it steps back into: clear glass, darker than the system's. Measured over white, gray, black and blue.
detail::glass::ResolvedGlass dimGlass(lightmorph::Size size, const TraitCollection &traits) {
    auto glass =
        detail::glass::ViewGlass{.variant = detail::glass::GlassVariant::Clear}.resolve(size, traits);
    const bool dark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
    glass.faceWhite = (dark ? 77.0 : 186.0) / 255;
    glass.faceBlack = (dark ? 0.0 : 31.0) / 255;
    glass.faceSaturation = dark ? 0.8 : 1.21;
    glass.highlightLuminance = 0.933;
    glass.highlightChroma = 1.35;
    // Its outline is another one.
    glass.lightingColorBias = 0;
    return glass;
}

// The light of a widget's upper and lower edges, without the rest of the glass.
detail::glass::ResolvedGlass light(lightmorph::Size size, const TraitCollection &traits) {
    const auto glass =
        detail::glass::ViewGlass{.variant = detail::glass::GlassVariant::Clear}.resolve(size, traits);
    auto result = detail::glass::ResolvedGlass::identity();
    result.lightingAmount = glass.lightingAmount;
    result.lightingHeight = glass.lightingHeight;
    result.lightingSpread = glass.lightingSpread;
    result.lightingOffset = glass.lightingOffset;
    result.lightingColorBias = 0;
    // What is under it stays as sharp as it is.
    result.backdropScale = {detail::glass::GlassBackdropScale::Kind::Fixed, 1};
    result.highlightSpread = glass.highlightSpread;
    result.highlightLuminance = 0.86;
    result.highlightChroma = 1.35;
    result.highlightBias = 0.2;
    return result;
}
} // namespace

void setWidgetAccentable(View &view, bool isAccentable) {
    view.layer()->setName(isAccentable ? std::optional<std::string>(accentName) : std::nullopt);
}

lightmorph::Size sizeOfWidget(WidgetFamily family) {
    const double columns = family == WidgetFamily::Small ? 1 : family == WidgetFamily::ExtraLarge ? 4 : 2;
    const double rows = family == WidgetFamily::Small || family == WidgetFamily::Medium ? 1
                        : family == WidgetFamily::ExtraLargePortrait                    ? 4
                                                                                        : 2;
    return {columns * place - gap, rows * place - gap};
}

WidgetView::WidgetView(Widget widget, WidgetFamily family, bool isPreview, std::string identifier)
    : widget_(std::move(widget)) {
    context_.identifier = std::move(identifier);
    context_.family = family;
    context_.isPreview = isPreview;
}

WidgetView::~WidgetView() {
    if (timer_) {
        timer_->invalidate();
    }
}

std::shared_ptr<WidgetView>
WidgetView::create(Widget widget, WidgetFamily family, bool isPreview, std::string identifier) {
    const auto view = std::shared_ptr<WidgetView>(
        new WidgetView(std::move(widget), family, isPreview, std::move(identifier))
    );
    view->install();
    return view;
}

void WidgetView::install() {
    dimGlass_ = std::make_shared<detail::glass::GlassGroupView>();
    dimGlass_->setUserInteractionEnabled(false);
    dimGlass_->setAlpha(0);
    addSubview(dimGlass_);
    dimEdge_ = ShapeView::create(Shape::roundedRectangle(cornerRadius), std::nullopt);
    dimEdge_->setStrokeStyle({.lineWidth = 1, .isInside = true});
    dimEdge_->setUserInteractionEnabled(false);
    dimEdge_->setAlpha(0);
    addSubview(dimEdge_);
    plate_ = std::make_shared<View>();
    plate_->setClipsToBounds(true);
    plate_->layer()->setCornerRadius(cornerRadius);
    plate_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    addSubview(plate_);
    // Over what the widget draws, and not over what its window has behind.
    light_ = std::make_shared<detail::glass::GlassGroupView>(
        "WidgetLight " + std::to_string(reinterpret_cast<std::uintptr_t>(this))
    );
    light_->setUserInteractionEnabled(false);
    plate_->addSubview(light_);
    updateContext();
}

void WidgetView::updateContext() {
    const auto size = sizeOfWidget(context_.family);
    const double inset = widget_.hasMargins ? margin : 0;
    context_.margins = {inset, inset, inset, inset};
    context_.size = {size.width - 2 * inset, size.height - 2 * inset};
    if (background_) {
        background_->removeFromSuperview();
    }
    if (hasGlass()) {
        const auto glass =
            std::make_shared<VisualEffectView>(GlassEffect::effectWithStyle(GlassEffectStyle::Regular));
        glass->setContinuousCornerRadius(cornerRadius);
        glass->setUserInteractionEnabled(false);
        background_ = glass;
        // Out of the plate, which would cut its shadow.
        insertSubview(background_, 0);
    } else {
        background_ = widget_.makeBackground ? widget_.makeBackground(context_) : std::make_shared<View>();
        if (!widget_.makeBackground) {
            background_->setBackgroundColor(Color::systemBackground());
        }
        plate_->insertSubview(background_, 0);
    }
    background_->setAlpha(isDimmed() ? 0 : 1);
    // The glass has its own.
    light_->setAlpha(isDimmed() || hasGlass() ? 0 : 1);
    setBounds({0, 0, size.width, size.height});
    setNeedsLayout();
    reload();
}

void WidgetView::setFamily(WidgetFamily family) {
    if (context_.family != family) {
        context_.family = family;
        updateContext();
    }
}

void WidgetView::setRenderingMode(WidgetRenderingMode mode) {
    if (context_.renderingMode != mode) {
        context_.renderingMode = mode;
        update(Clock::now(), true);
        View::animate(dimDuration, [this] {
            dimGlass_->setAlpha(isDimmed() ? 1 : 0);
            dimEdge_->setAlpha(isDimmed() ? 1 : 0);
            light_->setAlpha(isDimmed() || hasGlass() ? 0 : 1);
            background_->setAlpha(isDimmed() ? 0 : 1);
        });
    }
}

void WidgetView::reload() {
    const size_t request = ++request_;
    if (widget_.timeline) {
        widget_.timeline(context_, [weak = weak_from_this(), request](WidgetTimeline timeline) {
            const auto self = std::static_pointer_cast<WidgetView>(weak.lock());
            if (self && self->request_ == request) {
                self->receive(std::move(timeline));
            }
        });
    }
}

void WidgetView::receive(WidgetTimeline timeline) {
    timeline_ = std::move(timeline);
    std::ranges::stable_sort(timeline_.entries, {}, &WidgetEntry::date);
    shown_.reset();
    update(Clock::now(), true);
}

void WidgetView::update(WidgetEntry::Date now, bool rebuilds) {
    if (timer_) {
        timer_->invalidate();
        timer_.reset();
    }
    const auto &entries = timeline_.entries;
    const auto next = std::ranges::upper_bound(entries, now, {}, &WidgetEntry::date);
    // An entry of later is better than none.
    const size_t index = next == entries.begin() ? 0 : size_t(next - entries.begin()) - 1;
    if (!entries.empty() && (rebuilds || shown_ != index)) {
        shown_ = index;
        show(entries[index].makeContent ? entries[index].makeContent(context_) : nullptr);
    }
    const auto host = window();
    if (!host || context_.isPreview || entries.empty()) {
        return;
    }
    std::optional<WidgetEntry::Date> change;
    bool reloads = false;
    if (next != entries.end()) {
        change = next->date;
    }
    if (timeline_.reloads && (timeline_.reloadDate ? !change || *timeline_.reloadDate <= *change : !change)) {
        change = std::max(
            timeline_.reloadDate.value_or(entries.back().date),
            now + std::chrono::duration_cast<Clock::duration>(Seconds(shortestReload))
        );
        reloads = true;
    }
    if (!change) {
        return;
    }
    timer_ = Timer::create(
        Seconds(*change - now).count(), false, [weak = weak_from_this(), date = *change, reloads](Timer &) {
            if (const auto self = std::static_pointer_cast<WidgetView>(weak.lock())) {
                // It asks once, however long the answer takes.
                self->timeline_.reloads &= !reloads;
                // Late if the computer slept.
                self->update(std::max(date, Clock::now()), false);
                if (reloads) {
                    self->reload();
                }
            }
        }
    );
    host->eventDispatcher()->addTimer(timer_);
}

void WidgetView::show(const std::shared_ptr<View> &content) {
    if (content_ == content) {
        updateWhite();
        return;
    }
    const auto old = std::exchange(content_, content);
    if (content_) {
        plate_->insertSubview(content_, hasGlass() ? 0 : 1);
        updateWhite();
    }
    setNeedsLayout();
    if (!old) {
        return;
    }
    if (!window()) {
        old->removeFromSuperview();
        return;
    }
    if (content_) {
        View::performWithoutAnimation([this] { content_->setAlpha(0); });
    }
    View::animate(
        dimDuration,
        0,
        {},
        [this, old] {
            old->setAlpha(0);
            if (content_) {
                content_->setAlpha(1);
            }
        },
        [old](bool) { old->removeFromSuperview(); }
    );
}

// Only its alpha is left of each color.
void WidgetView::updateWhite() {
    for (const auto &view : std::exchange(whitened_, {})) {
        if (const auto white = view.lock()) {
            white->layer()->setFilters({});
        }
    }
    if (content_ && isDimmed()) {
        whiten(content_);
    }
}

void WidgetView::whiten(const std::shared_ptr<View> &view) {
    const bool isBright = isAccentable(*view);
    if (!isBright && hasAccentable(*view)) {
        for (const auto &each : view->subviews()) {
            whiten(each);
        }
        return;
    }
    const auto white = std::make_shared<lightmorph::ColorMatrixFilter>();
    if (isBright) {
        white->setPremultipliedValues(true);
        white->setColorMatrix({0, 0, 0, accentWhite, 0, 0, 0, 0, accentWhite, 0,
                               0, 0, 0, accentWhite, 0, 0, 0, 0, accentAlpha, 0});
    } else {
        white->setColorMatrix({0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, whiteAlpha, 0});
    }
    view->layer()->setFilters({white});
    whitened_.push_back(view);
}

lightmorph::Size WidgetView::sizeThatFits(lightmorph::Size) const {
    return sizeOfWidget(context_.family);
}

void WidgetView::layoutSubviews() {
    plate_->setFrame(bounds());
    background_->setFrame(bounds());
    dimGlass_->setFrame(bounds());
    dimEdge_->setFrame({-1, 0, bounds().size.width + 2, bounds().size.height});
    dimGlass_->setShapes({{.rect = bounds(), .cornerRadius = cornerRadius}});
    light_->setFrame(bounds());
    light_->setShapes({{.rect = bounds(), .cornerRadius = cornerRadius}});
    updateLight();
    if (content_) {
        const auto &margins = context_.margins;
        content_->setFrame({margins.left, margins.top, context_.size.width, context_.size.height});
    }
}

void WidgetView::didMoveToWindow() {
    View::didMoveToWindow();
    update(Clock::now(), false);
}

void WidgetView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    updateLight();
}

void WidgetView::updateLight() {
    light_->setResolvedGlass(light(bounds().size, traitCollection()));
    dimGlass_->setResolvedGlass(dimGlass(bounds().size, traitCollection()));
    dimEdge_->setStroke(edge(bounds().size.height, traitCollection()));
}
} // namespace morphglass
