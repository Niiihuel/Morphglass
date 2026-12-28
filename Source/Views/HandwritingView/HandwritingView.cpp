//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/HandwritingView/HandwritingView.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Scene/BackdropLayer.h"
#include "Scene/BlurFilter.h"
#include "Scene/ColorMatrixFilter.h"
#include "Scene/DisplacementMapFilter.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include "Source/Views/HandwritingView/Internal/GlassRod.h"
#include "Source/Views/HandwritingView/Internal/Letters.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace morphglass {
namespace {
constexpr double replacingDuration = 0.7;
// How much of the view's width the soft edge takes.
constexpr double softEdge = 0.22;

// The drop comes out, and then everything is drawn larger than it is until the pen is well under way.
constexpr double dropAppears = 0.3;
constexpr double dropShrinks = 1.05;
constexpr double dropScale = 3.77;
// It is drawn this much larger than it ends, and stretched: it is only so large while it moves.
constexpr double dropDetail = 1.5;

double smooth(double value) {
    value = std::clamp(value, 0.0, 1.0);
    return value * value * (3 - 2 * value);
}
} // namespace

namespace detail::handwriting {
// A word as it is shown: a glass rod over the view's backdrop.
class Word {
    public:
    // Where the word is, in points: its line starts at `origin`, and `scale` is how tall a small letter is.
    struct Placement {
        lightmorph::Point origin;
        double scale = 1;
        double radius = 1;
        double pixels = 1;
        // How much of the word there is room for.
        double part = 1;

        bool operator==(const Placement &) const = default;
    };

    // How it is seen: larger, with a point of it somewhere else. It is not drawn again for that.
    struct Zoom {
        double scale = 1;
        lightmorph::Point from;
        lightmorph::Point to;
    };

    Word(const lightmorph::Path &strokes, const std::shared_ptr<lightmorph::Layer> &parent)
        : points_(penPoints(strokes, 1.0 / 48)) {
        for (const auto &point : points_) {
            left_ = std::min(left_, point.x);
            right_ = std::max(right_, point.x);
        }
        if (points_.empty()) {
            left_ = right_ = 0;
        }
        map_->setCompositesInParent(false);
        backdrop_->addSublayer(map_);
        blur_->setNormalizesEdges(true);
        displacement_->setMap(map_);
        displacement_->setOffset({128.0 / 255, 128.0 / 255});
        backdrop_->setFilters({blur_, colors_, displacement_});
        for (const auto &layer : {std::shared_ptr<lightmorph::Layer>(backdrop_), light_}) {
            parent->addSublayer(layer);
        }
        backdrop_->setName("HandwritingGlass");
        light_->setName("HandwritingLight");
    }

    ~Word() {
        backdrop_->removeFromSuperlayer();
        light_->removeFromSuperlayer();
    }

    double left() const {
        return left_;
    }

    double right() const {
        return right_;
    }

    lightmorph::Point start() const {
        return points_.empty() ? lightmorph::Point{}
                               : lightmorph::Point{points_.front().x, points_.front().y};
    }

    void setStyle(GlassEffectStyle style) {
        if (isClear_ != (style == GlassEffectStyle::Clear)) {
            isClear_ = !isClear_;
            rod_.reset();
        }
    }

    // Draws it up to a part of its length.
    void draw(const Placement &placement, double fraction, const Zoom &zoom) {
        if (points_.empty()) {
            return;
        }
        fraction = std::clamp(fraction, 0.0, 1.0);
        const bool wasSeen = std::exchange(zoom_, zoom).scale > 0;
        if (!(placement == placement_) || fraction < fraction_ || !rod_) {
            place(placement);
        } else if (fraction == fraction_ && wasSeen) {
            arrange();
            return;
        }
        fraction_ = fraction;
        rod_->draw(pixels_, fraction * pixels_.back().along);
        if (fraction == 1) {
            rod_->finish();
            pixels_ = {};
        }
        upload();
    }

    // How much of the word shows at each part of the view's width.
    void fade(std::function<double(double x)> opacity) {
        opacity_ = std::move(opacity);
        if (rod_) {
            upload();
        }
    }

    private:
    void place(const Placement &placement) {
        placement_ = placement;
        fraction_ = 0;
        const double end = points_.back().along * placement.part;
        double left = points_.front().x;
        double right = left;
        double top = points_.front().y;
        double bottom = top;
        for (const auto &point : points_) {
            if (point.along > end) {
                break;
            }
            left = std::min(left, point.x);
            right = std::max(right, point.x);
            top = std::min(top, point.y);
            bottom = std::max(bottom, point.y);
        }
        const double unit = placement.scale * placement.pixels;
        const double radius = placement.radius * placement.pixels;
        const double reach = GlassRod::reach(radius) + 1;
        const double x = std::floor(placement.origin.x * placement.pixels + left * unit - reach);
        const double y = std::floor(placement.origin.y * placement.pixels + top * unit - reach);
        const double width = std::clamp(std::ceil((right - left) * unit + 2 * reach) + 1, 1.0, 8192.0);
        const double height = std::clamp(std::ceil((bottom - top) * unit + 2 * reach) + 1, 1.0, 4096.0);
        rod_ = std::make_unique<GlassRod>(
            static_cast<size_t>(width), static_cast<size_t>(height), radius, isClear_
        );
        origin_ = {x, y};
        pixels_ = points_;
        for (auto &point : pixels_) {
            point.x = placement.origin.x * placement.pixels + point.x * unit - x;
            point.y = placement.origin.y * placement.pixels + point.y * unit - y;
            point.along *= unit;
        }
    }

    // Puts the layers where what is written is seen.
    void arrange() {
        const auto &[left, top, right, bottom] = rod_->written();
        const bool isSeen = right > left && bottom > top && zoom_.scale > 0;
        backdrop_->setOpacity(isSeen ? 1 : 0);
        light_->setOpacity(isSeen ? 1 : 0);
        if (!isSeen) {
            return;
        }
        const double size = zoom_.scale / placement_.pixels;
        const lightmorph::Rect bounds{
            0, 0, static_cast<double>(right - left) * size, static_cast<double>(bottom - top) * size
        };
        const lightmorph::Point middle{bounds.size.width / 2, bounds.size.height / 2};
        const auto place = [&](double value, size_t offset, double from, double to) {
            return to + ((value + static_cast<double>(offset)) / placement_.pixels - from) * zoom_.scale;
        };
        for (const auto &layer : {std::shared_ptr<lightmorph::Layer>(backdrop_), light_, map_}) {
            layer->setBounds(bounds);
        }
        map_->setPosition(middle);
        backdrop_->setPosition(
            {place(origin_.x, left, zoom_.from.x, zoom_.to.x) + middle.x,
             place(origin_.y, top, zoom_.from.y, zoom_.to.y) + middle.y}
        );
        light_->setPosition(backdrop_->position());
        // Milky glass is softer behind, and lighter: over black it is gray.
        const double radius = placement_.radius * zoom_.scale;
        blur_->setRadius(radius * (isClear_ ? 0.12 : 0.6));
        lightmorph::ColorMatrix colors = lightmorph::ColorMatrix::saturation(isClear_ ? 1.12f : 1.7f);
        const float share = isClear_ ? 1.08f : 0.54f;
        const float white = isClear_ ? 0.05f : 0.43f;
        for (float *row : {&colors.m11, &colors.m21, &colors.m31}) {
            for (int column = 0; column < 3; ++column) {
                row[column] *= share;
            }
            row[4] = white;
        }
        colors_->setColorMatrix(colors);
        displacement_->setAmount(2 * GlassRod::bend * radius);
    }

    // Only the part of the pictures that is written.
    void upload() {
        const auto &[left, top, right, bottom] = rod_->written();
        if (right <= left || bottom <= top || zoom_.scale <= 0) {
            arrange();
            return;
        }
        const size_t width = right - left;
        const size_t height = bottom - top;
        // In 1/256.
        std::vector<uint32_t> shown;
        if (opacity_) {
            for (size_t x = left; x < right; ++x) {
                const double place = (origin_.x + static_cast<double>(x) + 0.5) / placement_.pixels;
                shown.push_back(
                    static_cast<uint32_t>(std::lround(std::clamp(opacity_(place), 0.0, 1.0) * 256))
                );
            }
        }
        const auto show = [&](const std::shared_ptr<lightmorph::Layer> &layer,
                              const std::vector<uint8_t> &from,
                              int channels) {
            std::vector<uint8_t> pixels(width * height * 4);
            for (size_t y = 0; y < height; ++y) {
                const auto *source = from.data() + ((top + y) * rod_->width() + left) * 4;
                auto *row = pixels.data() + y * width * 4;
                std::copy_n(source, width * 4, row);
                for (size_t x = 0; x < shown.size(); ++x) {
                    for (int channel = 0; channel < channels; ++channel) {
                        row[x * 4 + channel] = static_cast<uint8_t>(row[x * 4 + channel] * shown[x] >> 8);
                    }
                }
            }
            auto content = std::make_shared<lightmorph::ImageContent>(std::make_shared<PixelImageSource>(
                lightmorph::Size{static_cast<double>(width), static_cast<double>(height)}, std::move(pixels)
            ));
            content->setScale(placement_.pixels);
            layer->setContent(std::move(content));
        };
        // Of the map only what it covers fades, which is its first channel.
        show(map_, rod_->map(), 1);
        show(light_, rod_->light(), 4);
        arrange();
    }

    std::vector<PenPoint> points_;
    std::vector<PenPoint> pixels_;
    double left_ = 1e9;
    double right_ = -1e9;
    bool isClear_ = false;
    Placement placement_;
    double fraction_ = 0;
    Zoom zoom_;
    // The place of the rod's first pixel in the view, in pixels.
    lightmorph::Point origin_;
    std::unique_ptr<GlassRod> rod_;
    std::function<double(double)> opacity_;
    std::shared_ptr<lightmorph::BackdropLayer> backdrop_ = std::make_shared<lightmorph::BackdropLayer>();
    std::shared_ptr<lightmorph::Layer> map_ = std::make_shared<lightmorph::Layer>();
    std::shared_ptr<lightmorph::Layer> light_ = std::make_shared<lightmorph::Layer>();
    std::shared_ptr<lightmorph::BlurFilter> blur_ = std::make_shared<lightmorph::BlurFilter>();
    std::shared_ptr<lightmorph::ColorMatrixFilter> colors_ =
        std::make_shared<lightmorph::ColorMatrixFilter>();
    std::shared_ptr<lightmorph::DisplacementMapFilter> displacement_ =
        std::make_shared<lightmorph::DisplacementMapFilter>();
};
} // namespace detail::handwriting

using detail::handwriting::Word;

std::shared_ptr<HandwritingView> HandwritingView::create(std::string text) {
    std::shared_ptr<HandwritingView> view(new HandwritingView());
    view->setUserInteractionEnabled(false);
    view->setText(std::move(text));
    return view;
}

HandwritingView::~HandwritingView() = default;

bool HandwritingView::canWrite(std::string_view text) {
    return detail::handwriting::canWrite(text);
}

void HandwritingView::setText(std::string text, bool animated) {
    text_ = std::move(text);
    show(detail::handwriting::letters(text_), animated);
}

void HandwritingView::setStrokes(lightmorph::Path strokes, std::string text, bool animated) {
    text_ = std::move(text);
    show(std::move(strokes), animated);
}

void HandwritingView::show(lightmorph::Path strokes, bool animated) {
    writing_ = false;
    completion_ = nullptr;
    previous_ = animated && window() ? std::move(word_) : nullptr;
    word_ = strokes.empty() ? nullptr : std::make_unique<Word>(strokes, layer());
    drop_.reset();
    strokes_ = std::move(strokes);
    replacing_ = 0;
    timestamp_.reset();
    invalidateIntrinsicContentSize();
    update();
    if (previous_) {
        setNeedsAnimationUpdate();
    }
}

void HandwritingView::write(HandwritingStart start, std::function<void()> completion) {
    previous_.reset();
    writing_ = word_ != nullptr;
    start_ = start;
    const bool isDrop =
        writing_ && start == HandwritingStart::Drop && !traitCollection().accessibilityReduceMotion;
    drop_ = isDrop ? std::make_unique<Word>(strokes_, layer()) : nullptr;
    completion_ = std::move(completion);
    elapsed_ = 0;
    timestamp_.reset();
    update();
    setNeedsAnimationUpdate();
}

void HandwritingView::clear() {
    text_.clear();
    show({}, false);
}

void HandwritingView::setWritingDuration(double duration) {
    writingDuration_ = std::max(0.0, duration);
}

void HandwritingView::setLetterHeight(double height) {
    letterHeight_ = std::max(1.0, height);
    invalidateIntrinsicContentSize();
    update();
}

void HandwritingView::setLineWidth(std::optional<double> width) {
    lineWidth_ = width;
    invalidateIntrinsicContentSize();
    update();
}

void HandwritingView::setGlassStyle(GlassEffectStyle style) {
    glassStyle_ = style;
    update();
}

double HandwritingView::lineWidth() const {
    return lineWidth_.value_or(letterHeight_ * 0.33);
}

lightmorph::Size HandwritingView::sizeThatFits(lightmorph::Size) const {
    const double line = lineWidth();
    const double width = word_ ? (word_->right() - word_->left()) * letterHeight_ : 0;
    // From the top of an l to the foot of a g.
    return {std::ceil(width + line), std::ceil(letterHeight_ * 3.05 + line)};
}

bool HandwritingView::isAccessibilityElementByDefault() const {
    return !text_.empty();
}

std::string HandwritingView::defaultAccessibilityLabel() const {
    return text_;
}

void HandwritingView::layoutSubviews() {
    View::layoutSubviews();
    update();
}

void HandwritingView::didMoveToWindow() {
    View::didMoveToWindow();
    timestamp_.reset();
    setNeedsAnimationUpdate();
}

void HandwritingView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    update();
}

void HandwritingView::update() {
    const auto size = bounds().size;
    if (!(size.width > 0) || !(size.height > 0)) {
        return;
    }
    const auto traits = traitCollection();
    const double pixels = traits.displayScale > 0 ? traits.displayScale : 1;
    const double line = lineWidth();
    const auto placement = [&](const Word &word) {
        const double units = word.right() - word.left();
        const double fit = std::min(1.0, size.width / (units * letterHeight_ + line));
        const double scale = letterHeight_ * fit;
        return Word::Placement{
            {(size.width - (word.left() + word.right()) * scale) / 2, size.height / 2 + scale / 2},
            scale,
            line * fit / 2,
            pixels
        };
    };
    for (auto *word : {previous_.get(), word_.get()}) {
        if (!word) {
            continue;
        }
        word->setStyle(glassStyle_);
        auto place = placement(*word);
        double fraction = 1;
        Word::Zoom zoom;
        if (writing_ && word == word_.get() && !traits.accessibilityReduceMotion) {
            const double time =
                std::max(0.0, elapsed_ - (start_ == HandwritingStart::Drop ? dropAppears : 0));
            fraction = writingDuration_ > 0 ? time / writingDuration_ : 1;
            const double larger = drop_ ? std::pow(std::max(0.0, 1 - time / dropShrinks), 2.5) : 0;
            if (larger > 1e-4 && fraction < 1) {
                // Meanwhile the word is drawn out of sight, to be there at once when the drop is as small.
                zoom.scale = 0;
                const auto start = word->start();
                const lightmorph::Point from{
                    place.origin.x + start.x * place.scale, place.origin.y + start.y * place.scale
                };
                auto dropPlace = place;
                dropPlace.pixels *= dropDetail;
                dropPlace.part = std::min(1.0, writingDuration_ > 0 ? dropShrinks / writingDuration_ : 1);
                drop_->setStyle(glassStyle_);
                // The pen starts in the middle, and takes its place as the word gets smaller.
                drop_->draw(
                    dropPlace,
                    fraction,
                    {(1 + (dropScale - 1) * larger) * smooth(elapsed_ / dropAppears),
                     from,
                     {std::lerp(from.x, size.width / 2, larger), std::lerp(from.y, size.height / 2, larger)}}
                );
            } else {
                drop_.reset();
            }
        }
        word->draw(place, fraction, zoom);
    }
    if (traits.accessibilityReduceMotion && writing_) {
        word_->fade([shown = smooth(elapsed_ / replacingDuration)](double) { return shown; });
    } else if (previous_) {
        // The edge goes from outside of one side to outside of the other.
        const double edge = size.width * softEdge;
        const double place = std::lerp(
            -edge,
            size.width + edge,
            ViewAnimation::progress(AnimationCurve::EaseInOut, replacing_ / replacingDuration)
        );
        const auto shown = [=](double x) { return smooth((place - x) / edge / 2 + 0.5); };
        if (word_) {
            word_->fade(shown);
        }
        previous_->fade([=](double x) { return 1 - shown(x); });
    }
}

bool HandwritingView::advanceAnimations(double timestamp) {
    const bool pending = View::advanceAnimations(timestamp);
    if ((!writing_ && !previous_) || !window()) {
        return pending;
    }
    const double step = timestamp_ ? std::max(0.0, timestamp - *timestamp_) : 0;
    timestamp_ = timestamp;
    elapsed_ += step;
    replacing_ += step;
    if (previous_ && replacing_ >= replacingDuration) {
        previous_.reset();
        if (word_) {
            word_->fade(nullptr);
        }
    }
    const bool fades = traitCollection().accessibilityReduceMotion;
    const double duration =
        fades ? replacingDuration : writingDuration_ + (start_ == HandwritingStart::Drop ? dropAppears : 0);
    if (writing_ && elapsed_ >= duration) {
        writing_ = false;
        if (fades) {
            word_->fade(nullptr);
        }
        update();
        if (const auto completion = std::exchange(completion_, nullptr)) {
            completion();
        }
    } else {
        update();
    }
    return pending || writing_ || previous_ != nullptr;
}
} // namespace morphglass
