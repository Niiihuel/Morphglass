//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Controllers/TabBarController/Internal/TabItemContent.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include <algorithm>
#include <cmath>

namespace morphglass::detail {
namespace {
constexpr lightmorph::Size cell{94, 54};
constexpr double titleHeight = 12;
constexpr double topCellHeight = 36;
constexpr double topTitleHeight = 20;
constexpr double topTitleMargin = 16;
constexpr double topImageMargin = 14;
constexpr double maximumImageHeight = 30;
constexpr double televisionTitleHeight = 32;
constexpr double televisionImageSpacing = 9;
constexpr double televisionTitleMargin = television::barItemMargin + television::barItemSpacing / 2;

struct Canvas {
    size_t width;
    size_t height;
    double scale;
    std::vector<uint8_t> pixels;

    static Canvas create(lightmorph::Size size, double displayScale) {
        // The lens magnifies the items, so they keep the detail of a dense display on a sparse one.
        const double scale = std::max(3.0, displayScale);
        Canvas canvas{
            static_cast<size_t>(std::lround(size.width * scale)),
            static_cast<size_t>(std::lround(size.height * scale)),
            scale,
            {}
        };
        canvas.pixels.resize(canvas.width * canvas.height * 4);
        return canvas;
    }

    std::shared_ptr<lightmorph::ImageContent> content() {
        auto content = std::make_shared<lightmorph::ImageContent>(std::make_shared<PixelImageSource>(
            lightmorph::Size{double(width), double(height)}, std::move(pixels)
        ));
        content->setScale(scale);
        return content;
    }

    // One line as wide as the canvas, in its middle but for the shift.
    void
    draw(const std::string &title, const Font &font, lightmorph::Size size, double top, double shift = 0) {
        ParagraphStyle paragraph;
        paragraph.alignment = TextAlignment::Center;
        paragraph.lineBreakMode = LineBreakMode::TruncatingTail;
        TextAttributes style;
        style.font = font;
        style.foregroundColor = Color::white();
        style.paragraphStyle = paragraph;
        const auto layout =
            StringLayout::create(AttributedString(title, style), {}, {{size.width, size.height}});
        if (const auto text = layout ? layout->image(size, scale) : nullptr) {
            // Its own size, in whole pixels, which may be one more than the canvas has.
            draw(*text, text->size(), size.width / 2 + shift, top);
        }
    }

    // Draws the image centered on x. The two images of an item do not overlap, so their pixels are copied.
    void draw(const Image &image, lightmorph::Size size, double centerX, double top) {
        const auto columns = static_cast<size_t>(std::lround(size.width * scale));
        const auto rows = static_cast<size_t>(std::lround(size.height * scale));
        std::vector<uint8_t> source;
        if (columns == 0 || rows == 0 || !image.makeContent()->copyPixels(columns, rows, source)) {
            return;
        }
        const auto left = std::lround(centerX * scale - columns / 2.0);
        const auto first = std::lround(top * scale);
        for (size_t row = 0; row < rows; ++row) {
            const auto y = first + static_cast<long>(row);
            if (y < 0 || y >= static_cast<long>(height)) {
                continue;
            }
            const long begin = std::max(0L, left);
            const long end = std::min(static_cast<long>(width), left + static_cast<long>(columns));
            if (begin < end) {
                std::copy_n(
                    source.data() + (row * columns + static_cast<size_t>(begin - left)) * 4,
                    static_cast<size_t>(end - begin) * 4,
                    pixels.data() + (static_cast<size_t>(y) * width + static_cast<size_t>(begin)) * 4
                );
            }
        }
    }
};

// The image as it is drawn, with its size.
std::pair<std::shared_ptr<const Image>, lightmorph::Size>
itemImage(const std::shared_ptr<const Image> &image, double scale) {
    const auto configuration =
        ImageSymbolConfiguration::withPointSize(18, ImageSymbolWeight::Medium, ImageSymbolScale::Large)
            .applying(ImageSymbolConfiguration::withDisplayScale(scale));
    const auto *own = image->symbolConfiguration();
    auto drawn = own ? image->withConfiguration(configuration.applying(*own)) : image;
    auto size = drawn->size();
    if (size.height > maximumImageHeight) {
        const double fits = maximumImageHeight / size.height;
        size = {size.width * fits, maximumImageHeight};
        if (own) {
            // A symbol is drawn at its size, and not smaller.
            const auto &whole = *drawn->symbolConfiguration();
            drawn = drawn->withConfiguration(
                whole.applying(ImageSymbolConfiguration::withPointSize(whole.pointSize.value_or(18) * fits))
            );
            size = drawn->size();
        }
    }
    return {std::move(drawn), size};
}

// In place of a title, with its size and weight.
std::shared_ptr<const Image>
topTabImage(const std::shared_ptr<const Image> &image, bool selected, double scale, bool television) {
    const auto weight = selected || television ? ImageSymbolWeight::Semibold : ImageSymbolWeight::Medium;
    return image->withConfiguration(
        ImageSymbolConfiguration::withPointSize(television ? 21 : 17, weight, ImageSymbolScale::Medium)
            .applying(ImageSymbolConfiguration::withDisplayScale(scale))
    );
}

Font topTabFont(bool selected, bool television) {
    return television ? Font::systemFont(25, FontWeight::Bold)
                      : Font::systemFont(17, selected ? FontWeight::Semibold : FontWeight::Medium);
}
} // namespace

double tabItemImageWidth(const std::shared_ptr<const Image> &image, double displayScale) {
    return itemImage(image, displayScale).second.width;
}

std::shared_ptr<lightmorph::ImageContent> tabItemContent(
    const std::shared_ptr<const Image> &image, const std::string &title, bool selected, double displayScale
) {
    auto canvas = Canvas::create(cell, displayScale);
    const double scale = canvas.scale;
    if (image) {
        const auto [drawn, size] = itemImage(image, scale);
        const double center = title.empty() ? cell.height / 2 : 20;
        canvas.draw(*drawn, size, cell.width / 2, center - size.height / 2 - drawn->alignmentRise());
    }
    if (!title.empty()) {
        const auto font = Font::systemFont(10, selected ? FontWeight::Semibold : FontWeight::Medium);
        canvas.draw(title, font, {cell.width, titleHeight}, image ? 35 : (cell.height - titleHeight) / 2);
    }
    return canvas.content();
}

double topTabItemWidth(
    const std::shared_ptr<const Image> &image, const std::string &title, double displayScale, bool television
) {
    const double imageWidth = image ? topTabImage(image, false, displayScale, television)->size().width : 0;
    if (image && !television) {
        return imageWidth + 2 * topImageMargin;
    }
    TextAttributes style;
    style.font = topTabFont(false, television);
    const auto layout = StringLayout::create(AttributedString(title, style), {}, {});
    const double scale = std::max(1.0, displayScale);
    return (layout ? std::ceil(layout->size().width * scale) / scale : 0) +
           (image ? imageWidth + televisionImageSpacing : 0) +
           2 * (television ? televisionTitleMargin : topTitleMargin);
}

std::shared_ptr<lightmorph::ImageContent> topTabItemContent(
    const std::shared_ptr<const Image> &image,
    const std::string &title,
    bool selected,
    double displayScale,
    bool television
) {
    const lightmorph::Size cell{
        topTabItemWidth(image, title, displayScale, television),
        television ? television::barHeight - 2 * television::barItemInset : topCellHeight
    };
    auto canvas = Canvas::create(cell, displayScale);
    double titleLeft = 0;
    if (image) {
        const auto drawn = topTabImage(image, selected, canvas.scale, television);
        const auto size = drawn->size();
        const double middle = television ? televisionTitleMargin + size.width / 2 : cell.width / 2;
        canvas.draw(*drawn, size, middle, (cell.height - size.height) / 2 - drawn->alignmentRise());
        if (!television) {
            return canvas.content();
        }
        titleLeft = size.width + televisionImageSpacing;
    }
    const double height = television ? televisionTitleHeight : topTitleHeight;
    canvas.draw(
        title,
        topTabFont(selected, television),
        {cell.width, height},
        (cell.height - height) / 2,
        titleLeft / 2
    );
    return canvas.content();
}
} // namespace morphglass::detail
