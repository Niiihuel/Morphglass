//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/Label/Internal/TextTransition.h"
#include "Scene/ImageContent.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace morphglass::detail {
namespace {
// SwiftUI's numeric text as it looks, not measured. In heights of the line.
constexpr double rollDistance = 0.55;
constexpr double rollBlur = 0.12;
constexpr double rollScale = 0.6;
// Each character starts this part of the transition after the one before, up to a limit.
constexpr double stagger = 0.06;
constexpr double longestDelay = 0.3;
// Longer texts fade: nobody follows their characters.
constexpr size_t longest = 128;

bool isDigit(const std::string &text) {
    return text.size() == 1 && text[0] >= '0' && text[0] <= '9';
}

// The bytes of the code point that begins at an index.
size_t codePointLength(const std::string &text, size_t index) {
    const auto byte = static_cast<unsigned char>(text[index]);
    const size_t length = byte < 0x80 ? 1 : byte < 0xE0 ? 2 : byte < 0xF0 ? 3 : 4;
    return std::min(length, text.size() - index);
}
} // namespace

TextTransition::~TextTransition() {
    for (const auto &item : items_) {
        item.layer->removeFromSuperlayer();
    }
}

std::vector<TextTransition::Pair>
TextTransition::pairs(const std::vector<std::string> &from, const std::vector<std::string> &to) {
    // The longest run of characters that both texts have, digits aside.
    const size_t rows = from.size();
    const size_t columns = to.size();
    std::vector<size_t> lengths((rows + 1) * (columns + 1), 0);
    const auto at = [&](size_t row, size_t column) -> size_t & {
        return lengths[row * (columns + 1) + column];
    };
    const auto same = [&](size_t row, size_t column) {
        return from[row] == to[column] && !isDigit(from[row]);
    };
    for (size_t row = rows; row-- > 0;) {
        for (size_t column = columns; column-- > 0;) {
            at(row, column) = same(row, column) ? at(row + 1, column + 1) + 1
                                                : std::max(at(row + 1, column), at(row, column + 1));
        }
    }
    std::vector<Pair> result;
    size_t gapRow = 0;
    size_t gapColumn = 0;
    const auto pair = [&](size_t firstRow, size_t row, size_t firstColumn, size_t column) {
        const size_t left = row - firstRow;
        const size_t right = column - firstColumn;
        for (size_t place = std::max(left, right); place > 0; --place) {
            Pair next;
            if (place <= left) {
                next.first = row - place;
            }
            if (place <= right) {
                next.second = column - place;
            }
            result.push_back(next);
        }
    };
    // Between two of them numbers are paired from the right, unit with unit, and apart from what follows
    // them.
    const auto closeGap = [&](size_t row, size_t column) {
        const auto end = [](const std::vector<std::string> &texts, size_t first, size_t last) {
            while (last > first && !isDigit(texts[last - 1])) {
                --last;
            }
            return last;
        };
        size_t rowEnd = end(from, gapRow, row);
        size_t columnEnd = end(to, gapColumn, column);
        if (rowEnd == gapRow || columnEnd == gapColumn) {
            rowEnd = row;
            columnEnd = column;
        }
        pair(gapRow, rowEnd, gapColumn, columnEnd);
        pair(rowEnd, row, columnEnd, column);
    };
    size_t row = 0;
    size_t column = 0;
    while (row < rows && column < columns) {
        if (same(row, column)) {
            closeGap(row, column);
            result.push_back({row, column});
            gapRow = ++row;
            gapColumn = ++column;
        } else if (at(row + 1, column) >= at(row, column + 1)) {
            ++row;
        } else {
            ++column;
        }
    }
    closeGap(rows, columns);
    return result;
}

bool TextTransition::countsDown(const std::string &from, const std::string &to) {
    // shortcut: a point is a decimal point and a comma separates thousands, until labels know their locale.
    const auto number = [](const std::string &text) -> std::optional<double> {
        std::string digits;
        for (const char character : text) {
            const bool digit = character >= '0' && character <= '9';
            if (digit || (character == '.' && !digits.empty()) || (character == '-' && digits.empty())) {
                digits += character;
            } else if (character != ',' && std::any_of(digits.begin(), digits.end(), [](char previous) {
                           return previous >= '0' && previous <= '9';
                       })) {
                break;
            } else if (character != ',') {
                digits.clear();
            }
        }
        char *end = nullptr;
        const double value = std::strtod(digits.c_str(), &end);
        return end != digits.c_str() ? std::optional(value) : std::nullopt;
    };
    const auto before = number(from);
    const auto after = number(to);
    return before && after && *after < *before;
}

std::vector<TextTransition::Character> TextTransition::characters(const Line &line, bool divides) {
    std::vector<Character> result;
    if (!line.layout || line.layout->lines().empty()) {
        return result;
    }
    const auto &metrics = line.layout->lines().front();
    const Character whole{line.text, metrics.baseline.x, metrics.width};
    if (!divides || line.text.size() > longest || metrics.truncated || line.layout->lines().size() > 1) {
        return {whole};
    }
    const auto caret = [&](size_t offset) { return line.layout->typesetLayout().caretOffsets(0, offset); };
    size_t utf16 = 0;
    for (size_t index = 0; index < line.text.size();) {
        const size_t begin = index;
        const auto start = caret(utf16);
        std::optional<typeset::CaretOffsets> end;
        // A character ends where a caret may be again.
        do {
            const size_t length = codePointLength(line.text, index);
            index += length;
            utf16 += length == 4 ? 2 : 1;
            end = caret(utf16);
        } while (!end && index < line.text.size());
        // Text that runs to the left is not divided.
        if (!start || !end || end->primary < start->primary) {
            return {whole};
        }
        result.push_back(
            {line.text.substr(begin, index - begin), start->primary, end->primary - start->primary}
        );
    }
    return result;
}

TextTransition::Item TextTransition::item(const Line &line, const Character &character) const {
    Item result;
    result.layer = std::make_shared<lightmorph::Layer>();
    result.blur = std::make_shared<lightmorph::BlurFilter>();
    result.blur->setRadius(0);
    result.layer->setFilters({result.blur});
    // The whole line is drawn, moved so that only the character is seen.
    const lightmorph::Size size{std::max(character.width, 1 / line.scale), line.size.height};
    if (const auto image = line.layout->image(size, line.scale, {-character.x, line.offset})) {
        result.layer->setContent(image->makeContent());
    }
    result.layer->setBounds({0, 0, size.width, size.height});
    result.from.x = result.to.x = character.x + size.width / 2 - line.anchor * line.size.width;
    result.shown = result.from;
    return result;
}

void TextTransition::leave(const Line &line, const ContentTransition &transition) {
    transition_ = transition;
    if (waiting_) {
        return;
    }
    line_ = line;
    waiting_ = true;
}

void TextTransition::arrive(lightmorph::Layer &owner, const Line &line) {
    const bool numeric = transition_.kind == ContentTransition::Kind::NumericText;
    auto next = characters(line, numeric);
    anchor_ = line.anchor;
    if (!waiting_) {
        // The same text in another place: what moves to it goes on.
        for (auto &item : items_) {
            if (item.index && next.size() == current_.size()) {
                const auto &character = next[*item.index];
                item.to.x = character.x + character.width / 2 - line.anchor * line.size.width;
            }
        }
        current_ = std::move(next);
        return;
    }
    waiting_ = false;
    auto previous = characters(line_, numeric);
    // One text whole and the other in characters have nothing to pair.
    const bool divided = previous.size() != 1 || next.size() != 1;
    std::vector<Item> before(previous.size());
    std::vector<Item> items;
    for (auto &item : items_) {
        // What has not finished to arrive or to leave goes on from where it is.
        item.from = item.shown;
        item.delay = 0;
        if (item.index && *item.index < before.size() && current_.size() == previous.size()) {
            before[*item.index] = std::move(item);
        } else {
            item.index.reset();
            item.to.opacity = 0;
            items.push_back(std::move(item));
        }
    }
    for (size_t index = 0; index < before.size(); ++index) {
        if (!before[index].layer) {
            before[index] = item(line_, previous[index]);
        }
    }
    const auto texts = [](const std::vector<Character> &characters) {
        std::vector<std::string> result;
        for (const auto &character : characters) {
            result.push_back(character.text);
        }
        return result;
    };
    const double sign = transition_.countsDown.value_or(countsDown(line_.text, line.text)) ? -1 : 1;
    const double height =
        line.layout && !line.layout->lines().empty() ? line.layout->size().height : line_.size.height;
    const double distance = numeric && divided ? sign * rollDistance * height : 0;
    const double blur = numeric ? rollBlur * height : 0;
    const double scale = numeric ? rollScale : 1;
    double delay = 0;
    for (const auto &[from, to] : pairs(texts(previous), texts(next))) {
        if (from && to && previous[*from].text == next[*to].text) {
            // The same character moves, in the color and the size it has now.
            auto kept = item(line, next[*to]);
            kept.from = before[*from].from;
            kept.index = to;
            before[*from].layer->removeFromSuperlayer();
            items.push_back(std::move(kept));
            continue;
        }
        if (from) {
            auto &leaving = before[*from];
            leaving.to = {leaving.from.x, -distance, 0, blur, scale};
            leaving.delay = delay;
            leaving.index.reset();
            items.push_back(std::move(leaving));
        }
        if (to) {
            auto arriving = item(line, next[*to]);
            arriving.from = {arriving.to.x, distance, 0, blur, scale};
            arriving.delay = delay;
            arriving.index = to;
            items.push_back(std::move(arriving));
        }
        delay = numeric ? std::min(delay + stagger, longestDelay) : 0;
    }
    items_ = std::move(items);
    current_ = std::move(next);
    for (const auto &item : items_) {
        if (!item.layer->superlayer()) {
            owner.addSublayer(item.layer);
        }
    }
}

void TextTransition::update(double progress, lightmorph::Size size) {
    for (auto &item : items_) {
        // Every character ends with the transition, and a spring takes it past its end.
        const double own = std::max(0.0, (progress - item.delay) / (1 - item.delay));
        const double bounded = std::min(own, 1.0);
        auto &shown = item.shown;
        shown.x = std::lerp(item.from.x, item.to.x, own);
        shown.y = std::lerp(item.from.y, item.to.y, own);
        shown.opacity = std::lerp(item.from.opacity, item.to.opacity, bounded);
        shown.blur = std::lerp(item.from.blur, item.to.blur, bounded);
        shown.scale = std::lerp(item.from.scale, item.to.scale, bounded);
        item.layer->setOpacity(shown.opacity);
        item.blur->setRadius(shown.blur);
        item.layer->setTransform(lightmorph::Transform3D::scale(shown.scale, shown.scale));
        item.layer->setPosition({shown.x + anchor_ * size.width, shown.y + size.height / 2});
    }
}
} // namespace morphglass::detail
