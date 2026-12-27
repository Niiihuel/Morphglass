//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Typeset/Platform/Web/CanvasText.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <pango/pangocairo.h>
#if CAIRO_HAS_SVG_SURFACE
#include <cairo-svg.h>
#endif
#include <tuple>
#include <unordered_map>

// The text engine of the Linux build: Pango shapes and segments, Cairo draws. It stands behind the interface
// the browser's canvas has, so both share their fonts and line layout (Platform/Web). A point is one Cairo
// unit, and nothing is hinted or rounded: text has the same metrics at every scale.
namespace typeset::detail::canvas {
namespace {
// Inter, or Adwaita Sans, which derives from it, where installed: the free faces closest to Apple's system
// font. The desktop's UI font otherwise.
constexpr const char *systemFamilies = "Inter Variable,Inter,Adwaita Sans,system-ui,sans-serif";

// Of the drawings these have for each size, the one for a font's.
double opticalSize(double pointSize) {
    return std::round(std::clamp(pointSize, 14.0, 32.0));
}

constexpr size_t maximumCachedTextLength = 128;
constexpr size_t maximumCachedTexts = 4096;

template <auto Release> struct Releaser {
    template <typename T> void operator()(T *value) const {
        Release(value);
    }
};

using GlyphString = std::unique_ptr<PangoGlyphString, Releaser<pango_glyph_string_free>>;
using FontHandle = std::unique_ptr<PangoFont, Releaser<g_object_unref>>;
using CairoHandle = std::unique_ptr<cairo_t, Releaser<cairo_destroy>>;

// Glyphs in visual order.
struct ShapedText {
    struct Run {
        FontHandle font;
        GlyphString glyphs;
        double x = 0;
    };

    std::vector<Run> runs;
    double width = 0;
    bool hasColorGlyphs = false;
};

// Pango's objects belong to one thread at a time, and fonts can be used from any: `mutex` guards them all.
struct Engine {
    struct Face {
        PangoFontDescription *description;
        // Added after every cluster in one of the faces close to Apple's.
        int tracking = 0;
        std::optional<FontMetrics> metrics;
    };

    struct Key {
        int font;
        int kern;
        bool rightToLeft;
        std::u16string text;

        bool operator==(const Key &) const = default;
    };

    struct KeyHash {
        size_t operator()(const Key &key) const {
            const size_t traits = static_cast<size_t>(key.font) * 31 + static_cast<size_t>(key.kern) * 2;
            return std::hash<std::u16string>()(key.text) ^ (traits + key.rightToLeft) * 0x9E3779B97F4A7C15;
        }
    };

    std::recursive_mutex mutex;
    PangoContext *context;
    std::vector<Face> faces;
    std::map<std::tuple<std::string, double, int, bool>, int> indices;
    std::unordered_map<Key, std::shared_ptr<const ShapedText>, KeyHash> texts;

    Engine() {
        PangoFontMap *map = pango_cairo_font_map_new();
        context = pango_font_map_create_context(map);
        g_object_unref(map);
        cairo_font_options_t *options = cairo_font_options_create();
#if CAIRO_HAS_SVG_SURFACE
        // Cairo draws glyphs between pixels, but on an image it clips them to their bounds at whole ones,
        // which cuts their edges off. Only the options of a vector surface turn that rounding off.
        cairo_surface_t *vector = cairo_svg_surface_create(nullptr, 1, 1);
        cairo_surface_get_font_options(vector, options);
        cairo_surface_destroy(vector);
#endif
        cairo_font_options_set_antialias(options, CAIRO_ANTIALIAS_GRAY);
        cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_NONE);
        cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
        pango_cairo_context_set_font_options(context, options);
        cairo_font_options_destroy(options);
        pango_context_set_round_glyph_positions(context, false);
    }
};

// Never destroyed: fonts in static storage outlive any order of destruction.
Engine &engine() {
    static Engine &shared = *new Engine;
    return shared;
}

// What sets the faces closest to Apple's as wide as it, in thousandths of the size: measured with
// script/fonts/Widths.swift.
double systemTracking(double pointSize, int weight) {
    static constexpr std::array<std::pair<double, double>, 13> bySize{{
        {8, 21.5},
        {11, 2},
        {14, -14.6},
        {17, -22.5},
        {19, -21.4},
        {20, -26.6},
        {22, -28.2},
        {24, -25.9},
        {28, -16.7},
        {32, -8.8},
        {36, -11.2},
        {48, -14.1},
        {96, -21.5},
    }};
    // More for each weight from 100 to 900, at the smallest and the largest optical size.
    static constexpr std::array<double, 9> small{-1.7, -3.9, -0.8, 0, 6.9, 11.1, 18, 28.9, 37.5};
    static constexpr std::array<double, 9> large{5.1, -0.2, 1.5, 0, 4.4, 5.7, 10.1, 18.3, 23.6};
    const double size = std::clamp(pointSize, bySize.front().first, bySize.back().first);
    const auto next = std::ranges::lower_bound(
        bySize.begin() + 1, bySize.end(), size, {}, &std::pair<double, double>::first
    );
    const auto previous = next - 1;
    const auto index = static_cast<size_t>(std::clamp(weight / 100, 1, 9) - 1);
    return (std::lerp(
                previous->second, next->second, (size - previous->first) / (next->first - previous->first)
            ) +
            std::lerp(small[index], large[index], (opticalSize(pointSize) - 14) / 18)) *
           pointSize / 1000;
}

bool isCloseToApple(PangoFont *font) {
    PangoFontDescription *description = pango_font_describe(font);
    const char *family = pango_font_description_get_family(description);
    const bool result = family && (g_str_has_prefix(family, "Inter") || g_str_equal(family, "Adwaita Sans"));
    pango_font_description_free(description);
    return result;
}

std::string utf8(std::u16string text) {
    // GLib stops at a null character.
    std::replace(text.begin(), text.end(), u'\0', u'\uFFFD');
    glong length = 0;
    gchar *bytes = g_utf16_to_utf8(
        reinterpret_cast<const gunichar2 *>(text.data()),
        static_cast<glong>(text.size()),
        nullptr,
        &length,
        nullptr
    );
    std::string result = bytes ? std::string(bytes, static_cast<size_t>(length)) : std::string();
    g_free(bytes);
    return result;
}

std::shared_ptr<const ShapedText> makeShapedText(const Engine::Key &key) {
    // A canvas shows every ASCII space character as a space.
    std::u16string characters = key.text;
    for (char16_t &character : characters) {
        if (character == '\t' || character == '\n' || character == '\f' || character == '\r') {
            character = ' ';
        }
    }
    const std::string text = utf8(std::move(characters));
    const int length = static_cast<int>(text.size());
    auto result = std::make_shared<ShapedText>();
    PangoAttrList *attributes = pango_attr_list_new();
    pango_attr_list_insert(attributes, pango_attr_font_desc_new(engine().faces[key.font].description));
    if (key.kern != 0) {
        // Only turns ligatures off: the space itself is added below, after every cluster.
        pango_attr_list_insert(attributes, pango_attr_letter_spacing_new(key.kern));
    }
    GList *logical = pango_itemize_with_base_dir(
        engine().context,
        key.rightToLeft ? PANGO_DIRECTION_RTL : PANGO_DIRECTION_LTR,
        text.c_str(),
        0,
        length,
        attributes,
        nullptr
    );
    GList *visual = pango_reorder_items(logical);
    int x = 0;
    for (GList *entry = visual; entry; entry = entry->next) {
        auto *item = static_cast<PangoItem *>(entry->data);
        if (!item->analysis.font) {
            continue;
        }
        ShapedText::Run run;
        run.glyphs.reset(pango_glyph_string_new());
        pango_shape_item(item, text.c_str(), length, nullptr, run.glyphs.get(), PANGO_SHAPE_NONE);
        const int count = run.glyphs->num_glyphs;
        const int tracking = engine().faces[key.font].tracking;
        const int spacing = key.kern + (tracking && isCloseToApple(item->analysis.font) ? tracking : 0);
        for (int index = 0; index < count; ++index) {
            PangoGlyphInfo &glyph = run.glyphs->glyphs[index];
            if (index + 1 == count || run.glyphs->glyphs[index + 1].attr.is_cluster_start) {
                glyph.geometry.width += spacing;
            }
            result->hasColorGlyphs |= glyph.attr.is_color;
        }
        run.font.reset(PANGO_FONT(g_object_ref(item->analysis.font)));
        run.x = pango_units_to_double(x);
        x += pango_glyph_string_get_width(run.glyphs.get());
        result->runs.push_back(std::move(run));
    }
    result->width = pango_units_to_double(x);
    g_list_free(logical);
    g_list_free_full(visual, [](gpointer item) { pango_item_free(static_cast<PangoItem *>(item)); });
    pango_attr_list_unref(attributes);
    return result;
}

// shortcut: text over the cached length is shaped on every measurement, so breaking one very long paragraph
// is quadratic; shape a paragraph once and measure from its clusters when TextView arrives.
std::shared_ptr<const ShapedText>
shapedText(int font, const char16_t *text, size_t length, double kern, bool rightToLeft) {
    Engine &shared = engine();
    Engine::Key key{font, pango_units_from_double(kern), rightToLeft, std::u16string(text, length)};
    if (length > maximumCachedTextLength) {
        return makeShapedText(key);
    }
    if (const auto found = shared.texts.find(key); found != shared.texts.end()) {
        return found->second;
    }
    if (shared.texts.size() >= maximumCachedTexts) {
        shared.texts.clear();
    }
    auto shaped = makeShapedText(key);
    shared.texts.emplace(std::move(key), shaped);
    return shaped;
}

double inkHeight(int font, char16_t character) {
    const auto shaped = shapedText(font, &character, 1, 0, false);
    if (shaped->runs.empty()) {
        return 0;
    }
    PangoRectangle ink;
    pango_glyph_string_extents(shaped->runs[0].glyphs.get(), shaped->runs[0].font.get(), &ink, nullptr);
    return pango_units_to_double(-ink.y);
}

struct Drawing {
    std::vector<uint8_t> pixels;
    CairoHandle context;
};

thread_local Drawing drawing;
} // namespace

int fontIndex(const std::string &family, double pointSize, int weight, bool italic) {
    Engine &shared = engine();
    const std::lock_guard lock(shared.mutex);
    const auto [entry, isNew] = shared.indices.try_emplace(
        {family, pointSize, weight, italic}, static_cast<int>(shared.faces.size())
    );
    if (isNew) {
        PangoFontDescription *description = pango_font_description_new();
        pango_font_description_set_family(description, family.empty() ? systemFamilies : family.c_str());
        pango_font_description_set_absolute_size(description, pointSize * PANGO_SCALE);
        pango_font_description_set_weight(description, static_cast<PangoWeight>(weight));
        pango_font_description_set_style(description, italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
        int tracking = 0;
        if (family.empty()) {
            const auto variations = "opsz=" + std::to_string(std::lround(opticalSize(pointSize)));
            pango_font_description_set_variations(description, variations.c_str());
            tracking = pango_units_from_double(systemTracking(pointSize, weight));
        }
        shared.faces.push_back({description, tracking, std::nullopt});
    }
    return entry->second;
}

std::vector<std::string> families() {
    Engine &shared = engine();
    const std::lock_guard lock(shared.mutex);
    PangoFontFamily **list = nullptr;
    int count = 0;
    pango_context_list_families(shared.context, &list, &count);
    std::vector<std::string> names;
    for (int index = 0; index < count; ++index) {
        const std::string name = pango_font_family_get_name(list[index]);
        // Pango's names for whatever family is set up for each, not families of their own.
        if (name != "Sans" && name != "Serif" && name != "Monospace" && name != "System-ui") {
            names.push_back(name);
        }
    }
    g_free(list);
    return names;
}

std::vector<FontFace> faces(const std::string &family) {
    Engine &shared = engine();
    const std::lock_guard lock(shared.mutex);
    PangoFontFamily **list = nullptr;
    int count = 0;
    pango_context_list_families(shared.context, &list, &count);
    std::vector<FontFace> found;
    for (int index = 0; index < count && found.empty(); ++index) {
        if (g_ascii_strcasecmp(pango_font_family_get_name(list[index]), family.c_str()) != 0) {
            continue;
        }
        PangoFontFace **members = nullptr;
        int memberCount = 0;
        pango_font_family_list_faces(list[index], &members, &memberCount);
        for (const bool normalWidth : {true, false}) {
            for (int member = 0; member < memberCount; ++member) {
                PangoFontDescription *description = pango_font_face_describe(members[member]);
                if ((pango_font_description_get_stretch(description) == PANGO_STRETCH_NORMAL) ==
                        normalWidth &&
                    !pango_font_face_is_synthesized(members[member])) {
                    const int weight = (pango_font_description_get_weight(description) + 50) / 100;
                    found.push_back({
                        pango_font_face_get_face_name(members[member]),
                        static_cast<FontWeight>(std::clamp(weight, 1, 9) - 1),
                        pango_font_description_get_style(description) != PANGO_STYLE_NORMAL,
                    });
                }
                pango_font_description_free(description);
            }
        }
        g_free(members);
    }
    g_free(list);
    return found;
}

FontMetrics fontMetrics(int font) {
    Engine &shared = engine();
    const std::lock_guard lock(shared.mutex);
    if (!shared.faces[font].metrics) {
        FontMetrics result;
        const FontHandle face(pango_context_load_font(shared.context, shared.faces[font].description));
        if (face) {
            PangoFontMetrics *metrics = pango_font_get_metrics(face.get(), nullptr);
            result.ascent = pango_units_to_double(pango_font_metrics_get_ascent(metrics));
            result.descent = pango_units_to_double(pango_font_metrics_get_descent(metrics));
            pango_font_metrics_unref(metrics);
            result.capHeight = inkHeight(font, u'H');
            result.xHeight = inkHeight(font, u'x');
        }
        shared.faces[font].metrics = result;
    }
    return *shared.faces[font].metrics;
}

double measure(int font, const char16_t *text, size_t length, double kern) {
    if (length == 0) {
        return 0;
    }
    const std::lock_guard lock(engine().mutex);
    return shapedText(font, text, length, kern, false)->width;
}

std::vector<uint8_t> segment(const char16_t *text, size_t length) {
    const std::string bytes = utf8(std::u16string(text, length));
    const auto count = static_cast<int>(g_utf8_strlen(bytes.data(), static_cast<gssize>(bytes.size())));
    std::vector<PangoLogAttr> attributes(static_cast<size_t>(count) + 1);
    pango_get_log_attrs(
        bytes.data(),
        static_cast<int>(bytes.size()),
        -1,
        pango_language_get_default(),
        attributes.data(),
        count + 1
    );
    std::vector<uint8_t> flags(length + 1);
    size_t position = 0;
    for (const PangoLogAttr &attribute : attributes) {
        if (position > length) {
            break;
        }
        flags[position] = static_cast<uint8_t>(
            (attribute.is_cursor_position ? GraphemeBoundary : 0) |
            (attribute.is_line_break ? LineBreakOpportunity : 0)
        );
        const bool isPair = position < length && (text[position] & 0xFC00) == 0xD800;
        position += isPair ? 2 : 1;
    }
    flags[length] |= GraphemeBoundary;
    return flags;
}

void beginDrawing(
    size_t width,
    size_t height,
    double scale,
    double originX,
    double originY,
    double clipWidth,
    double clipHeight
) {
    drawing.pixels.assign(width * height * 4, 0);
    // Cairo's ARGB32 is a native-endian word: BGRA in memory on every platform Linux builds for here.
    cairo_surface_t *surface = cairo_image_surface_create_for_data(
        drawing.pixels.data(),
        CAIRO_FORMAT_ARGB32,
        static_cast<int>(width),
        static_cast<int>(height),
        static_cast<int>(width * 4)
    );
    drawing.context.reset(cairo_create(surface));
    cairo_surface_destroy(surface);
    cairo_t *context = drawing.context.get();
    cairo_translate(context, -originX, -originY);
    cairo_scale(context, scale, scale);
    cairo_rectangle(context, 0, 0, clipWidth, clipHeight);
    cairo_clip(context);
}

void drawText(
    int font,
    const char16_t *text,
    size_t length,
    double kern,
    double x,
    double y,
    Color color,
    bool rightToLeft
) {
    if (length == 0) {
        return;
    }
    const std::lock_guard lock(engine().mutex);
    const auto shaped = shapedText(font, text, length, kern, rightToLeft);
    cairo_t *context = drawing.context.get();
    // Cairo draws color glyphs opaque whatever the source's alpha is.
    const double groupAlpha = shaped->hasColorGlyphs ? std::clamp(color.alpha, 0.0, 1.0) : 1;
    if (groupAlpha < 1) {
        cairo_push_group(context);
        color.alpha = 1;
    }
    cairo_set_source_rgba(context, color.red, color.green, color.blue, color.alpha);
    // Glyphs go to the quarters of a pixel that Cairo would round them to only after taking their bounds, and
    // lines to whole pixels.
    double scale = 1;
    double skew = 0;
    cairo_user_to_device_distance(context, &scale, &skew);
    y = std::round(y * scale) / scale;
    for (const auto &run : shaped->runs) {
        const GlyphString glyphs(pango_glyph_string_copy(run.glyphs.get()));
        double position = x + run.x;
        for (int index = 0; index < glyphs->num_glyphs; ++index) {
            PangoGlyphGeometry &geometry = glyphs->glyphs[index].geometry;
            const double glyphX = position + pango_units_to_double(geometry.x_offset);
            const double drawn = std::round(glyphX * scale * 4) / 4 / scale;
            geometry.x_offset += pango_units_from_double(drawn - glyphX);
            position += pango_units_to_double(geometry.width);
        }
        // Not cairo_move_to: it rounds to 1/256 pixel, where glyphs sit between two subpixel positions and
        // the region drawn decides which one they take.
        cairo_save(context);
        cairo_translate(context, x + run.x, y);
        cairo_new_path(context);
        pango_cairo_show_glyph_string(context, run.font.get(), glyphs.get());
        cairo_restore(context);
    }
    if (groupAlpha < 1) {
        cairo_pop_group_to_source(context);
        cairo_paint_with_alpha(context, groupAlpha);
    }
}

std::vector<uint8_t> finishDrawing(size_t, size_t, PixelRect) {
    cairo_surface_flush(cairo_get_target(drawing.context.get()));
    drawing.context.reset();
    return std::move(drawing.pixels);
}
} // namespace typeset::detail::canvas
