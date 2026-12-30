//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Text/StringLayout/StringLayout.h"
#include "Source/Text/StringLayout/Internal/TextImageSource.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include "Source/Text/TextEditing/TextSpans.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace morphglass {
namespace detail {
lightmorph::Size TextImageSource::pixelSize() const {
    return {double(pixelSize_.width), double(pixelSize_.height)};
}

bool TextImageSource::rasterize(
    size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
) const {
    if (contentSize != pixelSize() || width < pixelSize_.width || height < pixelSize_.height ||
        width > SIZE_MAX / 4 || height > SIZE_MAX / (width * 4)) {
        return false;
    }
    if (width == pixelSize_.width && height == pixelSize_.height) {
        return rasterizeRegion({0, 0, contentSize.width, contentSize.height}, pixels);
    }
    const auto bitmap = layout_->rasterize(canvasSize_, scale_, offset_);
    if (!bitmap || bitmap->width() != pixelSize_.width || bitmap->height() != pixelSize_.height) {
        return false;
    }
    pixels.assign(width * height * 4, 0);
    auto source = bitmap->pixels();
    decorate(source, {0, 0, pixelSize_.width, pixelSize_.height});
    for (size_t y = 0; y < pixelSize_.height; ++y) {
        std::memcpy(
            pixels.data() + y * width * 4, source.data() + y * pixelSize_.width * 4, pixelSize_.width * 4
        );
    }
    return true;
}

bool TextImageSource::rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const {
    if (!(region.origin.x >= 0) || !(region.origin.y >= 0) || !(region.size.width >= 1) ||
        !(region.size.height >= 1)) {
        return false;
    }
    const typeset::PixelRect pixelRegion{
        static_cast<size_t>(region.origin.x),
        static_cast<size_t>(region.origin.y),
        static_cast<size_t>(region.size.width),
        static_cast<size_t>(region.size.height),
    };
    const auto bitmap = layout_->rasterize(canvasSize_, scale_, offset_, pixelRegion);
    if (!bitmap) {
        return false;
    }
    pixels = bitmap->pixels();
    decorate(pixels, pixelRegion);
    return true;
}

void TextImageSource::decorate(std::vector<uint8_t> &pixels, const typeset::PixelRect &region) const {
    for (const auto &decoration : decorations_) {
        // Whole pixels keep the lines sharp and the bands of neighboring runs without a seam.
        const auto edge = [&](double value, double offset, size_t start, size_t length) {
            const double pixel = std::round((value + offset) * scale_) - static_cast<double>(start);
            return static_cast<size_t>(std::clamp(pixel, 0.0, static_cast<double>(length)));
        };
        const auto &[origin, size, color, isBehind] = decoration;
        const size_t left = edge(origin.x, offset_.x, region.x, region.width);
        const size_t right = edge(origin.x + size.width, offset_.x, region.x, region.width);
        const size_t top = edge(origin.y, offset_.y, region.y, region.height);
        // A line has a pixel at least.
        const double thickness = std::max(size.height, 1 / scale_);
        const size_t bottom = edge(
            std::round((origin.y + offset_.y) * scale_) / scale_ - offset_.y + thickness,
            offset_.y,
            region.y,
            region.height
        );
        const double source[] = {
            color.blue * color.alpha, color.green * color.alpha, color.red * color.alpha, color.alpha
        };
        for (size_t y = top; y < bottom; ++y) {
            for (size_t x = left; x < right; ++x) {
                uint8_t *pixel = pixels.data() + (y * region.width + x) * 4;
                const double kept = isBehind ? 1 : 1 - color.alpha;
                const double drawn = isBehind ? 1 - pixel[3] / 255.0 : 1;
                for (size_t channel = 0; channel < 4; ++channel) {
                    pixel[channel] = static_cast<uint8_t>(
                        std::lround(std::min(255.0, pixel[channel] * kept + source[channel] * drawn * 255))
                    );
                }
            }
        }
    }
}
} // namespace detail

namespace {
typeset::Color resolve(const Color &color, const TraitCollection &traits) {
    const auto components = color.components(traits);
    return {components.red, components.green, components.blue, components.alpha};
}

// The place of an underline and the thickness of both lines, in font sizes, as the platform's fonts ask for.
constexpr double underlinePosition = 0.1;
constexpr double lineThickness = 0.05;

// Adds the decorations of the text between two offsets to those of the runs before it.
void decorate(
    std::vector<detail::TextDecoration> &decorations,
    const typeset::TextLayout &layout,
    std::u16string_view text,
    TextRange range,
    const TextAttributes &attributes,
    const Font &font,
    const typeset::Color &color,
    const TraitCollection &traits
) {
    for (size_t index = 0; index < layout.lines().size(); ++index) {
        const auto &line = layout.lines()[index];
        size_t lineEnd = line.location + line.length;
        // The spaces where a line wraps are not shown.
        while (index + 1 < layout.lines().size() && lineEnd > line.location && text[lineEnd - 1] == u' ') {
            --lineEnd;
        }
        const size_t start = std::max(range.location, line.location);
        const size_t end = std::min(range.end(), lineEnd);
        if (start >= end) {
            continue;
        }
        std::vector<std::pair<double, double>> spans;
        if (line.truncated) {
            // shortcut: a truncated line has no positions, so only a run that fills it is decorated; give
            // truncated lines their carets when that shows.
            if (start == line.location && end == lineEnd) {
                spans.emplace_back(line.baseline.x, line.baseline.x + line.width);
            }
        } else {
            spans = detail::spansOfRange(layout, index, {start, end - start}, text);
        }
        for (const auto &[left, right] : spans) {
            const auto add = [&](double y, double height, const typeset::Color &fill, bool isBehind) {
                decorations.push_back(
                    {{left, line.baseline.y + y}, {right - left, height}, fill, isBehind}
                );
            };
            const double size = font.pointSize();
            if (attributes.backgroundColor) {
                add(-line.ascent, line.ascent + line.descent, resolve(*attributes.backgroundColor, traits), true);
            }
            if (attributes.underline) {
                add(size * underlinePosition, size * lineThickness, color, false);
            }
            if (attributes.strikethrough) {
                add(-(font.xHeight() + size * lineThickness) / 2, size * lineThickness, color, false);
            }
        }
    }
}
} // namespace

StringLayout::StringLayout(std::shared_ptr<const typeset::TextLayout> layout) : layout_(std::move(layout)) {}

StringLayout::~StringLayout() = default;

std::shared_ptr<const StringLayout> StringLayout::create(
    const AttributedString &string,
    const TraitCollection &traits,
    const typeset::LayoutConstraints &constraints,
    const TextAttributes &defaults,
    const StringLayout *previous
) {
    typeset::AttributedString resolved;
    const auto font = defaults.font.value_or(Font());
    const auto color = defaults.foregroundColor.value_or(Color::label());
    const auto paragraph = defaults.paragraphStyle.value_or(ParagraphStyle{});
    for (const auto &run : string.runs()) {
        typeset::TextAttributes attributes;
        attributes.font = run.attributes.font.value_or(font).typesetFont();
        attributes.foregroundColor = resolve(run.attributes.foregroundColor.value_or(color), traits);
        attributes.paragraphStyle = run.attributes.paragraphStyle.value_or(paragraph);
        attributes.kern = run.attributes.kern != 0 ? run.attributes.kern : defaults.kern;
        resolved.append(run.text, attributes);
    }
    auto layout =
        typeset::TextLayout::create(resolved, constraints, previous ? previous->layout_.get() : nullptr);
    if (!layout) {
        return nullptr;
    }
    auto result = std::shared_ptr<StringLayout>(new StringLayout(std::move(layout)));
    if (std::ranges::any_of(string.runs(), [](const AttributedRun &run) {
            return run.attributes.backgroundColor || run.attributes.underline || run.attributes.strikethrough;
        })) {
        const auto text = detail::utf16FromUTF8(string.string());
        size_t location = 0;
        for (const auto &run : string.runs()) {
            const TextRange range{location, detail::utf16FromUTF8(run.text).size()};
            location = range.end();
            decorate(
                result->decorations_,
                *result->layout_,
                text,
                range,
                run.attributes,
                run.attributes.font.value_or(font),
                resolve(run.attributes.foregroundColor.value_or(color), traits),
                traits
            );
        }
    }
    return result;
}

lightmorph::Size StringLayout::size() const {
    const auto size = layout_->size();
    return {size.width, size.height};
}

const std::vector<typeset::LineMetrics> &StringLayout::lines() const {
    return layout_->lines();
}

bool StringLayout::isTruncated() const {
    return layout_->isTruncated();
}

bool StringLayout::isOverflowing() const {
    return layout_->isOverflowing();
}

std::shared_ptr<const Image>
StringLayout::image(lightmorph::Size canvasSize, double scale, lightmorph::Point offset) const {
    const typeset::Size canvas{canvasSize.width, canvasSize.height};
    const auto pixelSize = typeset::TextLayout::canvasPixelSize(canvas, scale);
    if (!pixelSize || !std::isfinite(offset.x) || !std::isfinite(offset.y)) {
        return nullptr;
    }
    // Nothing is drawn here: Lightmorph asks for the whole canvas or, when it is large, the region its
    // draws show.
    return Image::fromSource(
        std::make_shared<detail::TextImageSource>(
            layout_, canvas, scale, typeset::Point{offset.x, offset.y}, *pixelSize, decorations_
        ),
        scale
    );
}
} // namespace morphglass
