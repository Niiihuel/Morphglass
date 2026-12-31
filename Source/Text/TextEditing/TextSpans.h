//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Typeset/TextLayout.h"
#include "Morphglass/Colors/Color.h"
#include "Morphglass/Text/TextInput/TextInput.h"
#include "Morphglass/Views/View/View.h"
#include "Path/Path.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

namespace morphglass::detail {
// The colors of a view's caret, its selection and the handles of the selection. Under the default tint iOS
// has blues of its own for them.
struct TextColors {
    Color caret;
    Color handles;
    Color selection;
};

inline TextColors textColorsOf(const View &view) {
    const auto tint = view.tintColor();
    if (view.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac) {
        return {tint, tint, tint.withAlphaComponent(0.2f)};
    }
    const float alpha = view.traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark ? 0.35f : 0.2f;
    if (tint == Color::tintColor()) {
        return {Color(0.259f, 0.42f, 0.949f), Color(0.078f, 0.435f, 0.882f), Color(0, 0.33f, 0.65f, alpha)};
    }
    return {tint, tint, tint.withAlphaComponent(alpha)};
}

// How far a caret and a selection reach beyond their line.
struct LineOutset {
    double above;
    double below;
};

inline LineOutset lineOutsetOf(const View &view) {
    return view.traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac ? LineOutset{0, 0}
                                                                                : LineOutset{1, 2.0 / 3};
}

// The caret on the leading edge of `line`: in iOS it is in the middle of the edge.
inline lightmorph::Rect caretFrame(const View &view, lightmorph::Rect line) {
    const auto outset = lineOutsetOf(view);
    const double scale = std::max(1.0, view.traitCollection().displayScale);
    const double left = outset.above > 0 ? line.origin.x - line.size.width / 2 : line.origin.x;
    return {
        std::round(left * scale) / scale,
        std::round((line.origin.y - outset.above) * scale) / scale,
        line.size.width,
        std::ceil(line.size.height + outset.above + outset.below)
    };
}

// The horizontal extents a range covers in one line, left to right in layout coordinates: more than one when
// it mixes writing directions.
inline std::vector<std::pair<double, double>>
spansOfRange(const typeset::TextLayout &layout, size_t line, TextRange range, std::u16string_view text) {
    std::vector<std::pair<double, double>> spans;
    const auto add = [&](const typeset::CaretOffsets &from, const typeset::CaretOffsets &to) {
        // Where two directions meet a boundary has two edges; a character lies between the nearest pair.
        double left = 0;
        double width = std::numeric_limits<double>::infinity();
        for (const double a : {from.primary, from.secondary}) {
            for (const double b : {to.primary, to.secondary}) {
                if (const double distance = std::abs(a - b); distance > 0.001 && distance < width) {
                    left = std::min(a, b);
                    width = distance;
                }
            }
        }
        if (std::isfinite(width)) {
            spans.emplace_back(left, left + width);
        }
    };
    const auto &metrics = layout.lines()[line];
    const auto shown = text.substr(metrics.location, metrics.length);
    auto previous = layout.caretOffsets(line, range.location);
    // Hebrew is the first script written from right to left.
    if (std::ranges::none_of(shown, [](char16_t unit) { return unit >= 0x0590; })) {
        if (const auto end = layout.caretOffsets(line, range.end()); previous && end) {
            add(*previous, *end);
        }
        return spans;
    }
    for (size_t offset = range.location + 1; previous && offset <= range.end(); ++offset) {
        if (const auto next = layout.caretOffsets(line, offset)) {
            add(*previous, *next);
            previous = next;
        }
    }
    std::ranges::sort(spans);
    size_t used = 0;
    for (const auto &span : spans) {
        if (used > 0 && span.first <= spans[used - 1].second + 0.5) {
            spans[used - 1].second = std::max(spans[used - 1].second, span.second);
        } else {
            spans[used++] = span;
        }
    }
    spans.resize(used);
    return spans;
}

// Shows a band behind the owner's other views in each rect, reusing the ones it has.
inline void showBands(
    View &owner,
    std::vector<std::shared_ptr<View>> &bands,
    const std::vector<lightmorph::Rect> &rects,
    const Color &color
) {
    while (bands.size() < rects.size()) {
        auto band = std::make_shared<View>();
        band->setUserInteractionEnabled(false);
        owner.insertSubview(band, 0);
        bands.push_back(std::move(band));
    }
    for (size_t index = 0; index < bands.size(); ++index) {
        bands[index]->setHidden(index >= rects.size());
        if (index < rects.size()) {
            bands[index]->setBackgroundColor(color);
            bands[index]->setFrame(rects[index]);
        }
    }
}

// Around rects that are in the order of their lines: those that touch are one outline, whose corners are
// round both where a line goes further than the next one and where it falls short.
inline lightmorph::Path roundedOutline(const std::vector<lightmorph::Rect> &rects, double radius) {
    using Point = lightmorph::path::Vec2;
    const auto right = [](const lightmorph::Rect &rect) { return rect.origin.x + rect.size.width; };
    const auto bottom = [](const lightmorph::Rect &rect) { return rect.origin.y + rect.size.height; };
    lightmorph::Path outline;
    for (size_t first = 0, last = 0; first < rects.size(); first = ++last) {
        while (last + 1 < rects.size() && std::abs(bottom(rects[last]) - rects[last + 1].origin.y) < 0.5 &&
               std::max(rects[last].origin.x, rects[last + 1].origin.x) <
                   std::min(right(rects[last]), right(rects[last + 1]))) {
            ++last;
        }
        std::vector<Point> corners;
        const auto add = [&](double x, double y) {
            // One between two that are in line with it is not a corner.
            if (corners.size() > 1 && corners.back().x == x && corners[corners.size() - 2].x == x) {
                corners.pop_back();
            }
            if (corners.empty() || corners.back().x != x || corners.back().y != y) {
                corners.push_back({x, y});
            }
        };
        for (size_t index = first; index <= last; ++index) {
            add(right(rects[index]), rects[index].origin.y);
            add(right(rects[index]), index < last ? rects[index + 1].origin.y : bottom(rects[index]));
        }
        for (size_t index = last + 1; index-- > first;) {
            add(rects[index].origin.x, index < last ? rects[index + 1].origin.y : bottom(rects[index]));
            add(rects[index].origin.x, rects[index].origin.y);
        }
        for (size_t index = 0; index < corners.size(); ++index) {
            const Point corner = corners[index];
            const auto towards = [&](Point other) {
                const double length = std::hypot(other.x - corner.x, other.y - corner.y);
                const double part = length > 0 ? std::min(radius / length, 0.5) : 0;
                return Point{corner.x + (other.x - corner.x) * part, corner.y + (other.y - corner.y) * part};
            };
            const Point start = towards(corners[(index + corners.size() - 1) % corners.size()]);
            index ? outline.addLineToPoint(start) : outline.moveToPoint(start);
            outline.addQuadCurveToPoint(towards(corners[(index + 1) % corners.size()]), corner);
        }
        outline.closeSubpath();
    }
    return outline;
}
} // namespace morphglass::detail
