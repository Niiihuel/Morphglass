//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Animation/ViewAnimation/InProcessAnimationHost.h"
#include "UiUi/Views/View/View.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Application/WindowScene.h"
#include "Scene/InterpolatedContent.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <ranges>
#include <stdexcept>
#include <utility>

namespace uiui {
namespace {
thread_local std::vector<detail::ViewAnimationState *> captureStack;
thread_local bool applyingValues = false;
thread_local bool captureDisabled = false;
thread_local View *layoutView = nullptr;

// The model value of a property animated additively: the value last set, in a block or not. Running
// additive animations add their offsets to it.
struct AdditiveModel {
    std::weak_ptr<View> view;
    detail::AnimatedProperty property;
    detail::AnimatedValue value;
};

thread_local std::vector<AdditiveModel> additiveModels;

AdditiveModel *additiveModel(const View &view, detail::AnimatedProperty property) {
    std::erase_if(additiveModels, [](const AdditiveModel &model) { return model.view.expired(); });
    for (auto &model : additiveModels) {
        if (model.view.lock().get() == &view && model.property == property) {
            return &model;
        }
    }
    return nullptr;
}

void setAdditiveModel(View &view, detail::AnimatedProperty property, detail::AnimatedValue value) {
    if (auto *model = additiveModel(view, property)) {
        model->value = std::move(value);
        return;
    }
    additiveModels.push_back({view.shared_from_this(), property, std::move(value)});
}

void clearAdditiveModel(const View &view, detail::AnimatedProperty property) {
    std::erase_if(additiveModels, [&](const AdditiveModel &model) {
        return model.view.expired() || (model.view.lock().get() == &view && model.property == property);
    });
}

class ValueApplication {
    public:
    ValueApplication() : previous_(std::exchange(applyingValues, true)) {}

    ~ValueApplication() {
        applyingValues = previous_;
    }

    private:
    bool previous_;
};

class CaptureSuspension {
    public:
    CaptureSuspension() : previous_(std::move(captureStack)) {
        captureStack.clear();
    }

    ~CaptureSuspension() {
        captureStack = std::move(previous_);
    }

    private:
    std::vector<detail::ViewAnimationState *> previous_;
};

bool isAffine(const ipr::Transform3D &transform) {
    return transform.isFinite() && transform.isAffine();
}

struct AffineComponents {
    double rotation_;
    double scaleX_;
    double scaleY_;
    double shear_;
};

AffineComponents decompose(const ipr::Transform3D &transform) {
    const double scaleX = std::hypot(transform.m11, transform.m12);
    if (scaleX < 1e-12) {
        return {std::atan2(-transform.m21, transform.m22), 0, std::hypot(transform.m21, transform.m22), 0};
    }
    return {
        std::atan2(transform.m12, transform.m11),
        scaleX,
        (transform.m11 * transform.m22 - transform.m12 * transform.m21) / scaleX,
        (transform.m11 * transform.m21 + transform.m12 * transform.m22) / scaleX
    };
}

ipr::Transform3D interpolate(const ipr::Transform3D &from, const ipr::Transform3D &to, double progress) {
    const auto a = decompose(from);
    const auto b = decompose(to);
    const double angle =
        a.rotation_ + std::remainder(b.rotation_ - a.rotation_, 2 * std::numbers::pi) * progress;
    const double scaleX = std::lerp(a.scaleX_, b.scaleX_, progress);
    const double scaleY = std::lerp(a.scaleY_, b.scaleY_, progress);
    const double shear = std::lerp(a.shear_, b.shear_, progress);
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    ipr::Transform3D result;
    result.m11 = c * scaleX;
    result.m12 = s * scaleX;
    result.m21 = c * shear - s * scaleY;
    result.m22 = s * shear + c * scaleY;
    result.m41 = std::lerp(from.m41, to.m41, progress);
    result.m42 = std::lerp(from.m42, to.m42, progress);
    return result;
}

detail::AnimatedValue
interpolate(const detail::AnimatedValue &from, const detail::AnimatedValue &to, double progress) {
    if (progress == 0) {
        return from;
    }
    if (progress == 1) {
        return to;
    }
    return std::visit(
        [&](const auto &a) -> detail::AnimatedValue {
            using T = std::decay_t<decltype(a)>;
            const auto &b = std::get<T>(to);
            if constexpr (std::is_same_v<T, double>) {
                return std::lerp(a, b, progress);
            } else if constexpr (std::is_same_v<T, ipr::Point>) {
                return ipr::Point{std::lerp(a.x, b.x, progress), std::lerp(a.y, b.y, progress)};
            } else if constexpr (std::is_same_v<T, ipr::Rect>) {
                return ipr::Rect{
                    std::lerp(a.origin.x, b.origin.x, progress),
                    std::lerp(a.origin.y, b.origin.y, progress),
                    std::lerp(a.size.width, b.size.width, progress),
                    std::lerp(a.size.height, b.size.height, progress)
                };
            } else if constexpr (std::is_same_v<T, Color>) {
                // Colors are resolved to components before interpolation.
                return progress < 1 ? a : b;
            } else if constexpr (std::is_same_v<T, std::shared_ptr<ipr::LayerContent>>) {
                // An animation of `contents` shows the images' interpolation.
                return ipr::interpolateContents(a, b, progress);
            } else if constexpr (std::is_same_v<T, std::vector<double>>) {
                auto result = b;
                for (size_t index = 0; index < std::min(a.size(), b.size()); ++index) {
                    result[index] = std::lerp(a[index], b[index], progress);
                }
                return result;
            } else if constexpr (std::is_same_v<T, ipr::Color>) {
                const auto channel = [&](float x, float y) {
                    return static_cast<float>(
                        std::clamp(std::lerp(double(x), double(y), progress), 0.0, 1.0)
                    );
                };
                return ipr::Color{
                    channel(a.red, b.red),
                    channel(a.green, b.green),
                    channel(a.blue, b.blue),
                    channel(a.alpha, b.alpha)
                };
            } else {
                return interpolate(a, b, progress);
            }
        },
        from
    );
}

double springProgress(const Spring &spring, double velocity, double time) {
    return spring.value(1.0, velocity, time);
}

std::vector<double> components(const detail::AnimatedValue &value) {
    return std::visit(
        [](const auto &a) -> std::vector<double> {
            using T = std::decay_t<decltype(a)>;
            if constexpr (std::is_same_v<T, double>) {
                return {a};
            } else if constexpr (std::is_same_v<T, ipr::Point>) {
                return {a.x, a.y};
            } else if constexpr (std::is_same_v<T, ipr::Rect>) {
                return {a.origin.x, a.origin.y, a.size.width, a.size.height};
            } else if constexpr (std::is_same_v<T, std::vector<double>>) {
                return a;
            } else if constexpr (std::is_same_v<T, ipr::Color>) {
                return {a.red, a.green, a.blue, a.alpha};
            } else if constexpr (std::is_same_v<T, ipr::Transform3D>) {
                const auto parts = decompose(a);
                return {parts.rotation_, parts.scaleX_, parts.scaleY_, parts.shear_, a.m41, a.m42};
            } else {
                return {};
            }
        },
        value
    );
}

detail::AnimatedValue composed(const detail::AnimatedValue &like, const std::vector<double> &c) {
    return std::visit(
        [&](const auto &a) -> detail::AnimatedValue {
            using T = std::decay_t<decltype(a)>;
            if constexpr (std::is_same_v<T, double>) {
                return c[0];
            } else if constexpr (std::is_same_v<T, ipr::Point>) {
                return ipr::Point{c[0], c[1]};
            } else if constexpr (std::is_same_v<T, ipr::Rect>) {
                return ipr::Rect{c[0], c[1], c[2], c[3]};
            } else if constexpr (std::is_same_v<T, std::vector<double>>) {
                return c;
            } else if constexpr (std::is_same_v<T, ipr::Color>) {
                const auto channel = [](double x) { return static_cast<float>(std::clamp(x, 0.0, 1.0)); };
                return ipr::Color{channel(c[0]), channel(c[1]), channel(c[2]), channel(c[3])};
            } else if constexpr (std::is_same_v<T, ipr::Transform3D>) {
                const double cosine = std::cos(c[0]);
                const double sine = std::sin(c[0]);
                ipr::Transform3D result;
                result.m11 = cosine * c[1];
                result.m12 = sine * c[1];
                result.m21 = cosine * c[3] - sine * c[2];
                result.m22 = sine * c[3] + cosine * c[2];
                result.m41 = c[4];
                result.m42 = c[5];
                return result;
            } else {
                return like;
            }
        },
        like
    );
}

double cubicProgress(CubicTimingCurve curve, double fraction) {
    if (!(fraction > 0)) {
        return 0;
    }
    if (fraction >= 1) {
        return 1;
    }
    const auto bezier = [](double a, double b, double t) {
        const double inverse = 1 - t;
        return 3 * inverse * inverse * t * a + 3 * inverse * t * t * b + t * t * t;
    };
    // Solve x(t)=time; evaluating y(time) would produce the wrong timing curve.
    double low = 0;
    double high = 1;
    for (int i = 0; i < 48; ++i) {
        const double t = (low + high) * 0.5;
        if (bezier(curve.x1, curve.x2, t) < fraction) {
            low = t;
        } else {
            high = t;
        }
    }
    return bezier(curve.y1, curve.y2, (low + high) * 0.5);
}

void validateTime(double time) {
    if (!std::isfinite(time) || time < 0) {
        throw std::invalid_argument("Animation time must be finite and nonnegative");
    }
}
} // namespace

ViewAnimation::ViewAnimation(std::shared_ptr<detail::ViewAnimationState> state) : state_(state) {}

bool ViewAnimation::isRunning() const {
    const auto state = state_.lock();
    return state && state->isRunning();
}

void ViewAnimation::cancel() const {
    if (const auto state = state_.lock()) {
        state->stop(false);
    }
}

void ViewAnimation::finish() const {
    if (const auto state = state_.lock()) {
        state->stop(true);
    }
}

double ViewAnimation::progress(AnimationCurve curve, double fraction) {
    if (!std::isfinite(fraction)) {
        throw std::invalid_argument("Animation fraction must be finite");
    }
    // Standard cubic Bezier control points (x1, y1) and (x2, y2).
    switch (curve) {
        case AnimationCurve::Linear:
            return std::clamp(fraction, 0.0, 1.0);
        case AnimationCurve::EaseInOut:
            return cubicProgress({0.42, 0, 0.58, 1}, fraction);
        case AnimationCurve::EaseIn:
            return cubicProgress({0.42, 0, 1, 1}, fraction);
        case AnimationCurve::EaseOut:
            return cubicProgress({0, 0, 0.58, 1}, fraction);
        case AnimationCurve::Default:
            return cubicProgress({0.25, 0.1, 0.25, 1}, fraction);
    }
    throw std::invalid_argument("Unknown animation curve");
}

AnimationOptions AnimationOptions::withTimingCurve(CubicTimingCurve curve) const {
    if (!(curve.x1 >= 0 && curve.x1 <= 1 && curve.x2 >= 0 && curve.x2 <= 1) || !std::isfinite(curve.y1) ||
        !std::isfinite(curve.y2)) {
        throw std::invalid_argument("A timing curve needs finite control points with x in [0, 1]");
    }
    auto result = *this;
    result.timingCurve_ = curve;
    return result;
}

double AnimationOptions::progress(double fraction) const {
    return timingCurve_ ? cubicProgress(*timingCurve_, fraction) : ViewAnimation::progress(curve_, fraction);
}

ViewAnimation View::animate(
    double duration, const std::function<void()> &animations, ViewAnimation::Completion completion
) {
    return animate(duration, 0, {}, animations, std::move(completion));
}

ViewAnimation View::animate(
    double duration,
    double delay,
    AnimationOptions options,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion
) {
    return ViewAnimation(
        detail::ViewAnimationState::capture(
            duration, delay, options, {}, 0, animations, std::move(completion)
        )
    );
}

ViewAnimation View::animate(
    double duration,
    double delay,
    double dampingRatio,
    double initialSpringVelocity,
    AnimationOptions options,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion
) {
    validateTime(duration);
    if (!std::isfinite(dampingRatio) || dampingRatio < 0 || dampingRatio > 1) {
        throw std::invalid_argument("Animation damping ratio must be in [0, 1]");
    }
    if (!std::isfinite(initialSpringVelocity)) {
        throw std::invalid_argument("Spring velocity must be finite");
    }
    const auto spring = Spring::fromSettlingDuration(duration, dampingRatio, initialSpringVelocity, 0.001);
    return ViewAnimation(
        detail::ViewAnimationState::capture(
            duration, delay, options, spring, initialSpringVelocity, animations, std::move(completion)
        )
    );
}

ViewAnimation View::animateSpring(
    double springDuration,
    double bounce,
    double initialSpringVelocity,
    double delay,
    AnimationOptions options,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion
) {
    validateTime(springDuration);
    if (!std::isfinite(bounce) || bounce <= -1 || bounce >= 1) {
        throw std::invalid_argument("Animation bounce must be in (-1, 1)");
    }
    if (!std::isfinite(initialSpringVelocity)) {
        throw std::invalid_argument("Spring velocity must be finite");
    }
    const Spring spring(std::max(springDuration, 0.001), bounce);
    // Perceptual duration describes the spring, not its physical settling time.
    double settling = spring.settlingDuration(1.0, initialSpringVelocity, 0.001);
    if (!std::isfinite(settling) || settling <= 0) {
        settling = springDuration;
    }
    return ViewAnimation(
        detail::ViewAnimationState::capture(
            springDuration == 0 ? 0 : settling,
            delay,
            options,
            spring,
            initialSpringVelocity,
            animations,
            std::move(completion)
        )
    );
}

ViewAnimation detail_animateInProcess(std::shared_ptr<detail::ViewAnimationState> state) {
    return ViewAnimation(std::move(state));
}

namespace detail {
ViewAnimation animateUsingSpringBehavior(
    SpringAnimationBehavior behavior,
    bool tracking,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion
) {
    // Tracking mode is accepted for API compatibility and currently shares the same spring behavior.
    (void)tracking;
    return detail_animateInProcess(
        ViewAnimationState::captureInProcess(
            behavior.dampingRatio, behavior.response, animations, std::move(completion)
        )
    );
}

ViewAnimation animateUsingSpringWithDampingRatio(
    double dampingRatio,
    double response,
    bool tracking,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion
) {
    // Tracking mode is accepted for API compatibility; smoothing, projection, and retarget impulse are
    // unused.
    (void)tracking;
    return detail_animateInProcess(
        ViewAnimationState::captureInProcess(dampingRatio, response, animations, std::move(completion))
    );
}
} // namespace detail

ViewAnimation View::animateKeyframes(
    double duration,
    double delay,
    AnimationOptions options,
    KeyframeCalculationMode mode,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion
) {
    return ViewAnimation(
        detail::ViewAnimationState::capture(
            duration,
            delay,
            options,
            {},
            0,
            animations,
            std::move(completion),
            detail::ViewAnimationState::KeyframeWindow{},
            mode
        )
    );
}

void View::addKeyframe(double start, double duration, const std::function<void()> &animations) {
    if (!animations || !(start >= 0 && duration >= 0 && start + duration <= 1 + 1e-9)) {
        throw std::invalid_argument(
            "A keyframe needs a changes callback and a start and a duration in [0, 1]"
        );
    }
    detail::ViewAnimationState::keyframe({start, std::min(start + duration, 1.0)}, animations);
}

void View::performWithoutAnimation(const std::function<void()> &changes) {
    detail::ViewAnimationState::withoutAnimation(changes);
}

void View::setCenter(ipr::Point center) {
    const auto lifetime = shared_from_this();
    detail::ViewAnimationState::record(*this, detail::AnimatedProperty::Center, this->center(), center);
    outermostLayer()->setPosition(center);
    detail::ViewAnimationState::presentRunningAnimation(*this, detail::AnimatedProperty::Center);
}

void View::setAlpha(double alpha) {
    const auto lifetime = shared_from_this();
    detail::ViewAnimationState::record(*this, detail::AnimatedProperty::Alpha, this->alpha(), alpha);
    outermostLayer()->setOpacity(alpha);
    detail::ViewAnimationState::presentRunningAnimation(*this, detail::AnimatedProperty::Alpha);
}

// View layer animations cover layout, appearance, and transform properties, excluding `contents`.
bool View::shouldAnimateProperty(AnimatableProperty property) const {
    return property != AnimatableProperty::Contents;
}

void View::setLayerContents(std::shared_ptr<ipr::LayerContent> contents) {
    if (contents == layer_->content() &&
        !detail::ViewAnimationState::targetValue(*this, AnimatableProperty::Contents)) {
        return;
    }
    const auto lifetime = shared_from_this();
    // The action for `contents` animates from the displayed image.
    detail::ViewAnimationState::record(
        *this, detail::AnimatedProperty::Contents, layer_->content(), contents
    );
    layer_->setContent(std::move(contents));
    detail::ViewAnimationState::presentRunningAnimation(*this, detail::AnimatedProperty::Contents);
}

void View::setAnimatableData(std::vector<double> data) {
    const auto lifetime = shared_from_this();
    // Another count of numbers means something else: there is nothing in between.
    const auto change = [&] {
        detail::ViewAnimationState::record(*this, detail::AnimatedProperty::Data, animatableData_, data);
    };
    if (data.size() == animatableData_.size()) {
        change();
    } else {
        detail::ViewAnimationState::withoutAnimation(change);
    }
    animatableData_ = std::move(data);
    animatableDataDidChange();
    detail::ViewAnimationState::presentRunningAnimation(*this, detail::AnimatedProperty::Data);
}

void View::animatableDataDidChange() {}

void View::setBackgroundColor(Color color) {
    const auto lifetime = shared_from_this();
    // An interrupted animation continues from the displayed color, which is fixed; otherwise the
    // animation starts from the previous color and resolves it with the current traits.
    const bool animating =
        std::any_of(propertyAnimations_.begin(), propertyAnimations_.end(), [&](const auto &animation) {
            return animation->affects(*this, detail::AnimatedProperty::BackgroundColor);
        });
    detail::ViewAnimationState::record(
        *this,
        detail::AnimatedProperty::BackgroundColor,
        animating ? Color(layer_->backgroundColor()) : backgroundColor_,
        color
    );
    backgroundColor_ = std::move(color);
    layer_->setBackgroundColor(backgroundColor_.components(traitCollection_));
    detail::ViewAnimationState::presentRunningAnimation(*this, detail::AnimatedProperty::BackgroundColor);
}

namespace detail {
std::shared_ptr<ViewAnimationState> ViewAnimationState::capture(
    double duration,
    double delay,
    AnimationOptions options,
    std::optional<Spring> spring,
    double velocity,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion,
    std::optional<KeyframeWindow> window,
    KeyframeCalculationMode mode
) {
    validateTime(duration);
    validateTime(delay);
    ViewAnimation::progress(options.curve(), 0);
    if (!std::isfinite(velocity) || !animations) {
        throw std::invalid_argument("Animation requires a changes callback and finite velocity");
    }
    auto state = std::make_shared<ViewAnimationState>();
    if (!captureDisabled && !captureStack.empty() && !captureStack.back()->inProcess_) {
        const auto &parent = *captureStack.back();
        if (!options.overridesInheritedDuration()) {
            duration = parent.duration_;
        }
        if (!options.overridesInheritedCurve()) {
            options.inheritCurve(parent.options_);
            spring = parent.spring_;
            velocity = parent.velocity_;
        }
    }
    state->duration_ = duration;
    state->delay_ = delay;
    state->options_ = options;
    state->spring_ = spring;
    state->velocity_ = velocity;
    state->completion_ = std::move(completion);
    state->window_ = window;
    state->mode_ = mode;
    state->capture(animations);
    for (auto &track : state->tracks_) {
        std::stable_sort(track.keyframes_.begin(), track.keyframes_.end(), [](const auto &a, const auto &b) {
            return a.window.start < b.window.start;
        });
    }
    // The model of an additively animated property takes the new value once the block commits: as an
    // animation's target, or, for a block without duration, as a plain change that the running additive
    // animations keep adding to.
    const bool animates = duration != 0 && !state->tracks_.empty();
    for (const auto &track : state->tracks_) {
        const auto view = track.view_.lock();
        if (!track.additive_ || !view) {
            continue;
        }
        const bool othersRun = std::any_of(
            view->propertyAnimations_.begin(), view->propertyAnimations_.end(), [&](const auto &other) {
                return other->running_ && !other->inProcess_ &&
                       std::any_of(other->tracks_.begin(), other->tracks_.end(), [&](const Track &candidate) {
                           return candidate.additive_ && candidate.property_ == track.property_ &&
                                  candidate.view_.lock() == view;
                       });
            }
        );
        if (animates || othersRun) {
            // A change without animation after the block set the property is the model value.
            setAdditiveModel(*view, track.property_, track.model_.value_or(track.to_));
        } else {
            clearAdditiveModel(*view, track.property_);
        }
    }
    if (!animates) {
        state->complete(true);
        return state;
    }
    // Animations start from the scene's current media time when the animation block commits, or at the
    // next display update when no scene clock is available.
    state->start_ = state->mediaTime();
    for (const auto &track : state->tracks_) {
        if (track.additive_) {
            state->applyAdditive(track);
        } else {
            apply(track, track.from_);
        }
        if (const auto view = track.view_.lock()) {
            state->attach(*view);
        }
    }
    return state;
}

void ViewAnimationState::capture(const std::function<void()> &animations) {
    captureStack.push_back(this);
    try {
        animations();
    } catch (...) {
        captureStack.pop_back();
        // Restore supported properties, release captures, and propagate the error.
        for (const auto &track : tracks_) {
            apply(track, track.from_, true);
        }
        running_ = false;
        completion_ = {};
        throw;
    }
    captureStack.pop_back();
}

std::optional<double> ViewAnimationState::mediaTime() const {
    for (const auto &track : tracks_) {
        const auto view = track.view_.lock();
        const auto window = view ? view->window() : nullptr;
        const auto scene = window ? window->windowScene() : nullptr;
        if (const auto now = scene ? scene->currentMediaTime() : std::nullopt) {
            return now;
        }
    }
    return {};
}

void ViewAnimationState::attach(View &view) {
    const auto state = shared_from_this();
    if (std::find(view.propertyAnimations_.begin(), view.propertyAnimations_.end(), state) ==
        view.propertyAnimations_.end()) {
        view.propertyAnimations_.push_back(state);
    }
    view.setNeedsAnimationUpdate();
}

std::shared_ptr<ViewAnimationState> ViewAnimationState::captureDriven(
    double duration,
    AnimationOptions options,
    const std::function<void()> &animations,
    std::function<void(double)> driver,
    ViewAnimation::Completion completion
) {
    auto state = std::make_shared<ViewAnimationState>();
    state->duration_ = duration;
    state->options_ = options;
    state->driver_ = std::move(driver);
    state->completion_ = std::move(completion);
    state->capture(animations);
    state->present(0);
    return state;
}

void ViewAnimationState::present(double progress) {
    const auto lifetime = shared_from_this();
    progress_ = progress;
    const auto tracks = tracks_;
    for (const auto &track : tracks) {
        if (!running_) {
            return;
        }
        apply(track, value(track, progress));
        if (const auto view = track.view_.lock()) {
            attach(*view);
        }
    }
}

void ViewAnimationState::setPaused(bool paused) {
    paused_ = paused;
    for (const auto &track : tracks_) {
        if (const auto view = track.view_.lock(); view && !paused) {
            view->setNeedsAnimationUpdate();
        }
    }
}

void ViewAnimationState::end(std::optional<bool> atEnd) {
    if (!running_) {
        return;
    }
    const auto lifetime = shared_from_this();
    running_ = false;
    for (const auto &track : tracks_) {
        if (atEnd) {
            apply(track, *atEnd ? track.to_ : track.from_, true);
        }
    }
    complete(atEnd.has_value());
}

void ViewAnimationState::keyframe(KeyframeWindow window, const std::function<void()> &animations) {
    if (!isCapturing() || !captureStack.back()->window_) {
        animations();
        return;
    }
    auto *scope = captureStack.back();
    const auto previous = std::exchange(scope->window_, window);
    try {
        animations();
    } catch (...) {
        scope->window_ = previous;
        throw;
    }
    scope->window_ = previous;
}

AnimatedValue ViewAnimationState::value(const Track &track, double progress) const {
    auto from = resolved(track, track.from_);
    if (track.keyframes_.empty()) {
        return interpolate(from, resolved(track, track.to_), progress);
    }
    if (mode_ == KeyframeCalculationMode::Cubic && !components(from).empty()) {
        return cubicValue(track, progress);
    }
    for (const auto &[window, to] : track.keyframes_) {
        if (progress <= window.start && window.start > 0) {
            break;
        }
        if (mode_ == KeyframeCalculationMode::Discrete || progress >= window.end) {
            from = resolved(track, to);
            continue;
        }
        return interpolate(
            from, resolved(track, to), (progress - window.start) / (window.end - window.start)
        );
    }
    return from;
}

AnimatedValue ViewAnimationState::cubicValue(const Track &track, double progress) const {
    // The value rests where a keyframe ends until the next one begins.
    struct Knot {
        double time;
        std::vector<double> value;
    };

    const auto first = resolved(track, track.from_);
    std::vector<Knot> knots{{track.keyframes_.front().window.start, components(first)}};
    for (const auto &[window, to] : track.keyframes_) {
        auto next = components(resolved(track, to));
        const auto &last = knots.back().value;
        if (track.property_ == AnimatedProperty::Transform) {
            next[0] = last[0] + std::remainder(next[0] - last[0], 2 * std::numbers::pi);
        }
        if (window.start > knots.back().time) {
            knots.push_back({window.start, last});
        }
        if (window.end > knots.back().time) {
            knots.push_back({window.end, std::move(next)});
        }
    }
    if (progress <= knots.front().time) {
        return composed(first, knots.front().value);
    }
    if (progress >= knots.back().time) {
        return composed(first, knots.back().value);
    }
    size_t index = 0;
    while (knots[index + 1].time < progress) {
        ++index;
    }
    const auto &a = knots[index];
    const auto &b = knots[index + 1];
    const double length = b.time - a.time;
    const double t = (progress - a.time) / length;
    std::vector<double> result(a.value.size());
    for (size_t component = 0; component < result.size(); ++component) {
        // The slope at a knot is that between its neighbors.
        const auto slope = [&](size_t knot) {
            const auto &before = knots[knot > 0 ? knot - 1 : knot];
            const auto &after = knots[std::min(knot + 1, knots.size() - 1)];
            return (after.value[component] - before.value[component]) / (after.time - before.time);
        };
        const double p = a.value[component];
        const double q = b.value[component];
        const double m = slope(index) * length;
        const double n = slope(index + 1) * length;
        result[component] = p + t * (m + t * (3 * (q - p) - 2 * m - n + t * (2 * (p - q) + m + n)));
    }
    return composed(first, result);
}

bool ViewAnimationState::shouldAnimateAdditively(
    const View &view, AnimatedProperty property, const AnimatedValue &to
) {
    // Bounds, center, affine transforms and the numbers of a view support additive animation.
    switch (property) {
        case AnimatedProperty::Bounds:
        case AnimatedProperty::Center:
        case AnimatedProperty::Data:
            break;
        case AnimatedProperty::Transform:
            if (!isAffine(std::get<ipr::Transform3D>(to))) {
                return false;
            }
            break;
        default:
            return false;
    }
    // …and no running animation of the key path that is not additive or that repeats.
    for (const auto &state : view.propertyAnimations_) {
        if (!state->running_ || state->inProcess_) {
            continue;
        }
        for (const auto &track : state->tracks_) {
            if (track.view_.lock().get() == &view && track.property_ == property &&
                (!track.additive_ || state->options_.repeatCount() != 1 || state->options_.autoreverses())) {
                return false;
            }
        }
    }
    return true;
}

void ViewAnimationState::applyAdditive(const Track &track) const {
    const auto view = track.view_.lock();
    if (!view) {
        return;
    }
    // The model takes the new value, and each additive animation runs from (from − to) to 0;
    // all active additive offsets are summed onto the model value.
    std::vector<const ViewAnimationState *> states;
    for (const auto &state : view->propertyAnimations_) {
        states.push_back(state.get());
    }
    if (std::find(states.begin(), states.end(), this) == states.end()) {
        states.push_back(this);
    }
    const Track *newest = nullptr;
    std::vector<std::pair<const Track *, double>> running;
    for (const auto *state : states) {
        if (!state->running_ || state->inProcess_) {
            continue;
        }
        for (const auto &candidate : state->tracks_) {
            if (candidate.additive_ && candidate.property_ == track.property_ &&
                candidate.view_.lock() == view) {
                newest = &candidate;
                running.emplace_back(&candidate, state->progress_);
            }
        }
    }
    if (!newest) {
        return;
    }
    const auto *model = additiveModel(*view, track.property_);
    const auto modelValue = model ? model->value : newest->to_;
    auto sum = components(modelValue);
    for (const auto &[candidate, progress] : running) {
        const auto from = components(candidate->from_);
        const auto to = components(candidate->to_);
        for (size_t index = 0; index < std::min({sum.size(), from.size(), to.size()}); ++index) {
            double delta = from[index] - to[index];
            if (track.property_ == AnimatedProperty::Transform && index == 0) {
                delta = std::remainder(delta, 2 * std::numbers::pi);
            }
            sum[index] += delta * (1 - progress);
        }
    }
    apply(track, composed(modelValue, sum));
}

void ViewAnimationState::settleAdditive(const Track &track, const AnimatedValue &value, bool finished) const {
    const auto view = track.view_.lock();
    if (!view) {
        return;
    }
    for (const auto &state : view->propertyAnimations_) {
        if (state.get() == this || !state->running_ || state->inProcess_) {
            continue;
        }
        for (const auto &candidate : state->tracks_) {
            if (candidate.additive_ && candidate.property_ == track.property_ &&
                candidate.view_.lock() == view) {
                state->applyAdditive(candidate);
                return;
            }
        }
    }
    // A finished animation leaves the model value; a cancelled one the value it shows.
    const auto *model = additiveModel(*view, track.property_);
    apply(track, model && finished ? model->value : value, true);
    clearAdditiveModel(*view, track.property_);
}

std::shared_ptr<ViewAnimationState> ViewAnimationState::captureInProcess(
    double dampingRatio,
    double response,
    const std::function<void()> &animations,
    ViewAnimation::Completion completion
) {
    if (!animations || !std::isfinite(dampingRatio) || dampingRatio < 0 || !std::isfinite(response) ||
        response < 0) {
        throw std::invalid_argument(
            "A spring behavior needs a changes callback, a finite damping ratio and response"
        );
    }
    auto state = std::make_shared<ViewAnimationState>();
    state->inProcess_ = true;
    state->dampingRatio_ = dampingRatio;
    state->response_ = response;
    state->duration_ = response;
    state->completion_ = std::move(completion);
    state->capture(animations);
    if (response == 0 || state->tracks_.empty()) {
        for (const auto &track : state->tracks_) {
            apply(track, track.to_, true);
        }
        state->complete(true);
        return state;
    }
    state->start_ = state->mediaTime();
    for (auto &track : state->tracks_) {
        state->startInProcessTrack(track, std::move(track.springs_));
        apply(track, track.from_);
        if (const auto view = track.view_.lock()) {
            state->attach(*view);
        }
    }
    return state;
}

void ViewAnimationState::startInProcessTrack(Track &track, std::vector<SpringState> running) {
    const auto view = track.view_.lock();
    const double scale =
        view && view->traitCollection().displayScale > 0 ? view->traitCollection().displayScale : 1;
    const auto pixel = SpringTolerance::pixel(scale);
    switch (track.property_) {
        case AnimatedProperty::Alpha:
        case AnimatedProperty::BackgroundColor:
            track.tolerance_ = SpringTolerance::colorChannel();
            break;
        case AnimatedProperty::Transform:
            track.tolerance_ = pixel;
            track.transformTolerance_ = SpringTolerance::standard();
            break;
        default:
            track.tolerance_ = pixel;
            break;
    }
    const auto from = components(resolved(track, track.from_));
    auto to = components(resolved(track, track.to_));
    if (running.size() != to.size()) {
        running.clear();
        for (const double value : from) {
            running.emplace_back(value);
        }
    }
    if (track.property_ == AnimatedProperty::Transform && !to.empty()) {
        // The shortest turn from the presented rotation.
        const double current = running[0].value();
        to[0] = current + std::remainder(to[0] - current, 2 * std::numbers::pi);
    }
    for (size_t index = 0; index < to.size(); ++index) {
        running[index].retarget(to[index], response_, dampingRatio_);
    }
    track.springs_ = std::move(running);
}

void ViewAnimationState::advanceInProcess(double timestamp) {
    if (!start_) {
        start_ = timestamp;
    }
    const double previous = lastTimestamp_.value_or(*start_);
    lastTimestamp_ = timestamp;
    const double dt = std::max(0.0, timestamp - previous);
    const auto lifetime = shared_from_this();
    std::vector<Track> settled;
    for (auto &track : tracks_) {
        if (track.view_.expired()) {
            continue;
        }
        bool moving = false;
        std::vector<double> presented;
        for (size_t index = 0; index < track.springs_.size(); ++index) {
            const bool rotationOrScale = track.property_ == AnimatedProperty::Transform && index < 4;
            moving |= track.springs_[index].advance(
                dt, rotationOrScale ? track.transformTolerance_ : track.tolerance_
            );
            presented.push_back(track.springs_[index].value());
        }
        if (!running_) {
            return;
        }
        if (moving) {
            apply(track, composed(resolved(track, track.to_), presented));
        } else {
            settled.push_back(track);
        }
    }
    for (const auto &track : settled) {
        apply(track, track.to_, true);
        const auto view = track.view_.lock();
        std::erase_if(tracks_, [&](const Track &candidate) {
            return candidate.view_.lock() == view && candidate.property_ == track.property_;
        });
        // A view none of the remaining tracks animates no longer runs this animation: complete only reaches
        // the views of the tracks left, and a view keeping the settled animation would report pending
        // animations (View::hasPendingAnimations) and keep its host's display updates coming.
        if (view && std::none_of(tracks_.begin(), tracks_.end(), [&](const Track &candidate) {
                return candidate.view_.lock() == view;
            })) {
            std::erase(view->propertyAnimations_, lifetime);
        }
    }
    if (std::none_of(tracks_.begin(), tracks_.end(), [](const Track &track) {
            return !track.view_.expired();
        })) {
        complete(true);
    }
}

void ViewAnimationState::presentRunningAnimation(View &view, AnimatedProperty property) {
    if (applyingValues || !(captureDisabled || captureStack.empty())) {
        return;
    }
    const bool hasAdditiveModel = additiveModel(view, property) != nullptr;
    const auto states = view.propertyAnimations_;
    for (const auto &state : states) {
        if (!state->running_ || state->inProcess_) {
            continue;
        }
        for (const auto &track : state->tracks_) {
            if (track.property_ != property || track.view_.lock().get() != &view) {
                continue;
            }
            if (!track.additive_) {
                apply(track, state->value(track, state->progress_));
                return;
            }
            if (hasAdditiveModel) {
                state->applyAdditive(track);
                return;
            }
        }
    }
}

ViewAnimationState::Layout::Layout(View &view) : previous_(std::exchange(layoutView, &view)) {}

ViewAnimationState::Layout::~Layout() {
    layoutView = previous_;
}

std::shared_ptr<ViewAnimationState>
ViewAnimationState::animationAlongLayout(const View &view, AnimatedProperty property) {
    if (!layoutView || layoutView == &view ||
        (property != AnimatedProperty::Bounds && property != AnimatedProperty::Center)) {
        return nullptr;
    }
    for (const auto &state : layoutView->propertyAnimations_) {
        if (!state->running_ || state->inProcess_ || !state->affects(view, property)) {
            continue;
        }
        if (std::any_of(state->tracks_.begin(), state->tracks_.end(), [](const Track &track) {
                return track.property_ == AnimatedProperty::Bounds &&
                       track.view_.lock().get() == layoutView &&
                       std::get<ipr::Rect>(track.from_).size != std::get<ipr::Rect>(track.to_).size;
            })) {
            return state;
        }
    }
    return nullptr;
}

void ViewAnimationState::record(View &view, AnimatedProperty property, AnimatedValue from, AnimatedValue to) {
    if (applyingValues) {
        return;
    }
    // A property the view does not animate updates immediately even inside an animation scope.
    const bool disabled = captureDisabled || !view.shouldAnimateProperty(property);
    if (!disabled && !captureStack.empty() && property == AnimatedProperty::Transform &&
        (!isAffine(std::get<ipr::Transform3D>(from)) || !isAffine(std::get<ipr::Transform3D>(to)))) {
        throw std::invalid_argument("View animations support finite 2D affine transforms");
    }
    // The layout of a view that changes size places its subviews for the size it has in this frame. One that
    // changes in the same animation already goes to its place for the final size: it would move twice.
    if (const auto state =
            captureDisabled || !captureStack.empty() ? nullptr : animationAlongLayout(view, property)) {
        const bool additive =
            std::any_of(state->tracks_.begin(), state->tracks_.end(), [&](const Track &track) {
                return track.additive_ && track.property_ == property && track.view_.lock().get() == &view;
            });
        if (additive && !additiveModel(view, property)) {
            setAdditiveModel(view, property, *targetValue(view, property));
        }
        if (std::none_of(state->heldLayouts_.begin(), state->heldLayouts_.end(), [](const auto &held) {
                return held.lock().get() == layoutView;
            })) {
            state->heldLayouts_.push_back(layoutView->weak_from_this());
        }
        return;
    }
    if (disabled || captureStack.empty()) {
        bool additiveAnimationStays = false;
        bool animationStays = false;
        for (auto *scope : captureStack) {
            for (auto &track : scope->tracks_) {
                if (track.property_ != property || track.view_.lock().get() != &view) {
                    continue;
                }
                if (track.additive_) {
                    track.model_ = to;
                    additiveAnimationStays = true;
                } else {
                    track.to_ = to;
                    animationStays = true;
                }
            }
        }
        // A running non-additive animation stays active and redirects toward the new model value,
        // interpolating from its recorded start value to the updated target on each frame. In-process
        // springs follow their own rule below.
        for (const auto &state : view.propertyAnimations_) {
            if (!state->running_ || state->inProcess_) {
                continue;
            }
            for (auto &track : state->tracks_) {
                if (!track.additive_ && track.property_ == property && track.view_.lock().get() == &view) {
                    track.to_ = to;
                    if (!track.keyframes_.empty()) {
                        track.keyframes_.back().to = to;
                    }
                    animationStays = true;
                }
            }
        }
        if (animationStays) {
            return;
        }
        const bool running = std::any_of(
            view.propertyAnimations_.begin(), view.propertyAnimations_.end(), [&](const auto &state) {
                return !state->inProcess_ &&
                       std::any_of(state->tracks_.begin(), state->tracks_.end(), [&](const Track &track) {
                           return state->running_ && track.additive_ && track.property_ == property &&
                                  track.view_.lock().get() == &view;
                       });
            }
        );
        if (running) {
            setAdditiveModel(view, property, to);
        }
        if (running || additiveAnimationStays) {
            return;
        }
    }
    const bool inProcessCapture = !disabled && !captureStack.empty() && captureStack.back()->inProcess_;
    const bool standardCapture = !disabled && !captureStack.empty() && !captureStack.back()->inProcess_;
    const bool additive = standardCapture && !captureStack.back()->window_ && !captureStack.back()->driver_ &&
                          shouldAnimateAdditively(view, property, to);
    // The animation starts from the model value, or from the presented value when beginning from the
    // current state.
    if (standardCapture && (additive || !captureStack.back()->options_.beginsFromCurrentState())) {
        if (const auto model = targetValue(view, property)) {
            from = *model;
        }
    }
    std::vector<SpringState> running;
    for (;;) {
        // An additive animation runs beside the running ones; any other replaces them. A completion run
        // by a replacement can start another animation of the property, so the search starts over.
        const auto found = std::find_if(
            view.propertyAnimations_.begin(), view.propertyAnimations_.end(), [&](const auto &state) {
                return state->affects(view, property) && (state->inProcess_ || !additive);
            }
        );
        if (found == view.propertyAnimations_.end()) {
            break;
        }
        const auto state = *found;
        const auto replaced =
            std::find_if(state->tracks_.begin(), state->tracks_.end(), [&](const Track &candidate) {
                return candidate.view_.lock().get() == &view && candidate.property_ == property;
            });
        if (!state->inProcess_ && replaced->additive_) {
            state->stop(false);
            continue;
        }
        if (!state->inProcess_) {
            // Replacing an animation on the same property removes only that track as unfinished while the
            // block's other tracks continue. The block completes when its last track ends, forwarding that
            // track's finished flag.
            state->tracks_.erase(replaced);
            if (std::none_of(state->tracks_.begin(), state->tracks_.end(), [&](const Track &candidate) {
                    return candidate.view_.lock().get() == &view;
                })) {
                std::erase(view.propertyAnimations_, state);
            }
            if (state->tracks_.empty()) {
                state->complete(false);
            }
            continue;
        }
        // An in-process spring hands its state to the new in-process animation of the property; any
        // other change ends that spring alone, leaving the animation's other properties running.
        const auto track =
            std::find_if(state->tracks_.begin(), state->tracks_.end(), [&](const Track &candidate) {
                return candidate.view_.lock().get() == &view && candidate.property_ == property;
            });
        if (inProcessCapture) {
            running = std::move(track->springs_);
        }
        state->tracks_.erase(track);
        if (std::none_of(state->tracks_.begin(), state->tracks_.end(), [&](const Track &candidate) {
                return candidate.view_.lock().get() == &view;
            })) {
            std::erase(view.propertyAnimations_, state);
        }
        if (state->tracks_.empty()) {
            state->complete(true);
        }
    }
    // The innermost explicit scope owns overlapping properties. Preserve the
    // original displayed value when a nested scope takes over a parent's track.
    for (size_t i = 0; i < captureStack.size() && (disabled || i + 1 < captureStack.size()); ++i) {
        auto &tracks = captureStack[i]->tracks_;
        for (const auto &track : tracks) {
            if (track.view_.lock().get() == &view && track.property_ == property) {
                from = track.from_;
            }
        }
        std::erase_if(tracks, [&](const Track &track) {
            return track.view_.lock().get() == &view && track.property_ == property;
        });
    }
    if (captureStack.empty() || disabled) {
        return;
    }
    auto &tracks = captureStack.back()->tracks_;
    const auto &window = captureStack.back()->window_;
    for (auto &track : tracks) {
        if (track.view_.lock().get() == &view && track.property_ == property) {
            if (window && !track.keyframes_.empty() && track.keyframes_.back().window == *window) {
                track.keyframes_.back().to = to;
            } else if (window) {
                track.keyframes_.push_back({*window, to});
            }
            track.to_ = std::move(to);
            return;
        }
    }
    std::vector<Keyframe> keyframes;
    if (window) {
        keyframes.push_back({*window, to});
    }
    tracks.push_back({view.shared_from_this(), property, std::move(from), std::move(to), std::move(running)});
    tracks.back().additive_ = additive;
    tracks.back().keyframes_ = std::move(keyframes);
}

void ViewAnimationState::withoutAnimation(const std::function<void()> &changes) {
    const bool previous = std::exchange(captureDisabled, true);
    try {
        if (changes) {
            changes();
        }
    } catch (...) {
        captureDisabled = previous;
        throw;
    }
    captureDisabled = previous;
}

bool ViewAnimationState::isCapturing() {
    return !captureDisabled && !captureStack.empty();
}

bool ViewAnimationState::areAnimationsEnabled() {
    return !captureDisabled;
}

double ViewAnimationState::currentAnimationDuration() {
    return isCapturing() ? captureStack.back()->duration_ : 0;
}

std::function<double(double)> ViewAnimationState::currentAnimationCurve() {
    if (currentAnimationDuration() <= 0) {
        return {};
    }
    const auto &state = *captureStack.back();
    return [spring = state.spring_,
            velocity = state.velocity_,
            options = state.options_,
            delay = state.delay_,
            duration = state.duration_](double time) {
        const double elapsed = time - delay;
        return elapsed <= 0          ? 0
               : elapsed >= duration ? 1
               : spring              ? springProgress(*spring, velocity, elapsed)
                                     : options.progress(elapsed / duration);
    };
}

std::optional<AnimatedValue> ViewAnimationState::targetValue(const View &view, AnimatedProperty property) {
    // What the block being captured gave the property goes before what is running: a layout within the block
    // may go by the frame that it has just set.
    for (const auto *state : std::views::reverse(captureStack)) {
        for (const auto &track : state->tracks_) {
            if (track.property_ == property && track.view_.lock().get() == &view) {
                return track.to_;
            }
        }
    }
    // The newest running animation's target, or the model value of an additively animated property.
    if (const auto *model = additiveModel(view, property)) {
        return model->value;
    }
    std::optional<AnimatedValue> result;
    for (const auto &state : view.propertyAnimations_) {
        if (!state->running_) {
            continue;
        }
        for (const auto &track : state->tracks_) {
            if (track.property_ == property && track.view_.lock().get() == &view) {
                result = track.to_;
            }
        }
    }
    return result;
}

std::optional<ipr::Rect> ViewAnimationState::targetBounds(const View &view) {
    const auto target = targetValue(view, AnimatedProperty::Bounds);
    return target ? std::optional(std::get<ipr::Rect>(*target)) : std::nullopt;
}

ipr::Rect ViewAnimationState::finalBounds(const View &view) {
    return targetBounds(view).value_or(view.bounds());
}

ipr::Point ViewAnimationState::finalCenter(const View &view) {
    const auto target = targetValue(view, AnimatedProperty::Center);
    return target ? std::get<ipr::Point>(*target) : view.center();
}

AnimatedValue ViewAnimationState::resolved(const Track &track, const AnimatedValue &value) {
    const auto color = std::get_if<Color>(&value);
    const auto view = track.view_.lock();
    return color && view ? AnimatedValue(color->components(view->traitCollection())) : value;
}

void ViewAnimationState::apply(const Track &track, const AnimatedValue &value, bool updatesModel) {
    const auto view = track.view_.lock();
    if (!view) {
        return;
    }
    ValueApplication application;
    switch (track.property_) {
        case AnimatedProperty::Bounds:
            view->setBounds(std::get<ipr::Rect>(value));
            break;
        case AnimatedProperty::Center:
            view->setCenter(std::get<ipr::Point>(value));
            break;
        case AnimatedProperty::Alpha:
            view->setAlpha(std::clamp(std::get<double>(value), 0.0, 1.0));
            break;
        case AnimatedProperty::BackgroundColor:
            // Animation frames change the displayed fill; the view keeps the color it was given
            // unless an animation restores its previous color.
            if (const auto color = std::get_if<Color>(&value)) {
                if (updatesModel) {
                    view->backgroundColor_ = *color;
                }
                view->layer_->setBackgroundColor(color->components(view->traitCollection()));
            } else {
                view->layer_->setBackgroundColor(std::get<ipr::Color>(value));
            }
            break;
        case AnimatedProperty::Transform:
            view->setTransform(std::get<ipr::Transform3D>(value));
            break;
        case AnimatedProperty::Contents:
            view->layer_->setContent(std::get<std::shared_ptr<ipr::LayerContent>>(value));
            break;
        case AnimatedProperty::Data:
            view->setAnimatableData(std::get<std::vector<double>>(value));
            break;
    }
}

bool ViewAnimationState::affects(const View &view, AnimatedProperty property) const {
    return running_ && std::any_of(tracks_.begin(), tracks_.end(), [&](const Track &track) {
               return track.view_.lock().get() == &view && track.property_ == property;
           });
}

bool ViewAnimationState::isRunning() const {
    return running_;
}

void ViewAnimationState::advance(double timestamp) {
    if (!running_ || !std::isfinite(timestamp) || (lastTimestamp_ && timestamp <= *lastTimestamp_)) {
        return;
    }
    if (driver_) {
        if (!paused_) {
            const auto driver = driver_;
            driver(timestamp);
        }
        return;
    }
    if (inProcess_) {
        advanceInProcess(timestamp);
        return;
    }
    lastTimestamp_ = timestamp;
    if (!start_) {
        start_ = timestamp;
    }
    const double elapsed = timestamp - *start_ - delay_;
    if (elapsed < 0) {
        return;
    }
    const double cycle = duration_ * (options_.autoreverses() ? 2 : 1);
    if (options_.repeatCount() != 0 && elapsed >= cycle * options_.repeatCount()) {
        stop(true);
        return;
    }
    double time = std::fmod(elapsed, cycle);
    if (options_.autoreverses() && time > duration_) {
        time = cycle - time;
    }
    const double progress =
        spring_ ? springProgress(*spring_, velocity_, time) : options_.progress(time / duration_);
    progress_ = progress;
    const auto tracks = tracks_;
    bool hasTarget = false;
    for (const auto &track : tracks) {
        if (!running_) {
            return;
        }
        if (!track.view_.expired()) {
            hasTarget = true;
            if (track.additive_) {
                applyAdditive(track);
            } else {
                apply(track, value(track, progress));
            }
        }
    }
    if (!hasTarget) {
        complete(false);
    }
}

void ViewAnimationState::stop(bool finished) {
    if (!running_) {
        return;
    }
    const auto lifetime = shared_from_this();
    running_ = false;
    for (const auto &track : tracks_) {
        if (track.additive_) {
            // An ended additive animation's offset leaves the sum; a cancelled one leaves the property
            // where it is when no other additive animation of it runs.
            AnimatedValue displayed = track.to_;
            if (!finished) {
                if (const auto view = track.view_.lock()) {
                    switch (track.property_) {
                        case AnimatedProperty::Bounds:
                            displayed = view->bounds();
                            break;
                        case AnimatedProperty::Center:
                            displayed = view->center();
                            break;
                        case AnimatedProperty::Data:
                            displayed = view->animatableData_;
                            break;
                        default:
                            displayed = view->transform();
                            break;
                    }
                }
            }
            settleAdditive(track, displayed, finished);
        } else if (finished) {
            // The layer keeps the model value the setter gave it; once the animation is removed the
            // property shows it, an autoreversing animation's included.
            apply(track, track.to_);
        }
    }
    complete(finished);
}

void ViewAnimationState::viewWasDestroyed() {
    // The tracks of a view that is gone are skipped, not erased here: this may run while they advance.
    if (std::all_of(tracks_.begin(), tracks_.end(), [](const Track &track) {
            return track.view_.expired();
        })) {
        stop(false);
    }
}

void ViewAnimationState::complete(bool finished) {
    running_ = false;
    const auto lifetime = shared_from_this();
    for (const auto &track : tracks_) {
        if (const auto view = track.view_.lock()) {
            std::erase(view->propertyAnimations_, lifetime);
        }
    }
    tracks_.clear();
    for (const auto &held : std::exchange(heldLayouts_, {})) {
        if (const auto view = held.lock()) {
            view->setNeedsLayout();
        }
    }
    auto completion = std::move(completion_);
    if (completion) {
        CaptureSuspension suspension;
        completion(finished);
    }
}
} // namespace detail
} // namespace uiui
