//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/ImageView/Internal/SymbolEffectPlayer.h"
#include "Source/Images/Internal/SymbolImage.h"
#include "Source/Views/ImageView/Internal/ImageContentLayout.h"
#include "UiUi/Animation/ViewAnimation/ViewAnimation.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace uiui::detail {
namespace {
constexpr double pi = std::numbers::pi;
// Apple's effects as they look, not measured.
constexpr double growth = 0.2;
constexpr double riseDuration = 0.16;
constexpr double bounceDuration = 0.9;
constexpr double wiggleDuration = 0.9;
constexpr double wiggleAngle = 14 * pi / 180;
constexpr double wiggleDistance = 0.12;
constexpr double turnDuration = 1.4;
constexpr double breathDuration = 2.4;
constexpr double pulseDuration = 2;
constexpr double partDuration = 0.3;
constexpr double dimmed = 0.3;
constexpr double heldScale = 0.15;

double ease(double fraction) {
    return ViewAnimation::progress(AnimationCurve::EaseInOut, std::clamp(fraction, 0.0, 1.0));
}

void call(SymbolEffectPlayer::Completion &completion, bool finished) {
    if (const auto last = std::exchange(completion, nullptr)) {
        last(finished);
    }
}
} // namespace

SymbolEffectPlayer::~SymbolEffectPlayer() = default;

void SymbolEffectPlayer::add(
    const SymbolEffect &effect, const SymbolEffectOptions &options, bool animated, Completion completion
) {
    using Kind = SymbolEffect::Kind;
    const bool grows = effect.direction == SymbolEffectDirection::Up;
    const double speed = std::max(options.speed, 0.01);
    if (effect.kind == Kind::Appear || effect.kind == Kind::Disappear) {
        const bool appears = effect.kind == Kind::Appear;
        call(presenceCompletion_, false);
        // Growing, it comes from a smaller size or leaves to a larger one.
        absentScale_ = grows == appears ? 0.5 : 1.5;
        if (appears) {
            presence_.snap(0);
        }
        presence_.retarget(appears ? 1 : 0, 0.4 / speed, 0.85);
        presenceCompletion_ = std::move(completion);
        if (!animated) {
            presence_.snap(presence_.target());
            call(presenceCompletion_, true);
        }
        return;
    }
    if (effect.kind == Kind::Scale) {
        call(scaleCompletion_, false);
        scale_.retarget(grows ? 1 + heldScale : 1 - heldScale, 0.35 / speed, 0.7);
        scaleCompletion_ = std::move(completion);
        if (!animated) {
            scale_.snap(scale_.target());
            call(scaleCompletion_, true);
        }
        return;
    }
    const bool once = effect.kind == Kind::Bounce || effect.kind == Kind::Wiggle;
    Playing next{effect, options, options.repeatCount.value_or(once ? 1 : 0), 0, std::move(completion)};
    next.options.speed = speed;
    const auto same = std::ranges::find_if(playing_, [&](const Playing &playing) {
        return playing.effect.kind == effect.kind;
    });
    if (same == playing_.end()) {
        playing_.push_back(std::move(next));
        return;
    }
    auto replaced = std::exchange(*same, std::move(next));
    call(replaced.completion, false);
}

void SymbolEffectPlayer::remove(SymbolEffect::Kind kind, bool animated) {
    using Kind = SymbolEffect::Kind;
    if (kind == Kind::Appear || kind == Kind::Disappear) {
        presence_.setTarget(1);
        if (!animated) {
            presence_.snap(1);
        }
        return;
    }
    if (kind == Kind::Scale) {
        scale_.setTarget(1);
        if (!animated) {
            scale_.snap(1);
        }
        return;
    }
    for (auto &playing : playing_) {
        if (playing.effect.kind == kind) {
            const double length = cycle(playing) + playing.options.repeatDelay;
            playing.count = static_cast<unsigned>(playing.time / length) + 1;
            playing.time = animated ? playing.time : length * playing.count;
        }
    }
}

void SymbolEffectPlayer::removeAll(bool animated) {
    remove(SymbolEffect::Kind::Appear, animated);
    remove(SymbolEffect::Kind::Scale, animated);
    for (const auto kind : {
             SymbolEffect::Kind::Bounce,
             SymbolEffect::Kind::Pulse,
             SymbolEffect::Kind::VariableColor,
             SymbolEffect::Kind::Wiggle,
             SymbolEffect::Kind::Breathe,
             SymbolEffect::Kind::Rotate,
         }) {
        remove(kind, animated);
    }
}

void SymbolEffectPlayer::replace(
    SymbolReplaceTransition transition, const SymbolEffectOptions &options, Completion completion
) {
    if (replacement_) {
        if (replacement_->previous.layer) {
            replacement_->previous.layer->removeFromSuperlayer();
        }
        call(replacement_->completion, false);
    }
    replacement_ = {
        transition, std::max(options.speed, 0.01), std::exchange(drawing_, {}), 0, std::move(completion)
    };
}

bool SymbolEffectPlayer::isIdle() const {
    return playing_.empty() && !replacement_ && !presence_.isRunning() && !scale_.isRunning() &&
           presence_.value() == 1 && scale_.value() == 1;
}

void SymbolEffectPlayer::show(
    ipr::Layer &owner, const std::shared_ptr<const Image> &image, const Layout &layout
) {
    size_ = owner.bounds().size;
    if (drawing_.layer) {
        drawing_.layer->removeFromSuperlayer();
    }
    drawing_ = {std::make_shared<ipr::Layer>(), {}, 0};
    owner.addSublayer(drawing_.layer);
    if (image) {
        SymbolImageDescription::Parts parts;
        if (std::ranges::any_of(playing_, [](const Playing &playing) {
                return playing.effect.kind == SymbolEffect::Kind::VariableColor;
            })) {
            parts = SymbolImageDescription::parts(*image);
        }
        if (parts.images.empty()) {
            parts.images = {image};
        }
        drawing_.fixed = parts.fixed;
        for (const auto &part : parts.images) {
            const auto laidOut = layout(part);
            auto layer = std::make_shared<ipr::Layer>();
            layer->setContentGravity(owner.contentGravity());
            layer->setAllowsEdgeAntialiasing(true);
            if (laidOut.hasContents()) {
                layer->setContent(laidOut.contents());
                layer->setContentTransform(laidOut.contentsTransform());
            }
            drawing_.layer->addSublayer(layer);
            drawing_.parts.push_back(std::move(layer));
        }
    }
    apply();
}

void SymbolEffectPlayer::removeLayers() {
    if (drawing_.layer) {
        drawing_.layer->removeFromSuperlayer();
    }
    drawing_ = {};
    timestamp_.reset();
}

double SymbolEffectPlayer::cycle(const Playing &playing) const {
    switch (playing.effect.kind) {
        case SymbolEffect::Kind::Bounce:
            return bounceDuration;
        case SymbolEffect::Kind::Wiggle:
            return wiggleDuration;
        case SymbolEffect::Kind::Rotate:
            return turnDuration;
        case SymbolEffect::Kind::Breathe:
            return breathDuration;
        case SymbolEffect::Kind::VariableColor: {
            const size_t count =
                std::max<size_t>(drawing_.parts.size() - std::min(drawing_.fixed, drawing_.parts.size()), 1);
            // A symbol in one piece fades as a whole.
            if (count == 1) {
                return pulseDuration;
            }
            // The parts, and a rest with all or none of them lit.
            const double steps = static_cast<double>(count) + 1;
            return partDuration * (playing.effect.reversing ? 2 * steps - 2 : steps);
        }
        default:
            return pulseDuration;
    }
}

double SymbolEffectPlayer::partOpacity(const Playing &playing, size_t index, size_t count) const {
    const auto &effect = playing.effect;
    const double unlit = effect.hidesInactiveParts ? 0 : dimmed;
    const double length = cycle(playing);
    double time = std::fmod(playing.time, length + playing.options.repeatDelay);
    if (count == 1) {
        return std::lerp(1, unlit, (1 - std::cos(2 * pi * std::min(time / length, 1.0))) / 2);
    }
    // The light is over part 0 at 0, over part 1 at 1, and past the last one at the end.
    double position = std::min(time, length) / partDuration;
    if (effect.reversing && position > static_cast<double>(count)) {
        position = 2 * static_cast<double>(count) - position;
    }
    const auto part = static_cast<double>(index);
    double lit = 0;
    if (effect.cumulative) {
        lit = std::clamp(position - part + 0.5, 0.0, 1.0);
        if (!effect.reversing) {
            // They all go out together.
            lit *= std::clamp((static_cast<double>(count) + 1 - position) * 2, 0.0, 1.0);
        }
    } else {
        lit = std::clamp(1.25 - std::abs(position - part - 0.5), 0.0, 1.0);
    }
    return std::lerp(unlit, 1, lit);
}

void SymbolEffectPlayer::pose(const Playing &playing, Pose &pose) const {
    const auto &effect = playing.effect;
    const double length = cycle(playing);
    const double time = std::fmod(playing.time, length + playing.options.repeatDelay);
    if (time > length) {
        return;
    }
    const double fraction = time / length;
    switch (effect.kind) {
        case SymbolEffect::Kind::Bounce: {
            const double sign = effect.direction == SymbolEffectDirection::Up ? 1 : -1;
            static const auto spring = Spring::fromResponse(0.34, 0.42);
            const double amount = time < riseDuration ? ease(time / riseDuration)
                                                      : 1 - spring.value(1.0, 0.0, time - riseDuration);
            pose.scale *= 1 + sign * growth * amount;
            break;
        }
        case SymbolEffect::Kind::Wiggle: {
            const double swing = std::sin(fraction * 3 * 2 * pi) * std::pow(1 - fraction, 1.2);
            using Wiggle = SymbolEffect::Wiggle;
            switch (effect.wiggleDirection) {
                case Wiggle::Clockwise:
                    pose.angle += swing * wiggleAngle;
                    break;
                case Wiggle::CounterClockwise:
                    pose.angle -= swing * wiggleAngle;
                    break;
                case Wiggle::Left:
                    pose.x -= swing * wiggleDistance;
                    break;
                case Wiggle::Right:
                    pose.x += swing * wiggleDistance;
                    break;
                case Wiggle::Up:
                    pose.y -= swing * wiggleDistance;
                    break;
                case Wiggle::Down:
                    pose.y += swing * wiggleDistance;
                    break;
            }
            break;
        }
        case SymbolEffect::Kind::Rotate: {
            // Turn after turn it does not slow down.
            const double turned = playing.count == 1 ? ease(fraction) : fraction;
            pose.angle += (effect.clockwise ? 2 : -2) * pi * turned;
            break;
        }
        case SymbolEffect::Kind::Breathe: {
            const double breath = (1 - std::cos(2 * pi * fraction)) / 2;
            pose.scale *= 1 + 0.12 * breath;
            if (effect.pulses) {
                pose.opacity *= 1 - 0.5 * (1 - breath);
            }
            break;
        }
        case SymbolEffect::Kind::Pulse:
            pose.opacity *= std::lerp(1, dimmed, (1 - std::cos(2 * pi * fraction)) / 2);
            break;
        default:
            break;
    }
}

void SymbolEffectPlayer::apply() {
    const auto place = [this](const Drawing &drawing, const Pose &pose) {
        if (!drawing.layer) {
            return;
        }
        const ipr::Rect bounds{0, 0, size_.width, size_.height};
        const ipr::Point center{size_.width / 2, size_.height / 2};
        for (const auto &part : drawing.parts) {
            part->setBounds(bounds);
            part->setPosition(center);
        }
        drawing.layer->setBounds(bounds);
        drawing.layer->setPosition({center.x + pose.x * size_.height, center.y + pose.y * size_.height});
        drawing.layer->setOpacity(std::clamp(pose.opacity, 0.0, 1.0));
        const double scale = std::max(pose.scale, 0.001);
        const double cosine = std::cos(pose.angle) * scale;
        const double sine = std::sin(pose.angle) * scale;
        ipr::Transform3D transform;
        transform.m11 = cosine;
        transform.m12 = sine;
        transform.m21 = -sine;
        transform.m22 = cosine;
        drawing.layer->setTransform(transform);
    };
    Pose shown;
    for (const auto &playing : playing_) {
        pose(playing, shown);
    }
    const double presence = presence_.value();
    shown.scale *= scale_.value() * std::lerp(absentScale_, 1, presence);
    shown.opacity *= presence;
    if (replacement_) {
        const auto transition = replacement_->transition;
        const double time = replacement_->time;
        Pose leaving = shown;
        const double left = std::clamp(time / 0.16, 0.0, 1.0);
        leaving.scale *= std::lerp(1, transition == SymbolReplaceTransition::UpUp ? 1.4 : 0.5, ease(left));
        leaving.opacity *= transition == SymbolReplaceTransition::OffUp ? 0 : 1 - left;
        place(replacement_->previous, leaving);
        const double wait = transition == SymbolReplaceTransition::OffUp ? 0 : 0.1;
        static const auto spring = Spring::fromResponse(0.36, 0.68);
        const double arrived = time > wait ? spring.value(1.0, 0.0, time - wait) : 0;
        shown.scale *= std::lerp(0.5, 1, arrived);
        shown.opacity *= std::clamp((time - wait) / 0.14, 0.0, 1.0);
    }
    place(drawing_, shown);
    for (size_t index = 0; index < drawing_.parts.size(); ++index) {
        double opacity = 1;
        for (const auto &playing : playing_) {
            if (playing.effect.kind == SymbolEffect::Kind::VariableColor && index >= drawing_.fixed) {
                opacity *=
                    partOpacity(playing, index - drawing_.fixed, drawing_.parts.size() - drawing_.fixed);
            }
        }
        drawing_.parts[index]->setOpacity(opacity);
    }
}

bool SymbolEffectPlayer::advance(double timestamp) {
    const double elapsed = timestamp_ ? std::max(0.0, timestamp - *timestamp_) : 0;
    timestamp_ = timestamp;
    std::vector<Completion> completions;
    const auto finish = [&](Completion &completion) {
        completions.push_back(std::exchange(completion, nullptr));
    };
    if (!presence_.advance(elapsed, SpringTolerance::standard())) {
        finish(presenceCompletion_);
    }
    if (!scale_.advance(elapsed, SpringTolerance::standard())) {
        finish(scaleCompletion_);
    }
    for (auto &playing : playing_) {
        playing.time += elapsed * playing.options.speed;
    }
    std::erase_if(playing_, [&](Playing &playing) {
        const double length = cycle(playing) + playing.options.repeatDelay;
        const bool ends =
            playing.count > 0 && playing.time >= length * playing.count - playing.options.repeatDelay;
        if (ends) {
            finish(playing.completion);
        }
        return ends;
    });
    if (replacement_) {
        replacement_->time += elapsed * replacement_->speed;
        if (replacement_->time >= 0.9) {
            if (replacement_->previous.layer) {
                replacement_->previous.layer->removeFromSuperlayer();
            }
            finish(replacement_->completion);
            replacement_.reset();
        }
    }
    apply();
    // A completion may add another effect.
    for (auto &completion : completions) {
        call(completion, true);
    }
    return !playing_.empty() || replacement_ || presence_.isRunning() || scale_.isRunning();
}
} // namespace uiui::detail
