//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Controllers/TabBarController/Internal/TabItemContent.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include "UiUi/Text/StringLayout/StringLayout.h"
#include <algorithm>
#include <cmath>

namespace uiui::detail {
namespace {
constexpr ipr::Size cell{94, 54};
constexpr double titleHeight = 12;
constexpr double maximumImageHeight = 30;

struct Canvas {
    size_t width;
    size_t height;
    double scale;
    std::vector<uint8_t> pixels;

    // Draws the image centered on x. The two images of an item do not overlap, so their pixels are copied.
    void draw(const Image &image, ipr::Size size, double centerX, double top) {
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
} // namespace

std::shared_ptr<ipr::ImageContent> tabItemContent(
    const std::shared_ptr<const Image> &image, const std::string &title, bool selected, double displayScale
) {
    // The lens magnifies the items, so they keep the detail of a dense display on a sparse one.
    const double scale = std::max(3.0, displayScale);
    Canvas canvas{
        static_cast<size_t>(std::lround(cell.width * scale)),
        static_cast<size_t>(std::lround(cell.height * scale)),
        scale,
        {}
    };
    canvas.pixels.resize(canvas.width * canvas.height * 4);
    if (image) {
        const auto configuration =
            ImageSymbolConfiguration::withPointSize(18, ImageSymbolWeight::Medium, ImageSymbolScale::Large)
                .applying(ImageSymbolConfiguration::withDisplayScale(scale));
        const auto *own = image->symbolConfiguration();
        const auto drawn = own ? image->withConfiguration(configuration.applying(*own)) : image;
        auto size = drawn->size();
        if (size.height > maximumImageHeight) {
            size = {size.width * maximumImageHeight / size.height, maximumImageHeight};
        }
        const double center = title.empty() ? cell.height / 2 : 20;
        canvas.draw(*drawn, size, cell.width / 2, center - size.height / 2);
    }
    if (!title.empty()) {
        ParagraphStyle paragraph;
        paragraph.alignment = TextAlignment::Center;
        paragraph.lineBreakMode = LineBreakMode::TruncatingTail;
        TextAttributes style;
        style.font = Font::systemFont(10, selected ? FontWeight::Semibold : FontWeight::Medium);
        style.foregroundColor = Color::white();
        style.paragraphStyle = paragraph;
        const ipr::Size size{cell.width, titleHeight};
        const auto layout =
            StringLayout::create(AttributedString(title, style), {}, {{size.width, size.height}});
        if (const auto text = layout ? layout->image(size, scale) : nullptr) {
            canvas.draw(*text, size, cell.width / 2, image ? 35 : (cell.height - titleHeight) / 2);
        }
    }
    auto content = std::make_shared<ipr::ImageContent>(std::make_shared<PixelImageSource>(
        ipr::Size{double(canvas.width), double(canvas.height)}, std::move(canvas.pixels)
    ));
    content->setScale(scale);
    return content;
}
} // namespace uiui::detail
