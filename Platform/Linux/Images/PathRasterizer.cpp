//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Images/Internal/PathRasterizer.h"
#include <cairo.h>

namespace morphglass::detail {
bool canRasterizeVectorGlyphs() {
    return true;
}

bool rasterizeVectorGlyph(
    const VectorGlyph &glyph,
    double originX,
    double originY,
    double scaleX,
    double scaleY,
    size_t width,
    size_t height,
    std::vector<uint8_t> &pixels
) {
    if (width == 0 || height == 0 || width > 16384 || height > 16384) {
        return false;
    }
    pixels.assign(width * height * 4, 0);
    // ARGB32 is BGRA in memory on little-endian machines.
    cairo_surface_t *surface = cairo_image_surface_create_for_data(
        pixels.data(),
        CAIRO_FORMAT_ARGB32,
        static_cast<int>(width),
        static_cast<int>(height),
        static_cast<int>(width * 4)
    );
    cairo_t *context = cairo_create(surface);
    // Glyph units are y up from the bottom-left corner.
    const cairo_matrix_t matrix{scaleX, 0, 0, -scaleY, originX, static_cast<double>(height) - originY};
    cairo_set_matrix(context, &matrix);
    cairo_set_antialias(context, CAIRO_ANTIALIAS_BEST);
    for (const auto &layer : glyph.layers) {
        const float *point = layer.points.data();
        cairo_new_path(context);
        for (const auto verb : layer.verbs) {
            switch (verb) {
                case VectorGlyph::Verb::Move:
                    cairo_move_to(context, point[0], point[1]);
                    point += 2;
                    break;
                case VectorGlyph::Verb::Line:
                    cairo_line_to(context, point[0], point[1]);
                    point += 2;
                    break;
                case VectorGlyph::Verb::Quad: {
                    // Cairo has cubic curves only.
                    double x = 0;
                    double y = 0;
                    cairo_get_current_point(context, &x, &y);
                    cairo_curve_to(
                        context,
                        x + (point[0] - x) * 2 / 3,
                        y + (point[1] - y) * 2 / 3,
                        point[2] + (point[0] - point[2]) * 2.0 / 3,
                        point[3] + (point[1] - point[3]) * 2.0 / 3,
                        point[2],
                        point[3]
                    );
                    point += 4;
                    break;
                }
                case VectorGlyph::Verb::Cubic:
                    cairo_curve_to(context, point[0], point[1], point[2], point[3], point[4], point[5]);
                    point += 6;
                    break;
                case VectorGlyph::Verb::Close:
                    cairo_close_path(context);
                    break;
            }
        }
        cairo_set_operator(
            context,
            layer.operation == VectorGlyph::Operation::Clear ? CAIRO_OPERATOR_DEST_OUT : CAIRO_OPERATOR_OVER
        );
        cairo_set_fill_rule(
            context,
            layer.fillRule == VectorGlyph::FillRule::EvenOdd ? CAIRO_FILL_RULE_EVEN_ODD
                                                             : CAIRO_FILL_RULE_WINDING
        );
        cairo_set_source_rgb(context, 0, 0, 0);
        cairo_fill(context);
    }
    const bool drawn = cairo_status(context) == CAIRO_STATUS_SUCCESS;
    cairo_destroy(context);
    cairo_surface_destroy(surface);
    return drawn;
}
} // namespace morphglass::detail
