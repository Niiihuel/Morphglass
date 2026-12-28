//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/HandwritingView/Internal/Letters.h"
#include "Source/Text/TextEditing/TextEditor.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

namespace morphglass::detail::handwriting {
namespace {
// Where the pen goes through, with y upwards, and where it is heading, in degrees from the right. Two in
// the same place turn it.
struct Knot {
    double x;
    double y;
    double heading;
};

using Stroke = std::vector<Knot>;

struct Letter {
    char16_t name;
    // How it begins at the start of a word, and after another letter.
    Stroke lead;
    Stroke join;
    // A sign that is not joined to others has none.
    Stroke body;
    double width;
    // Written once the word is: a dot is a single knot.
    std::vector<Stroke> later;
    // It ends at its top, and not on the line.
    bool endsHigh = false;
    // Where an accent goes.
    double middle = 0.4;
};

struct Accent {
    char16_t name;
    std::vector<Stroke> strokes;
};

constexpr double width = 1.25;
constexpr double slant = 0.13;
// More room between joined letters than they are drawn with.
constexpr double spacing = 0.15;
constexpr double wordSpacing = 0.9;

// Over the top to the open end of a bowl, and back around it to the line.
const Stroke overBowl{{.40, 1, 0}, {.74, .80, -48}};

Stroke bowl(Stroke rest) {
    Stroke result{{.74, .80, 132}, {.40, 1, 180}, {0, .5, 270}, {.38, 0, 0}};
    result.insert(result.end(), rest.begin(), rest.end());
    return result;
}

const std::vector<Letter> &alphabet() {
    const Stroke tall{{-.42, .10, 38}};
    const Stroke low{{-.30, .18, 40}};
    const Stroke hook{{-.26, .62, 60}, {-.05, .98, 0}};
    static const std::vector<Letter> letters{
        {u'a',
         {},
         overBowl,
         bowl({{.76, .52, 76}, {.84, 1, 82}, {.84, 1, 262}, {.79, .36, 268}, {1.02, 0, 0}}),
         1.42},
        {u'b',
         tall,
         {},
         {{.46, 1.52, 84},
          {.27, 2.02, 180},
          {.05, 1.55, 262},
          {0, .45, 270},
          {.34, 0, 0},
          {.72, .50, 90},
          {.38, .97, 180},
          {.38, .97, 0},
          {.66, .82, -38},
          {.90, .74, 0}},
         1.10,
         {},
         true},
        {u'c', {}, overBowl, bowl({}), 1.10},
        {u'd',
         {},
         overBowl,
         bowl({{.76, .52, 76}, {.92, 2.02, 84}, {.92, 2.02, 264}, {.79, .36, 268}, {1.02, 0, 0}}),
         1.42},
        {u'e',
         {{-.22, .22, 22}},
         {},
         {{.14, .40, 20}, {.60, .72, 92}, {.34, 1, 180}, {0, .48, 270}, {.40, 0, 0}},
         .94,
         {},
         false,
         .32},
        {u'f',
         tall,
         {},
         {{.46, 1.52, 84},
          {.27, 2.02, 180},
          {.05, 1.55, 262},
          {-.04, -.5, 268},
          {.12, -.95, 0},
          {.30, -.5, 95},
          {.02, .04, 170},
          {.02, .04, -10},
          {.34, .04, 14}},
         .72},
        {u'g',
         {},
         overBowl,
         bowl(
             {{.76, .52, 76},
              {.84, 1, 82},
              {.84, 1, 262},
              {.72, -.55, 264},
              {.40, -.98, 180},
              {.18, -.70, 80},
              {.80, -.05, 38}}
         ),
         1.22},
        {u'h',
         tall,
         {},
         {{.46, 1.52, 84},
          {.27, 2.02, 180},
          {.05, 1.55, 262},
          {-.05, 0, 266},
          {-.05, 0, 86},
          {.02, .5, 78},
          {.40, 1, 0},
          {.66, .68, 270},
          {.64, .34, 268},
          {.88, 0, 0}},
         1.28},
        {u'i',
         low,
         {},
         {{.12, 1, 80}, {.12, 1, 260}, {.07, .34, 268}, {.30, 0, 0}},
         .72,
         {{{.18, 1.52, 0}}},
         false,
         .16},
        {u'j',
         low,
         {},
         {{.12, 1, 80}, {.12, 1, 260}, {0, -.55, 264}, {-.32, -.98, 180}, {-.54, -.70, 80}, {.08, -.05, 38}},
         .50,
         {{{.18, 1.52, 0}}},
         false,
         .16},
        {u'k',
         tall,
         {},
         {{.46, 1.52, 84},
          {.27, 2.02, 180},
          {.05, 1.55, 262},
          {-.05, 0, 266},
          {-.05, 0, 86},
          {.02, .5, 78},
          {.38, 1, 0},
          {.60, .78, 270},
          {.34, .50, 186},
          {.14, .50, 180},
          {.14, .50, 0},
          {.50, .28, 280},
          {.78, 0, 0}},
         1.18},
        {u'l',
         tall,
         {},
         {{.46, 1.52, 84}, {.27, 2.02, 180}, {.05, 1.55, 262}, {0, .42, 270}, {.32, 0, 0}},
         .80},
        {u'm',
         hook,
         {{.06, .92, 70}},
         {{.10, .70, 268},
          {.05, 0, 266},
          {.05, 0, 86},
          {.12, .55, 76},
          {.42, 1, 0},
          {.62, .70, 268},
          {.57, 0, 266},
          {.57, 0, 86},
          {.64, .55, 76},
          {.94, 1, 0},
          {1.16, .68, 270},
          {1.14, .34, 268},
          {1.38, 0, 0}},
         1.78},
        {u'n',
         hook,
         {{.06, .92, 70}},
         {{.10, .70, 268},
          {.05, 0, 266},
          {.05, 0, 86},
          {.12, .55, 76},
          {.42, 1, 0},
          {.66, .68, 270},
          {.64, .34, 268},
          {.88, 0, 0}},
         1.28,
         {},
         false,
         .36},
        {u'o',
         {{.40, 1, 180}},
         {{.40, 1, 0}, {.54, .97, -16}, {.54, .97, 164}, {.40, 1, 180}},
         {{0, .5, 270},
          {.38, 0, 0},
          {.76, .5, 90},
          {.40, 1, 180},
          {.40, 1, 0},
          {.68, .84, -40},
          {.94, .74, 0}},
         1.14,
         {},
         true},
        {u'p',
         low,
         {},
         {{.12, 1, 80},
          {.12, 1, 260},
          {-.02, -.95, 266},
          {-.02, -.95, 86},
          {.10, .55, 78},
          {.44, 1, 0},
          {.76, .52, 270},
          {.42, 0, 180},
          {.14, .14, 150},
          {.14, .14, -30},
          {.44, 0, 0}},
         1.02},
        {u'q',
         {},
         overBowl,
         bowl(
             {{.76, .52, 76},
              {.84, 1, 82},
              {.84, 1, 262},
              {.74, -.62, 266},
              {.92, -.95, 0},
              {1.06, -.60, 95},
              {.92, -.05, 75}}
         ),
         1.30},
        {u'r',
         low,
         {},
         {{.12, 1.02, 76},
          {.18, 1.10, 0},
          {.34, .92, -20},
          {.54, .88, 0},
          {.60, .66, 268},
          {.57, .32, 268},
          {.80, 0, 0}},
         1.20,
         {},
         false,
         .30},
        {u's',
         low,
         {},
         {{.34, 1, 62},
          {.34, 1, -100},
          {.58, .36, 275},
          {.30, 0, 180},
          {.02, .12, 150},
          {.02, .12, -30},
          {.34, 0, 0}},
         .96,
         {},
         false,
         .34},
        {u't',
         low,
         {},
         {{.20, 1.62, 80}, {.20, 1.62, 260}, {.06, .36, 268}, {.30, 0, 0}},
         .74,
         {{{-.18, 1.08, 0}, {.48, 1.10, 0}}}},
        {u'u',
         low,
         {},
         {{.12, 1, 80},
          {.12, 1, 260},
          {.07, .34, 268},
          {.34, 0, 0},
          {.72, .52, 78},
          {.79, 1, 82},
          {.79, 1, 262},
          {.74, .34, 268},
          {.98, 0, 0}},
         1.38,
         {},
         false,
         .44},
        {u'v',
         hook,
         {{.06, 1, 20}},
         {{.14, .72, 272},
          {.18, .26, 276},
          {.40, 0, 0},
          {.72, .5, 82},
          {.70, 1, 104},
          {.70, 1, -72},
          {.92, .74, 0}},
         1.26,
         {},
         true},
        {u'w',
         hook,
         {{.06, 1, 20}},
         {{.14, .70, 270},
          {.14, .30, 272},
          {.36, 0, 0},
          {.62, .40, 84},
          {.66, .96, 88},
          {.66, .96, 268},
          {.66, .30, 272},
          {.88, 0, 0},
          {1.16, .50, 84},
          {1.15, 1, 100},
          {1.15, 1, -74},
          {1.37, .74, 0}},
         1.70,
         {},
         true},
        {u'x',
         hook,
         {{.06, 1, 20}},
         {{.30, .60, 290}, {.46, .12, 300}, {.70, 0, 0}},
         1.10,
         {{{.70, .96, 215}, {-.02, .04, 225}}}},
        {u'y',
         low,
         {},
         {{.12, 1, 80},
          {.12, 1, 260},
          {.07, .34, 268},
          {.34, 0, 0},
          {.72, .52, 78},
          {.79, 1, 82},
          {.79, 1, 262},
          {.67, -.55, 264},
          {.35, -.98, 180},
          {.13, -.70, 80},
          {.75, -.05, 38}},
         1.17,
         {},
         false,
         .44},
        {u'z',
         {{-.24, .76, 58}, {.02, 1, 0}},
         {{.06, .96, 20}},
         {{.24, 1, 0},
          {.52, .72, 270},
          {.26, .20, 216},
          {.08, .06, 216},
          {.08, .06, 20},
          {.30, .08, -14},
          {.42, -.35, 264},
          {.12, -.96, 180},
          {-.08, -.70, 80},
          {.48, -.05, 38}},
         .90,
         {},
         false,
         .26},
        {u'!', {}, {}, {}, .5, {{{.12, 2, 266}, {.06, .62, 266}}, {{.03, 0, 0}}}},
        {u'.', {}, {}, {}, .4, {{{.03, 0, 0}}}},
        {u'-', {}, {}, {}, .9, {{{0, .5, 0}, {.5, .5, 0}}}},
        {u'\'', {}, {}, {}, .4, {{{.12, 2, 262}, {.08, 1.6, 262}}}},
    };
    return letters;
}

// Around the middle of the letter, above it or below.
const std::vector<Accent> &accents() {
    static const std::vector<Accent> accents{
        {u'\u0300', {{{-.12, 1.62, -48}, {.10, 1.34, -58}}}},
        {u'\u0301', {{{-.10, 1.34, 58}, {.12, 1.62, 48}}}},
        {u'\u0302', {{{-.22, 1.36, 52}, {0, 1.62, 40}, {0, 1.62, -52}, {.20, 1.36, -52}}}},
        {u'\u0303', {{{-.30, 1.38, 55}, {-.12, 1.52, 0}, {.10, 1.42, 0}, {.28, 1.58, 55}}}},
        {u'\u0308', {{{-.17, 1.48, 0}}, {{.17, 1.48, 0}}}},
        {u'\u030A', {{{0, 1.34, 0}, {.15, 1.49, 90}, {0, 1.64, 180}, {-.15, 1.49, 270}, {0, 1.34, 0}}}},
        {u'\u030C', {{{-.20, 1.62, -52}, {0, 1.36, -40}, {0, 1.36, 52}, {.22, 1.62, 52}}}},
        {u'\u0327', {{{0, 0, 270}, {.12, -.22, 300}, {-.02, -.42, 190}}}},
    };
    return accents;
}

// Letters apart from their accents, and small.
std::u16string decomposed(std::string_view text) {
    static constexpr std::u16string_view whole = u"àáâãäåçèéêëìíîïñòóôõöùúûüýÿćčěńňřśšůźž’";
    static constexpr std::u16string_view bases = u"aaaaaaceeeeiiiinooooouuuuyyccennrssuzz'";
    static constexpr std::u16string_view marks =
        u"\u0300\u0301\u0302\u0303\u0308\u030A\u0327\u0300\u0301\u0302\u0308\u0300\u0301\u0302\u0308\u0303"
        u"\u0300\u0301\u0302\u0303\u0308\u0300\u0301\u0302\u0308\u0301\u0308\u0301\u030C\u030C\u0301\u030C"
        u"\u030C\u0301\u030C\u030A\u0301\u030C ";
    static_assert(whole.size() == bases.size() && whole.size() == marks.size());
    std::u16string result;
    for (char16_t character : utf16FromUTF8(text)) {
        if ((character >= u'A' && character <= u'Z') || (character >= u'\u00C0' && character <= u'\u00DD')) {
            character += 0x20;
        }
        const size_t index = whole.find(character);
        if (index == std::u16string_view::npos) {
            result += character;
            continue;
        }
        result += bases[index];
        if (marks[index] != u' ') {
            result += marks[index];
        }
    }
    return result;
}

template <typename Sign> const Sign *find(const std::vector<Sign> &signs, char16_t name) {
    const auto found = std::ranges::find(signs, name, &Sign::name);
    return found == signs.end() ? nullptr : &*found;
}

// How far the handles of a curve go for its length, from the angles its ends make with the line between
// them (Hobby's formula).
double handle(double here, double there) {
    const double root = std::numbers::sqrt2;
    const double five = std::sqrt(5.0);
    const double turn = 2 + root * (std::sin(here) - std::sin(there) / 16) *
                                (std::sin(there) - std::sin(here) / 16) * (std::cos(here) - std::cos(there));
    return std::min(
        1.2, turn / (3 * (1 + (five - 1) / 2 * std::cos(here) + (3 - five) / 2 * std::cos(there)))
    );
}

lightmorph::path::Vec2 placed(double x, double y) {
    return {width * x + slant * y, -y};
}

void add(const Stroke &stroke, lightmorph::Path &path) {
    path.moveToPoint(placed(stroke.front().x, stroke.front().y));
    if (stroke.size() == 1) {
        // Too short to be seen: its round ends are the dot.
        path.addLineToPoint(placed(stroke.front().x + 1e-3, stroke.front().y));
        return;
    }
    for (size_t index = 1; index < stroke.size(); ++index) {
        const auto &from = stroke[index - 1];
        const auto &to = stroke[index];
        const double x = to.x - from.x;
        const double y = to.y - from.y;
        const double length = std::hypot(x, y);
        if (length < 1e-6) {
            continue;
        }
        const double line = std::atan2(y, x);
        const double start = from.heading * std::numbers::pi / 180;
        const double end = to.heading * std::numbers::pi / 180;
        const double out = std::remainder(start - line, 2 * std::numbers::pi);
        const double in = std::remainder(line - end, 2 * std::numbers::pi);
        const double first = handle(out, in) * length;
        const double second = handle(in, out) * length;
        path.addCurveToPoint(
            placed(to.x, to.y),
            placed(from.x + first * std::cos(start), from.y + first * std::sin(start)),
            placed(to.x - second * std::cos(end), to.y - second * std::sin(end))
        );
    }
}
} // namespace

bool canWrite(std::string_view text) {
    return std::ranges::all_of(decomposed(text), [](char16_t character) {
        return character == u' ' || find(alphabet(), character) || find(accents(), character);
    });
}

lightmorph::Path letters(std::string_view text) {
    lightmorph::Path path;
    Stroke word;
    std::vector<Stroke> later;
    const Letter *previous = nullptr;
    double x = 0;
    double start = 0;
    const auto append = [&](const Stroke &knots) {
        for (const auto &knot : knots) {
            word.push_back({x + knot.x, knot.y, knot.heading});
        }
    };
    const auto addLater = [&](const std::vector<Stroke> &strokes, double origin) {
        for (auto stroke : strokes) {
            for (auto &knot : stroke) {
                knot.x += origin;
            }
            later.push_back(std::move(stroke));
        }
    };
    const auto finish = [&] {
        if (!word.empty()) {
            const auto last = word.back();
            const bool high = previous && previous->endsHigh;
            word.push_back({last.x + .52, last.y + (high ? .12 : .30), high ? 32.0 : 48.0});
            add(word, path);
        }
        for (const auto &stroke : later) {
            add(stroke, path);
        }
        word.clear();
        later.clear();
        previous = nullptr;
    };
    for (const char16_t character : decomposed(text)) {
        if (const auto *accent = find(accents(), character)) {
            if (previous) {
                // It takes the place of the dot.
                if ((previous->name == u'i' || previous->name == u'j') && !later.empty()) {
                    later.pop_back();
                }
                addLater(accent->strokes, start + previous->middle);
            }
            continue;
        }
        const auto *letter = find(alphabet(), character);
        if (!letter || letter->body.empty()) {
            finish();
            if (letter) {
                addLater(letter->later, x);
                finish();
            }
            x += letter ? letter->width : wordSpacing;
            continue;
        }
        start = x;
        append(previous ? letter->join : letter->lead);
        if (previous && previous->endsHigh && letter->name == u'e') {
            // From above it goes straight to the loop.
            word.back().heading = -24;
            append({letter->body.begin() + 1, letter->body.end()});
        } else {
            append(letter->body);
        }
        addLater(letter->later, x);
        x += letter->width + spacing;
        previous = letter;
    }
    finish();
    return path;
}
} // namespace morphglass::detail::handwriting
