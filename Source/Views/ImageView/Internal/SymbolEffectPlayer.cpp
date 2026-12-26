//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/ImageView/Internal/SymbolEffectPlayer.h"
#include "Source/Images/Internal/SymbolImage.h"
#include "Source/Views/ImageView/Internal/ImageContentLayout.h"
#include "Morphglass/Animation/Animation.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <span>

namespace morphglass::detail {
namespace {
constexpr double pi = std::numbers::pi;
// Apple's effects, measured from SwiftUI in iOS 27.
constexpr double pulseDuration = 2;
constexpr double breathDuration = 3;
constexpr double breathGrowth = 0.2;
constexpr double dimmed = 0.3;
constexpr double swapDuration = 0.25;
constexpr double largerScale = 1.25;
constexpr double smallerScale = 0.5;
// Of a symbol that comes from a smaller size.
constexpr double smallScale = 0.75;
// One part lights in this time, while another one goes out.
constexpr double partDuration = 1.0 / 3;

struct Key {
    double time;
    double value;
};

// Out of its size, and into it.
constexpr std::array bounceKeys{Key{0, 0}, Key{0.22, 0.25}, Key{0.44, -0.09}, Key{0.66, 0}};
constexpr std::array bounceDownKeys{Key{0, 0}, Key{0.22, -0.25}, Key{0.44, 0.108}, Key{0.66, 0}};
// In sizes of the font.
constexpr std::array shiftKeys{
    Key{0, 0}, Key{0.167, 0.06}, Key{0.333, -0.04}, Key{0.5, 0.03}, Key{0.667, -0.025}, Key{0.917, 0}
};
constexpr std::array swingKeys{
    Key{0, 0},
    Key{0.167, 10 * pi / 180},
    Key{0.333, -8 * pi / 180},
    Key{0.5, 6 * pi / 180},
    Key{0.667, -5 * pi / 180},
    Key{0.917, 0}
};

// Slow at both ends.
double ease(double fraction) {
    return (1 - std::cos(pi * std::clamp(fraction, 0.0, 1.0))) / 2;
}

// There at the middle, and back at the end.
double there(double fraction) {
    return ease(1 - std::abs(1 - 2 * std::clamp(fraction, 0.0, 1.0)));
}

double keyed(std::span<const Key> keys, double time) {
    for (size_t next = 1; next < keys.size(); ++next) {
        const auto &from = keys[next - 1];
        const auto &to = keys[next];
        if (time < to.time) {
            return std::lerp(from.value, to.value, ease((time - from.time) / (to.time - from.time)));
        }
    }
    return keys.back().value;
}

const Spring turn = Spring::fromResponse(2.2, 0.9);
constexpr double turnDuration = 2.6;
// Turn after turn it only speeds up in the first one and slows down in the last.
constexpr double steadyTurn = 2;
constexpr double firstTurn = 2.5;

double steadyTurns(double time, unsigned count) {
    // It leaves the first turn as fast as it goes on.
    static const auto starting = AnimationOptions().withTimingCurve({0.3, 0, 0.8, 0.75});
    const auto turned = [](double time) {
        return time < firstTurn ? starting.progress(time / firstTurn) : 1 + (time - firstTurn) / steadyTurn;
    };
    const double whole = 2 * firstTurn + (count - 2.0) * steadyTurn;
    return count > 0 && time > whole - firstTurn ? count - turned(std::max(0.0, whole - time)) : turned(time);
}

// One symbol leaves growing while the next one comes growing.
constexpr double upUpWait = 0.16;
constexpr double upUpDuration = 0.325;

// Whether a part is lit after a number of steps of a cycle, which begins and ends the same.
struct Lights {
    size_t count;
    bool cumulative;
    bool reversing;

    // Those of a symbol in one piece go out as they do with nothing to come back to.
    bool swings() const {
        return reversing && !cumulative && count > 1;
    }

    size_t period() const {
        return swings() ? 2 * (count - 1) : !cumulative ? count + 2 : reversing ? 2 * count + 2 : count + 3;
    }

    bool isLit(size_t part, size_t step) const {
        if (swings()) {
            return part == (step < count ? step : 2 * (count - 1) - step);
        }
        // A rest comes first.
        const size_t lit = step - std::min<size_t>(step, 1);
        if (!cumulative) {
            return part + 1 == lit;
        }
        // All of them stay for a step before they go out, together or as they came.
        return step <= count + 2 ? part < lit : part + step < 2 * count + 2 && reversing;
    }
};

void call(SymbolEffectPlayer::Completion &completion, bool finished) {
    if (const auto last = std::exchange(completion, nullptr)) {
        last(finished);
    }
}
} // namespace

SymbolEffectPlayer::~SymbolEffectPlayer() = default;

bool SymbolEffectPlayer::turnsSteadily(const Playing &playing) {
    return playing.effect.kind == SymbolEffect::Kind::Rotate && playing.count != 1 &&
           playing.options.repeatDelay == 0;
}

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
        absentScale_ = grows == appears ? smallScale : largerScale;
        if (appears) {
            presence_.go(0, speed, false);
        }
        presence_.go(appears ? 1 : 0, speed, animated);
        presenceCompletion_ = std::move(completion);
        if (!animated) {
            call(presenceCompletion_, true);
        }
        return;
    }
    if (effect.kind == Kind::Scale) {
        call(scaleCompletion_, false);
        scale_.go(grows ? largerScale : smallerScale, speed, animated);
        scaleCompletion_ = std::move(completion);
        if (!animated) {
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

double SymbolEffectPlayer::Moving::value() const {
    return isRunning()
               ? std::lerp(from, to, ViewAnimation::progress(AnimationCurve::Default, time / duration))
               : to;
}

double SymbolEffectPlayer::Moving::faded() const {
    return isRunning() ? std::lerp(from, to, ease(time / duration)) : to;
}

void SymbolEffectPlayer::Moving::go(double target, double speed, bool animated) {
    *this = {value(), target, animated ? swapDuration / speed : 0, 0};
}

void SymbolEffectPlayer::remove(SymbolEffect::Kind kind, bool animated) {
    using Kind = SymbolEffect::Kind;
    if (kind == Kind::Appear || kind == Kind::Disappear) {
        presence_.go(1, 1, animated);
        return;
    }
    if (kind == Kind::Scale) {
        scale_.go(1, 1, animated);
        return;
    }
    for (auto &playing : playing_) {
        if (playing.effect.kind != kind) {
            continue;
        }
        if (!animated) {
            playing.count = 1;
            playing.time = length(playing);
        } else if (turnsSteadily(playing)) {
            // It slows down in the turn after this one.
            const auto turned = static_cast<unsigned>(steadyTurns(playing.time, playing.count));
            playing.count = playing.count > 0 ? std::min(playing.count, turned + 2) : turned + 2;
        } else {
            const double time = playing.time / (cycle(playing) + playing.options.repeatDelay);
            playing.count = static_cast<unsigned>(time) + 1;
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
           presence_.to == 1 && scale_.to == 1;
}

void SymbolEffectPlayer::show(
    lightmorph::Layer &owner, const std::shared_ptr<const Image> &image, const Layout &layout
) {
    size_ = owner.bounds().size;
    if (drawing_.layer) {
        drawing_.layer->removeFromSuperlayer();
    }
    drawing_ = {std::make_shared<lightmorph::Layer>(), {}, 0};
    owner.addSublayer(drawing_.layer);
    if (image) {
        const auto configuration = image->symbolConfiguration();
        fontSize_ = configuration ? configuration->pointSize.value_or(size_.height) : size_.height;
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
            auto layer = std::make_shared<lightmorph::Layer>();
            layer->setContentGravity(owner.contentGravity());
            layer->setAllowsEdgeAntialiasing(true);
            if (laidOut.hasContents()) {
                laidOut.applyTo(*layer);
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

size_t SymbolEffectPlayer::partCount() const {
    return std::max<size_t>(drawing_.parts.size() - std::min(drawing_.fixed, drawing_.parts.size()), 1);
}

double SymbolEffectPlayer::cycle(const Playing &playing) const {
    const auto &effect = playing.effect;
    switch (effect.kind) {
        case SymbolEffect::Kind::Bounce:
            return bounceKeys.back().time;
        case SymbolEffect::Kind::Wiggle:
            return shiftKeys.back().time;
        case SymbolEffect::Kind::Rotate:
            return turnDuration;
        case SymbolEffect::Kind::Breathe:
            return breathDuration;
        case SymbolEffect::Kind::VariableColor:
            return partDuration *
                   static_cast<double>(Lights{partCount(), effect.cumulative, effect.reversing}.period());
        default:
            return pulseDuration;
    }
}

double SymbolEffectPlayer::length(const Playing &playing) const {
    if (turnsSteadily(playing)) {
        return 2 * firstTurn + (playing.count - 2.0) * steadyTurn;
    }
    const double times = cycle(playing) * playing.count + playing.options.repeatDelay * (playing.count - 1.0);
    if (playing.effect.kind != SymbolEffect::Kind::VariableColor) {
        return times;
    }
    // A step to begin, when its cycle does not have one, and another in which every part lights again.
    const Lights lights{partCount(), playing.effect.cumulative, playing.effect.reversing};
    return times + partDuration * (lights.swings() ? 2 : 1);
}

double SymbolEffectPlayer::partOpacity(const Playing &playing, size_t index) const {
    const auto &effect = playing.effect;
    const Lights lights{partCount(), effect.cumulative, effect.reversing};
    const double first = lights.swings() ? partDuration : 0;
    const double again = cycle(playing) + playing.options.repeatDelay;
    const double end =
        playing.count > 0 ? length(playing) - partDuration : std::numeric_limits<double>::max();
    const double time = std::fmod(std::clamp(playing.time, first, end) - first, again);
    const auto period = static_cast<double>(lights.period());
    const double steps = std::min(time / partDuration, period);
    const auto step = static_cast<size_t>(std::min(steps, period - 1));
    const auto lit = [&](size_t at) { return lights.isLit(index, at) ? 1.0 : 0.0; };
    // All of them are lit before it begins and after it ends.
    const double cover =
        std::max(1 - ease(playing.time / partDuration), ease((playing.time - end) / partDuration));
    const double light =
        std::max(std::lerp(lit(step), lit(step + 1), ease(steps - static_cast<double>(step))), cover);
    return std::lerp(effect.hidesInactiveParts ? 0 : dimmed, 1, light);
}

void SymbolEffectPlayer::pose(const Playing &playing, Pose &pose) const {
    const auto &effect = playing.effect;
    const double once = cycle(playing);
    const double time = std::fmod(playing.time, once + playing.options.repeatDelay);
    if (time > once && !turnsSteadily(playing)) {
        return;
    }
    const double fraction = time / once;
    switch (effect.kind) {
        case SymbolEffect::Kind::Bounce: {
            const bool grows = effect.direction == SymbolEffectDirection::Up;
            pose.scale *= 1 + keyed(grows ? bounceKeys : bounceDownKeys, time);
            break;
        }
        case SymbolEffect::Kind::Wiggle: {
            const double shift = keyed(shiftKeys, time);
            const double swing = keyed(swingKeys, time);
            using Wiggle = SymbolEffect::Wiggle;
            switch (effect.wiggleDirection) {
                case Wiggle::Clockwise:
                    pose.angle += swing;
                    break;
                case Wiggle::CounterClockwise:
                    pose.angle -= swing;
                    break;
                case Wiggle::Left:
                    pose.x -= shift;
                    break;
                case Wiggle::Right:
                    pose.x += shift;
                    break;
                case Wiggle::Up:
                    pose.y -= shift;
                    break;
                case Wiggle::Down:
                    pose.y += shift;
                    break;
            }
            break;
        }
        case SymbolEffect::Kind::Rotate: {
            const double turned = turnsSteadily(playing) ? steadyTurns(playing.time, playing.count)
                                                         : turn.value(1.0, 0.0, time);
            pose.angle += (effect.clockwise ? 2 : -2) * pi * turned;
            break;
        }
        case SymbolEffect::Kind::Breathe: {
            const double breath = there(fraction);
            pose.scale *= 1 + breathGrowth * breath;
            if (effect.pulses) {
                pose.opacity *= std::lerp(1, dimmed, breath);
            }
            break;
        }
        case SymbolEffect::Kind::Pulse:
            pose.opacity *= std::lerp(1, dimmed, there(fraction));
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
        const lightmorph::Rect bounds{0, 0, size_.width, size_.height};
        const lightmorph::Point center{size_.width / 2, size_.height / 2};
        for (const auto &part : drawing.parts) {
            part->setBounds(bounds);
            part->setPosition(center);
        }
        drawing.layer->setBounds(bounds);
        drawing.layer->setPosition({center.x + pose.x * fontSize_, center.y + pose.y * fontSize_});
        drawing.layer->setOpacity(std::clamp(pose.opacity, 0.0, 1.0));
        const double scale = std::max(pose.scale, 0.001);
        const double cosine = std::cos(pose.angle) * scale;
        const double sine = std::sin(pose.angle) * scale;
        lightmorph::Transform3D transform;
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
    shown.scale *= scale_.value() * std::lerp(absentScale_, 1, presence_.value());
    shown.opacity *= presence_.faded();
    if (replacement_) {
        const auto transition = replacement_->transition;
        const double time = replacement_->time;
        const auto moved = [](double time) {
            return ViewAnimation::progress(
                AnimationCurve::Default, std::clamp(time / swapDuration, 0.0, 1.0)
            );
        };
        Pose leaving = shown;
        switch (transition) {
            case SymbolReplaceTransition::DownUp:
                // One is as small as the other when they change places.
                leaving.scale *= std::lerp(1, smallerScale, moved(time));
                leaving.opacity *= time < swapDuration;
                shown.scale *= std::lerp(smallerScale, 1, moved(time - swapDuration));
                shown.opacity *= time >= swapDuration;
                break;
            case SymbolReplaceTransition::OffUp:
                leaving.opacity = 0;
                shown.scale *= std::lerp(smallerScale, 1, moved(time));
                shown.opacity *= std::clamp(time / 0.06, 0.0, 1.0);
                break;
            case SymbolReplaceTransition::UpUp: {
                leaving.scale *= std::lerp(1, largerScale, moved(time));
                leaving.opacity *= 1 - ease(time / swapDuration);
                const double came = ViewAnimation::progress(
                    AnimationCurve::EaseOut, std::clamp((time - upUpWait) / upUpDuration, 0.0, 1.0)
                );
                shown.scale *= std::lerp(0.4, 1, came);
                shown.opacity *= came;
                break;
            }
        }
        place(replacement_->previous, leaving);
    }
    place(drawing_, shown);
    for (size_t index = 0; index < drawing_.parts.size(); ++index) {
        double opacity = 1;
        for (const auto &playing : playing_) {
            if (playing.effect.kind == SymbolEffect::Kind::VariableColor && index >= drawing_.fixed) {
                opacity *= partOpacity(playing, index - drawing_.fixed);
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
    presence_.time += elapsed;
    if (!presence_.isRunning()) {
        finish(presenceCompletion_);
    }
    scale_.time += elapsed;
    if (!scale_.isRunning()) {
        finish(scaleCompletion_);
    }
    for (auto &playing : playing_) {
        playing.time += elapsed * playing.options.speed;
    }
    std::erase_if(playing_, [&](Playing &playing) {
        const bool ends = playing.count > 0 && playing.time >= length(playing);
        if (ends) {
            finish(playing.completion);
        }
        return ends;
    });
    if (replacement_) {
        replacement_->time += elapsed * replacement_->speed;
        if (replacement_->time >= 2 * swapDuration) {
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
} // namespace morphglass::detail
