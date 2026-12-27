//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Images/Internal/PathRasterizer.h"
#include "Path/PathGeometry.h"
#include "Typeset/Platform/Windows/PixelCanvas.h"
#include <algorithm>
#include <cmath>
#include <d2d1helper.h>
#include <numbers>
#include <utility>

namespace morphglass::detail {
namespace {
using Microsoft::WRL::ComPtr;
using typeset::detail::PixelCanvas;

// In lines, as Wine's Direct2D takes up to a quarter of a minute to find where curves such as those of
// "pause.fill" meet. `scale` is how many pixels a unit has.
ComPtr<ID2D1PathGeometry> geometry(const VectorGlyph::Layer &layer, double scale) {
    using lightmorph::path::Cubic;
    using lightmorph::path::Vec2;
    ComPtr<ID2D1PathGeometry> result;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(PixelCanvas::factory()->CreatePathGeometry(result.GetAddressOf())) ||
        FAILED(result->Open(sink.GetAddressOf()))) {
        return nullptr;
    }
    sink->SetFillMode(
        layer.fillRule == VectorGlyph::FillRule::EvenOdd ? D2D1_FILL_MODE_ALTERNATE : D2D1_FILL_MODE_WINDING
    );
    const float *point = layer.points.data();
    bool isOpen = false;
    D2D1_POINT_2F start{};
    Vec2 current;
    std::vector<Vec2> line;
    const auto add = [&](const Cubic &curve) {
        line.clear();
        lightmorph::path::flatten(curve, {.sagitta = 0.02 / scale, .maxTurning = 2 * std::numbers::pi}, line);
        for (const Vec2 &vertex : line) {
            sink->AddLine({static_cast<FLOAT>(vertex.x), static_cast<FLOAT>(vertex.y)});
        }
        current = curve.p[3];
    };
    const auto end = [&](D2D1_FIGURE_END kind) {
        if (std::exchange(isOpen, false)) {
            sink->EndFigure(kind);
        }
    };
    // What is drawn after a figure closes goes on from where it began.
    const auto begin = [&] {
        if (!std::exchange(isOpen, true)) {
            sink->BeginFigure(start, D2D1_FIGURE_BEGIN_FILLED);
            current = {start.x, start.y};
        }
    };
    for (const auto verb : layer.verbs) {
        switch (verb) {
            case VectorGlyph::Verb::Move:
                end(D2D1_FIGURE_END_OPEN);
                start = {point[0], point[1]};
                point += 2;
                break;
            case VectorGlyph::Verb::Line:
                begin();
                add(Cubic::line(current, {point[0], point[1]}));
                point += 2;
                break;
            case VectorGlyph::Verb::Quad:
                begin();
                add(Cubic::quadratic(current, {point[0], point[1]}, {point[2], point[3]}));
                point += 4;
                break;
            case VectorGlyph::Verb::Cubic:
                begin();
                add({{current, {point[0], point[1]}, {point[2], point[3]}, {point[4], point[5]}}});
                point += 6;
                break;
            case VectorGlyph::Verb::Close:
                end(D2D1_FIGURE_END_CLOSED);
                break;
        }
    }
    end(D2D1_FIGURE_END_OPEN);
    return SUCCEEDED(sink->Close()) ? result : nullptr;
}

// The pixels of a shape filled with black, of which only the alpha says something. Empty if it fails.
std::vector<uint8_t> filled(
    const ComPtr<ID2D1PathGeometry> &shape, const D2D1::Matrix3x2F &transform, size_t width, size_t height
) {
    PixelCanvas canvas(width, height);
    ID2D1RenderTarget *target = canvas.target();
    ComPtr<ID2D1SolidColorBrush> ink;
    if (!target || FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), ink.GetAddressOf()))) {
        return {};
    }
    target->SetTransform(transform);
    target->FillGeometry(shape.Get(), ink.Get());
    return canvas.finish();
}
} // namespace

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
    if (width == 0 || height == 0 || width > 16384 || height > 16384 || !PixelCanvas::factory()) {
        return false;
    }
    // Glyph units are y up from the bottom-left corner.
    const D2D1::Matrix3x2F transform(
        static_cast<FLOAT>(scaleX),
        0,
        0,
        static_cast<FLOAT>(-scaleY),
        static_cast<FLOAT>(originX),
        static_cast<FLOAT>(static_cast<double>(height) - originY)
    );
    pixels.assign(width * height * 4, 0);
    for (const auto &layer : glyph.layers) {
        const auto shape = geometry(layer, std::max(scaleX, scaleY));
        const auto coverage = shape ? filled(shape, transform, width, height) : std::vector<uint8_t>();
        if (coverage.empty()) {
            return false;
        }
        // Direct2D has no way of drawing that takes away.
        const bool clears = layer.operation == VectorGlyph::Operation::Clear;
        for (size_t index = 3; index < pixels.size(); index += 4) {
            const double left = pixels[index] * (255.0 - coverage[index]) / 255;
            pixels[index] = static_cast<uint8_t>(std::lround(clears ? left : coverage[index] + left));
        }
    }
    return true;
}
} // namespace morphglass::detail
