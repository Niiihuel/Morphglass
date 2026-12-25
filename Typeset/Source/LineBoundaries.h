//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Typeset/TextLayout.h"
#include <algorithm>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace typeset::detail {
// A boundary between composed characters, and where a caret there stands from the line's start.
struct LineBoundary {
    size_t offset = 0;
    CaretOffsets position;
};

struct LineBoundaryRequest {
    std::u16string_view text;
    // The composed characters' boundaries in the line, ascending.
    std::vector<size_t> boundaries;
    // Where the drawn runs begin: the first is the line's start. Runs lie in logical order, and the
    // characters of each in visual order.
    std::vector<size_t> runs;
    // The end of the text without its trailing spaces, and without its separator.
    size_t contentEnd = 0;
    size_t textEnd = 0;
    bool rightToLeft = false;
    std::function<double(size_t, size_t)> measure;
    bool (*isRightToLeft)(char32_t) = nullptr;
    bool (*isLeftToRight)(char32_t) = nullptr;
};

// The canvases draw a run in visual order but don't tell where its characters went, so this orders them
// again: the implicit part of the Unicode Bidirectional Algorithm (UAX #9), by composed characters. shortcut:
// explicit embeddings, overrides and isolates count as neutral, add rules X1 to X8 when a text with those
// controls needs exact carets.
class LineBoundaryResolver {
    public:
    explicit LineBoundaryResolver(const LineBoundaryRequest &request) : r_(request) {}

    std::vector<LineBoundary> resolve() const {
        std::vector<LineBoundary> result;
        double x = 0;
        for (size_t index = 0; index < r_.runs.size(); ++index) {
            const size_t start = r_.runs[index];
            const size_t end = index + 1 < r_.runs.size() ? r_.runs[index + 1] : r_.textEnd;
            auto run = resolveRun(start, end, x);
            // Two runs meet at a boundary with an edge of each.
            if (!result.empty() && !run.empty()) {
                result.back().position.secondary = run.front().position.primary;
                run.erase(run.begin());
            }
            result.insert(result.end(), run.begin(), run.end());
            x += r_.measure(start, end);
        }
        std::erase_if(result, [&](const LineBoundary &entry) {
            return !std::binary_search(r_.boundaries.begin(), r_.boundaries.end(), entry.offset);
        });
        // The separator has no width.
        const auto last = result.empty() ? CaretOffsets{} : result.back().position;
        for (const size_t boundary : r_.boundaries) {
            if (boundary > r_.textEnd || result.empty()) {
                result.push_back({boundary, last});
            }
        }
        return result;
    }

    private:
    enum class Kind { Left, Right, Number, ArabicNumber, NumberSeparator, NumberSign, Neutral };

    char32_t characterAt(size_t index) const {
        const char32_t unit = r_.text[index];
        return unit >= 0xD800 && unit <= 0xDBFF && index + 1 < r_.text.size()
                   ? 0x10000 + ((unit - 0xD800) << 10) + (r_.text[index + 1] - 0xDC00)
                   : unit;
    }

    Kind kindOf(char32_t c) const {
        if ((c >= '0' && c <= '9') || (c >= 0x06F0 && c <= 0x06F9)) {
            return Kind::Number;
        }
        if ((c >= 0x0660 && c <= 0x0669) || c == 0x066B || c == 0x066C) {
            return Kind::ArabicNumber;
        }
        if (c == '.' || c == ',' || c == ':' || c == '/' || c == '+' || c == '-' || c == 0x00A0) {
            return Kind::NumberSeparator;
        }
        if (c == '%' || c == '#' || c == '$' || (c >= 0x00A2 && c <= 0x00A5) || c == 0x00B0 ||
            (c >= 0x20A0 && c <= 0x20CF)) {
            return Kind::NumberSign;
        }
        return r_.isRightToLeft(c) ? Kind::Right : r_.isLeftToRight(c) ? Kind::Left : Kind::Neutral;
    }

    static bool isArabic(char32_t c) {
        return (c >= 0x0600 && c <= 0x08FF) || (c >= 0xFB50 && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF);
    }

    // The embedding level of each character between two of `edges`.
    std::vector<int> levels(const std::vector<size_t> &edges) const {
        const size_t count = edges.size() - 1;
        const Kind base = r_.rightToLeft ? Kind::Right : Kind::Left;
        std::vector<Kind> kinds(count);
        for (size_t i = 0; i < count; ++i) {
            kinds[i] = kindOf(characterAt(edges[i]));
        }
        // Numbers (W2, W4 to W7).
        Kind strong = base;
        bool arabic = false;
        for (size_t i = 0; i < count; ++i) {
            if (kinds[i] == Kind::Left || kinds[i] == Kind::Right) {
                strong = kinds[i];
                arabic = strong == Kind::Right && isArabic(characterAt(edges[i]));
            } else if (kinds[i] == Kind::Number && arabic) {
                kinds[i] = Kind::ArabicNumber;
            } else if (
                kinds[i] == Kind::NumberSeparator && i > 0 && i + 1 < count &&
                (kinds[i - 1] == Kind::Number || kinds[i - 1] == Kind::ArabicNumber) &&
                kinds[i + 1] == Kind::Number
            ) {
                kinds[i] = kinds[i - 1];
            }
        }
        for (size_t i = 0; i < count; ++i) {
            if (kinds[i] == Kind::NumberSign) {
                size_t end = i;
                while (end < count && kinds[end] == Kind::NumberSign) {
                    ++end;
                }
                const bool number =
                    (i > 0 && kinds[i - 1] == Kind::Number) || (end < count && kinds[end] == Kind::Number);
                std::fill(kinds.begin() + i, kinds.begin() + end, number ? Kind::Number : Kind::Neutral);
                i = end - 1;
            } else if (kinds[i] == Kind::NumberSeparator) {
                kinds[i] = Kind::Neutral;
            }
        }
        strong = base;
        for (auto &kind : kinds) {
            if (kind == Kind::Left || kind == Kind::Right) {
                strong = kind;
            } else if (kind == Kind::Number && strong == Kind::Left) {
                kind = Kind::Left;
            }
        }
        // Neutrals take the direction of both neighbors, or the paragraph's (N1, N2).
        const auto direction = [](Kind kind) { return kind == Kind::Left ? Kind::Left : Kind::Right; };
        for (size_t i = 0; i < count; ++i) {
            if (kinds[i] != Kind::Neutral) {
                continue;
            }
            size_t end = i;
            while (end < count && kinds[end] == Kind::Neutral) {
                ++end;
            }
            const Kind before = i > 0 ? direction(kinds[i - 1]) : base;
            const Kind after = end < count ? direction(kinds[end]) : base;
            std::fill(kinds.begin() + i, kinds.begin() + end, before == after ? before : base);
            i = end - 1;
        }
        const int baseLevel = r_.rightToLeft ? 1 : 0;
        std::vector<int> result(count);
        for (size_t i = 0; i < count; ++i) {
            result[i] = edges[i] >= r_.contentEnd ? baseLevel
                        : kinds[i] == Kind::Right ? 1
                        : kinds[i] == Kind::Left  ? baseLevel * 2
                                                  : 2;
        }
        return result;
    }

    std::vector<LineBoundary> resolveRun(size_t start, size_t end, double origin) const {
        std::vector<size_t> edges{start};
        for (const size_t boundary : r_.boundaries) {
            if (boundary > start && boundary < end) {
                edges.push_back(boundary);
            }
        }
        if (end == start) {
            return {{start, {origin, origin}}};
        }
        edges.push_back(end);
        const auto level = levels(edges);
        const size_t count = level.size();

        struct Span {
            size_t first, last;
            int level;
            double x = 0, width = 0;
        };

        std::vector<Span> spans;
        for (size_t i = 0; i < count; ++i) {
            // Trailing spaces hang past the line's end, apart from what they follow.
            const bool hangs = edges[i] == r_.contentEnd && i > 0;
            if (spans.empty() || spans.back().level != level[i] || hangs) {
                spans.push_back({i, i, level[i]});
            }
            spans.back().last = i + 1;
        }
        std::vector<size_t> order(spans.size());
        for (size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
            spans[i].width = r_.measure(edges[spans[i].first], edges[spans[i].last]);
        }
        for (int current = 2; current > 0; --current) {
            for (size_t i = 0; i < order.size(); ++i) {
                size_t last = i;
                while (last < order.size() && spans[order[last]].level >= current) {
                    ++last;
                }
                if (last > i) {
                    std::reverse(order.begin() + i, order.begin() + last);
                    i = last;
                }
            }
        }
        double x = origin;
        if (r_.rightToLeft && end > r_.contentEnd) {
            x -= r_.measure(std::max(start, r_.contentEnd), end);
        }
        for (const size_t index : order) {
            spans[index].x = x;
            x += spans[index].width;
        }
        std::vector<LineBoundary> result;
        for (size_t index = 0; index < spans.size(); ++index) {
            const auto &span = spans[index];
            const bool reversed = span.level % 2 != 0;
            for (size_t i = span.first; i <= span.last; ++i) {
                const double along = r_.measure(edges[span.first], edges[i]);
                const double position = span.x + (reversed ? span.width - along : along);
                if (i > span.first || result.empty()) {
                    result.push_back({edges[i], {position, position}});
                    continue;
                }
                // The caret stands first where a character of the paragraph's direction would go.
                auto &shared = result.back().position;
                shared.secondary = position;
                if (reversed == r_.rightToLeft && (spans[index - 1].level % 2 != 0) != r_.rightToLeft) {
                    std::swap(shared.primary, shared.secondary);
                }
            }
        }
        return result;
    }

    const LineBoundaryRequest &r_;
};

inline std::optional<HitTestResult>
hitLine(const std::vector<LineBoundary> &boundaries, size_t line, double x, bool inside) {
    HitTestResult result{0, line, inside};
    std::optional<double> nearest;
    for (const auto &[offset, position] : boundaries) {
        const double distance = std::min(std::abs(x - position.primary), std::abs(x - position.secondary));
        if (!nearest || distance < *nearest) {
            nearest = distance;
            result.utf16Offset = offset;
        }
    }
    return nearest ? std::optional(result) : std::nullopt;
}
} // namespace typeset::detail
