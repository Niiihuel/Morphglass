//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/Drawing/GalleryCanvas.h"
#include "KitGallery/Desktop/PixelSource.h"
#include <cairo.h>
#include <cmath>
#include <numbers>
#include <vector>

// The Linux GalleryCanvas: a Cairo image at three pixels per point with a top-left origin, whose ARGB32 is
// premultiplied BGRA8 in memory.
namespace {
cairo_surface_t *makeSurface(std::vector<uint8_t> &pixels, size_t width, size_t height) {
    return cairo_image_surface_create_for_data(
        pixels.data(),
        CAIRO_FORMAT_ARGB32,
        static_cast<int>(width),
        static_cast<int>(height),
        static_cast<int>(width * 4)
    );
}

class CairoCanvas final : public GalleryCanvas {
    public:
    explicit CairoCanvas(cairo_t *context) : context_(context) {}

    void fillRect(lightmorph::Rect rect, GalleryColor color) override {
        cairo_rectangle(context_, rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
        fill(color);
    }

    void fillEllipse(lightmorph::Rect rect, GalleryColor color) override {
        cairo_save(context_);
        cairo_translate(context_, rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2);
        cairo_scale(context_, rect.size.width / 2, rect.size.height / 2);
        cairo_new_path(context_);
        cairo_arc(context_, 0, 0, 1, 0, 2 * std::numbers::pi);
        cairo_restore(context_);
        fill(color);
    }

    void drawImage(const std::shared_ptr<const morphglass::Image> &image, lightmorph::Rect frame) override {
        std::vector<uint8_t> pixels;
        const auto size = image->pixelSize();
        if (!(size.width >= 1) || !(size.height >= 1) ||
            !image->source()->rasterize(size_t(size.width), size_t(size.height), size, pixels)) {
            return;
        }
        cairo_surface_t *surface = makeSurface(pixels, size_t(size.width), size_t(size.height));
        cairo_save(context_);
        cairo_translate(context_, frame.origin.x, frame.origin.y);
        cairo_scale(context_, frame.size.width / size.width, frame.size.height / size.height);
        cairo_set_source_surface(context_, surface, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(context_), CAIRO_FILTER_GOOD);
        cairo_paint(context_);
        cairo_restore(context_);
        cairo_surface_destroy(surface);
    }

    private:
    void fill(GalleryColor color) {
        cairo_set_source_rgba(context_, color.red, color.green, color.blue, color.alpha);
        cairo_fill(context_);
    }

    cairo_t *context_;
};
} // namespace

std::shared_ptr<lightmorph::ImageContent>
makeGalleryImageContent(lightmorph::Size size, const std::function<void(GalleryCanvas &)> &draw) {
    const double scale = 3;
    const auto width = static_cast<size_t>(std::ceil(size.width * scale));
    const auto height = static_cast<size_t>(std::ceil(size.height * scale));
    std::vector<uint8_t> pixels(width * height * 4);
    cairo_surface_t *surface = makeSurface(pixels, width, height);
    cairo_t *context = cairo_create(surface);
    cairo_scale(context, scale, scale);
    CairoCanvas canvas(context);
    draw(canvas);
    cairo_destroy(context);
    cairo_surface_destroy(surface);
    auto result = std::make_shared<lightmorph::ImageContent>(
        std::make_shared<PixelSource>(width, height, std::move(pixels))
    );
    result->setScale(scale);
    return result;
}
