//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Typeset/Platform/Web/CanvasText.h"
#include "Typeset/Platform/Internal/SystemTracking.h"
#include "Typeset/Platform/Windows/PixelCanvas.h"
#include <algorithm>
#include <cmath>
#include <d2d1helper.h>
#include <dwrite_3.h>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <tuple>
#include <unordered_map>

// Of the ICU that comes with Windows since 10's version 1903, whose header is not in every toolchain.
extern "C" {
struct UBreakIterator;
UBreakIterator *ubrk_open(int type, const char *locale, const char16_t *text, int32_t length, int *status);
int32_t ubrk_next(UBreakIterator *iterator);
void ubrk_close(UBreakIterator *iterator);
}

// The text engine of the Windows build: DirectWrite shapes, ICU segments and Direct2D draws. It stands behind
// the interface the browser's canvas has, as Linux's (Platform/Linux/CanvasText.cpp). A point is one
// device-independent pixel, and nothing is hinted or rounded: text has the same metrics at every scale.
namespace typeset::detail::canvas {
namespace {
using Microsoft::WRL::ComPtr;

constexpr size_t maximumCachedTextLength = 128;
constexpr size_t maximumCachedTexts = 4096;
// Above this size in pixels glyphs are filled as shapes: the ones kept as pictures would be too large.
constexpr double outlineSize = 100;

struct GlyphRun {
    ComPtr<IDWriteFontFace> face;
    float size = 0;
    std::vector<UINT16> glyphs;
    std::vector<FLOAT> advances;
    std::vector<DWRITE_GLYPH_OFFSET> offsets;
    UINT32 level = 0;
    bool isColor = false;
    // Its left edge and its width.
    double x = 0;
    double width = 0;

    DWRITE_GLYPH_RUN description() const {
        return {
            face.Get(),
            size,
            static_cast<UINT32>(glyphs.size()),
            glyphs.data(),
            advances.data(),
            offsets.data(),
            FALSE,
            level
        };
    }

    // Where the first of its glyphs begins: a right-to-left run goes on to the left.
    float origin(double left) const {
        return static_cast<float>(level % 2 ? left + x + width : left + x);
    }
};

struct ShapedText {
    std::vector<GlyphRun> runs;
    double width = 0;
};

// Takes the glyphs that DirectWrite laid out. It lives on the stack.
class RunCollector final : public IDWriteTextRenderer {
    public:
    // Where a cluster ends, by glyph.
    std::vector<std::pair<GlyphRun, std::vector<bool>>> runs;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID identifier, void **object) override {
        const bool known = identifier == __uuidof(IUnknown) || identifier == __uuidof(IDWritePixelSnapping) ||
                           identifier == __uuidof(IDWriteTextRenderer);
        *object = known ? this : nullptr;
        return known ? S_OK : E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return 1;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        return 1;
    }

    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void *, BOOL *disabled) override {
        *disabled = TRUE;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void *, DWRITE_MATRIX *transform) override {
        *transform = {1, 0, 0, 1, 0, 0};
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void *, FLOAT *pixels) override {
        *pixels = 1;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE DrawGlyphRun(
        void *,
        FLOAT x,
        FLOAT,
        DWRITE_MEASURING_MODE,
        const DWRITE_GLYPH_RUN *run,
        const DWRITE_GLYPH_RUN_DESCRIPTION *text,
        IUnknown *
    ) override {
        const size_t count = run->glyphCount;
        GlyphRun result;
        result.face = run->fontFace;
        result.size = run->fontEmSize;
        result.level = run->bidiLevel;
        result.glyphs.assign(run->glyphIndices, run->glyphIndices + count);
        result.advances.assign(run->glyphAdvances, run->glyphAdvances + count);
        result.offsets.resize(count);
        if (run->glyphOffsets) {
            std::copy_n(run->glyphOffsets, count, result.offsets.begin());
        }
        result.width = std::accumulate(result.advances.begin(), result.advances.end(), 0.0);
        result.x = run->bidiLevel % 2 ? x - result.width : x;
        std::vector<bool> ends(count + 1);
        for (UINT32 index = 0; index < text->stringLength; ++index) {
            ends[std::min<size_t>(text->clusterMap[index], count)] = true;
        }
        ends[count] = true;
        // A cluster ends where the next one begins.
        ends.erase(ends.begin());
        runs.emplace_back(std::move(result), std::move(ends));
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE
    DrawUnderline(void *, FLOAT, FLOAT, const DWRITE_UNDERLINE *, IUnknown *) override {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE
    DrawStrikethrough(void *, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH *, IUnknown *) override {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE
    DrawInlineObject(void *, FLOAT, FLOAT, IDWriteInlineObject *, BOOL, BOOL, IUnknown *) override {
        return S_OK;
    }
};

std::string utf8(const std::wstring &text) {
    const auto length = static_cast<int>(text.size());
    std::string result(
        static_cast<size_t>(
            WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr)
        ),
        '\0'
    );
    WideCharToMultiByte(
        CP_UTF8, 0, text.data(), length, result.data(), static_cast<int>(result.size()), nullptr, nullptr
    );
    return result;
}

std::wstring utf16(const std::string &text) {
    const auto length = static_cast<int>(text.size());
    std::wstring result(
        static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0)), L'\0'
    );
    MultiByteToWideChar(CP_UTF8, 0, text.data(), length, result.data(), static_cast<int>(result.size()));
    return result;
}

// The name in English, by which fonts are asked for, or the first one.
std::wstring nameIn(IDWriteLocalizedStrings *names) {
    UINT32 index = 0;
    UINT32 length = 0;
    BOOL exists = FALSE;
    if (!names || FAILED(names->FindLocaleName(L"en-us", &index, &exists))) {
        return {};
    }
    index = exists ? index : 0;
    if (FAILED(names->GetStringLength(index, &length))) {
        return {};
    }
    std::wstring name(length + 1, L'\0');
    names->GetString(index, name.data(), length + 1);
    name.resize(length);
    return name;
}

struct Engine {
    struct Face {
        ComPtr<IDWriteTextFormat> format;
        ComPtr<IDWriteFontFace> font;
        // Added after every cluster in one of the faces close to Apple's.
        double tracking = 0;
    };

    struct Key {
        int font;
        double kern;
        bool rightToLeft;
        std::u16string text;

        bool operator==(const Key &) const = default;
    };

    struct KeyHash {
        size_t operator()(const Key &key) const {
            const size_t traits = static_cast<size_t>(key.font) * 31 + std::hash<double>()(key.kern) * 2;
            return std::hash<std::u16string>()(key.text) ^ (traits + key.rightToLeft) * 0x9E3779B97F4A7C15;
        }
    };

    // Guards what is kept here; the system's factories can be used from any thread.
    std::recursive_mutex mutex;
    ComPtr<IDWriteFactory2> text;
    ComPtr<IDWriteFontCollection> fonts;
    ComPtr<IDWriteTypography> withoutLigatures;
    ComPtr<IDWriteRenderingParams> rendering;
    ComPtr<IDWriteRenderingParams> outlineRendering;
    std::vector<Face> faces;
    std::map<std::tuple<std::string, double, int, bool>, int> indices;
    std::unordered_map<Key, std::shared_ptr<const ShapedText>, KeyHash> texts;

    Engine() {
        DWriteCreateFactory(
            DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory2),
            reinterpret_cast<IUnknown **>(text.GetAddressOf())
        );
        if (!text) {
            return;
        }
        text->GetSystemFontCollection(fonts.GetAddressOf());
        text->CreateTypography(withoutLigatures.GetAddressOf());
        withoutLigatures->AddFontFeature({DWRITE_FONT_FEATURE_TAG_STANDARD_LIGATURES, 0});
        withoutLigatures->AddFontFeature({DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_LIGATURES, 0});
        // Coverage as it is: neither thickened nor moved to the pixels.
        const auto parameters = [&](DWRITE_RENDERING_MODE mode, ComPtr<IDWriteRenderingParams> &result) {
            ComPtr<IDWriteRenderingParams2> created;
            text->CreateCustomRenderingParams(
                1,
                0,
                0,
                0,
                DWRITE_PIXEL_GEOMETRY_FLAT,
                mode,
                DWRITE_GRID_FIT_MODE_DISABLED,
                created.GetAddressOf()
            );
            result = created;
        };
        parameters(DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, rendering);
        parameters(DWRITE_RENDERING_MODE_OUTLINE, outlineRendering);
    }

    ComPtr<IDWriteFontFamily> family(const std::wstring &name) const {
        UINT32 index = 0;
        BOOL exists = FALSE;
        ComPtr<IDWriteFontFamily> result;
        if (fonts && SUCCEEDED(fonts->FindFamilyName(name.c_str(), &index, &exists)) && exists) {
            fonts->GetFontFamily(index, result.GetAddressOf());
        }
        return result;
    }
};

// Never destroyed: fonts in static storage outlive any order of destruction.
Engine &engine() {
    static Engine &shared = *new Engine;
    return shared;
}

// Inter, the free face closest to Apple's system font, where installed. Windows 11's own otherwise, whose
// drawings for each size are families of their own, or that of the versions before.
std::wstring systemFamily(double pointSize) {
    const wchar_t *own = pointSize <= 12  ? L"Segoe UI Variable Small"
                         : pointSize < 20 ? L"Segoe UI Variable Text"
                                          : L"Segoe UI Variable Display";
    for (const wchar_t *name : {L"Inter Variable", L"Inter", own, L"Segoe UI"}) {
        if (engine().family(name)) {
            return name;
        }
    }
    // Wine has this one.
    return L"Tahoma";
}

bool isCloseToApple(IDWriteFontFace *face) {
    ComPtr<IDWriteFont> font;
    ComPtr<IDWriteFontFamily> family;
    ComPtr<IDWriteLocalizedStrings> names;
    return SUCCEEDED(engine().fonts->GetFontFromFontFace(face, font.GetAddressOf())) &&
           SUCCEEDED(font->GetFontFamily(family.GetAddressOf())) &&
           SUCCEEDED(family->GetFamilyNames(names.GetAddressOf())) &&
           nameIn(names.Get()).starts_with(L"Inter");
}

std::shared_ptr<const ShapedText> makeShapedText(const Engine::Key &key) {
    Engine &shared = engine();
    const auto &face = shared.faces[key.font];
    auto result = std::make_shared<ShapedText>();
    // A canvas shows every ASCII space character as a space.
    std::wstring characters(key.text.begin(), key.text.end());
    for (wchar_t &character : characters) {
        if (character == '\t' || character == '\n' || character == '\f' || character == '\r') {
            character = ' ';
        }
    }
    const auto length = static_cast<UINT32>(characters.size());
    ComPtr<IDWriteTextLayout> layout;
    if (!face.format || FAILED(shared.text->CreateTextLayout(
                            characters.data(), length, face.format.Get(), 0, 0, layout.GetAddressOf()
                        ))) {
        return result;
    }
    if (key.rightToLeft) {
        layout->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
    }
    if (key.kern != 0) {
        layout->SetTypography(shared.withoutLigatures.Get(), {0, length});
    }
    RunCollector collector;
    DWRITE_TEXT_METRICS metrics{};
    layout->Draw(nullptr, &collector, 0, 0);
    layout->GetMetrics(&metrics);
    std::ranges::sort(collector.runs, {}, [](const auto &run) { return run.first.x; });
    double x = 0;
    double laidOut = 0;
    for (auto &[run, ends] : collector.runs) {
        laidOut += run.width;
        const double spacing =
            key.kern + (face.tracking != 0 && isCloseToApple(run.face.Get()) ? face.tracking : 0);
        for (size_t index = 0; index < run.advances.size(); ++index) {
            if (ends[index]) {
                run.advances[index] += static_cast<FLOAT>(spacing);
                run.width += spacing;
            }
        }
        run.x = x;
        x += run.width;
        ComPtr<IDWriteColorGlyphRunEnumerator> layers;
        const auto description = run.description();
        run.isColor = SUCCEEDED(shared.text->TranslateColorGlyphRun(
            0, 0, &description, nullptr, DWRITE_MEASURING_MODE_NATURAL, nullptr, 0, layers.GetAddressOf()
        ));
        result->runs.push_back(std::move(run));
    }
    // With the spaces at the end, if they are not among the glyphs.
    result->width = x + std::max(0.0, metrics.widthIncludingTrailingWhitespace - laidOut);
    return result;
}

// shortcut: as on Linux, text over the cached length is shaped on every measurement.
std::shared_ptr<const ShapedText>
shapedText(int font, const char16_t *text, size_t length, double kern, bool rightToLeft) {
    Engine &shared = engine();
    Engine::Key key{font, kern, rightToLeft, std::u16string(text, length)};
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

struct Drawing {
    PixelCanvas canvas;
    double scale = 1;
};

thread_local Drawing drawing;

void drawGlyphs(const DWRITE_GLYPH_RUN &run, float x, float y, const D2D1_COLOR_F &color) {
    ComPtr<ID2D1SolidColorBrush> brush;
    ID2D1RenderTarget *target = drawing.canvas.target();
    if (SUCCEEDED(target->CreateSolidColorBrush(color, brush.GetAddressOf()))) {
        target->DrawGlyphRun({x, y}, &run, brush.Get(), DWRITE_MEASURING_MODE_NATURAL);
    }
}

// Glyphs that are drawn in layers of their own colors, or of the text's.
void drawColorGlyphs(const DWRITE_GLYPH_RUN &run, float x, float y, const D2D1_COLOR_F &color) {
    ComPtr<IDWriteColorGlyphRunEnumerator> layers;
    if (FAILED(
            engine().text->TranslateColorGlyphRun(
                x, y, &run, nullptr, DWRITE_MEASURING_MODE_NATURAL, nullptr, 0, layers.GetAddressOf()
            )
        )) {
        return;
    }
    BOOL has = FALSE;
    const DWRITE_COLOR_GLYPH_RUN *layer = nullptr;
    while (SUCCEEDED(layers->MoveNext(&has)) && has && SUCCEEDED(layers->GetCurrentRun(&layer))) {
        const auto &own = layer->runColor;
        drawGlyphs(
            layer->glyphRun,
            layer->baselineOriginX,
            layer->baselineOriginY,
            layer->paletteIndex == 0xFFFF ? color : D2D1_COLOR_F{own.r, own.g, own.b, own.a}
        );
    }
}
} // namespace

int fontIndex(const std::string &family, double pointSize, int weight, bool italic) {
    Engine &shared = engine();
    const std::lock_guard lock(shared.mutex);
    const auto [entry, isNew] = shared.indices.try_emplace(
        {family, pointSize, weight, italic}, static_cast<int>(shared.faces.size())
    );
    if (!isNew) {
        return entry->second;
    }
    Engine::Face face;
    if (shared.fonts) {
        const auto systemName = systemFamily(pointSize);
        const auto asked = utf16(family);
        auto found = family.empty() ? nullptr : shared.family(asked);
        const auto &name = found ? asked : systemName;
        found = found ? found : shared.family(systemName);
        const auto style = italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;
        const auto size = static_cast<FLOAT>(pointSize);
        shared.text->CreateTextFormat(
            name.c_str(),
            nullptr,
            static_cast<DWRITE_FONT_WEIGHT>(weight),
            style,
            DWRITE_FONT_STRETCH_NORMAL,
            size,
            L"",
            face.format.GetAddressOf()
        );
        if (face.format) {
            face.format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            ComPtr<IDWriteTextFormat3> axes;
            if (SUCCEEDED(face.format.As(&axes))) {
                axes->SetAutomaticFontAxes(DWRITE_AUTOMATIC_FONT_AXES_OPTICAL_SIZE);
            }
        }
        ComPtr<IDWriteFont> font;
        if (found && SUCCEEDED(found->GetFirstMatchingFont(
                         static_cast<DWRITE_FONT_WEIGHT>(weight),
                         DWRITE_FONT_STRETCH_NORMAL,
                         style,
                         font.GetAddressOf()
                     ))) {
            font->CreateFontFace(face.font.GetAddressOf());
        }
        if (family.empty() && systemName.starts_with(L"Inter")) {
            face.tracking = systemTracking(pointSize, weight);
        }
    }
    shared.faces.push_back(std::move(face));
    return entry->second;
}

std::vector<std::string> families() {
    const auto &fonts = engine().fonts;
    std::vector<std::string> result;
    for (UINT32 index = 0; fonts && index < fonts->GetFontFamilyCount(); ++index) {
        ComPtr<IDWriteFontFamily> family;
        ComPtr<IDWriteLocalizedStrings> names;
        if (SUCCEEDED(fonts->GetFontFamily(index, family.GetAddressOf())) &&
            SUCCEEDED(family->GetFamilyNames(names.GetAddressOf()))) {
            result.push_back(utf8(nameIn(names.Get())));
        }
    }
    return result;
}

std::vector<FontFace> faces(const std::string &family) {
    const auto found = engine().family(utf16(family));
    std::vector<FontFace> result;
    for (const bool normalWidth : {true, false}) {
        for (UINT32 index = 0; found && index < found->GetFontCount(); ++index) {
            ComPtr<IDWriteFont> font;
            ComPtr<IDWriteLocalizedStrings> names;
            if (FAILED(found->GetFont(index, font.GetAddressOf())) ||
                (font->GetStretch() == DWRITE_FONT_STRETCH_NORMAL) != normalWidth ||
                font->GetSimulations() != DWRITE_FONT_SIMULATIONS_NONE ||
                FAILED(font->GetFaceNames(names.GetAddressOf()))) {
                continue;
            }
            const int weight = (static_cast<int>(font->GetWeight()) + 50) / 100;
            result.push_back({
                utf8(nameIn(names.Get())),
                static_cast<FontWeight>(std::clamp(weight, 1, 9) - 1),
                font->GetStyle() != DWRITE_FONT_STYLE_NORMAL,
            });
        }
    }
    return result;
}

FontMetrics fontMetrics(int font) {
    Engine &shared = engine();
    const std::lock_guard lock(shared.mutex);
    const auto &face = shared.faces[font];
    if (!face.font || !face.format) {
        return {};
    }
    DWRITE_FONT_METRICS metrics;
    face.font->GetMetrics(&metrics);
    const double unit = face.format->GetFontSize() / static_cast<double>(metrics.designUnitsPerEm);
    return {metrics.ascent * unit, metrics.descent * unit, metrics.capHeight * unit, metrics.xHeight * unit};
}

double measure(int font, const char16_t *text, size_t length, double kern) {
    if (length == 0) {
        return 0;
    }
    const std::lock_guard lock(engine().mutex);
    return shapedText(font, text, length, kern, false)->width;
}

std::vector<uint8_t> segment(const char16_t *text, size_t length) {
    // The kinds of boundaries of ICU: UBRK_CHARACTER and UBRK_LINE.
    static constexpr std::pair<int, uint8_t> kinds[]{{0, GraphemeBoundary}, {2, LineBreakOpportunity}};
    std::vector<uint8_t> flags(length + 1);
    flags[0] = GraphemeBoundary;
    for (const auto &[kind, flag] : kinds) {
        int status = 0;
        UBreakIterator *iterator = ubrk_open(kind, nullptr, text, static_cast<int32_t>(length), &status);
        if (!iterator) {
            continue;
        }
        for (int32_t position = ubrk_next(iterator); position >= 0; position = ubrk_next(iterator)) {
            flags[static_cast<size_t>(position)] |= flag;
        }
        ubrk_close(iterator);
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
    drawing = {PixelCanvas(width, height), scale};
    ID2D1RenderTarget *target = drawing.canvas.target();
    if (!target) {
        return;
    }
    const auto size = static_cast<FLOAT>(scale);
    target->SetTransform(
        D2D1::Matrix3x2F::Scale(size, size) *
        D2D1::Matrix3x2F::Translation(static_cast<FLOAT>(-originX), static_cast<FLOAT>(-originY))
    );
    target->PushAxisAlignedClip(
        D2D1::RectF(0, 0, static_cast<FLOAT>(clipWidth), static_cast<FLOAT>(clipHeight)),
        D2D1_ANTIALIAS_MODE_PER_PRIMITIVE
    );
    target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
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
    ID2D1RenderTarget *target = drawing.canvas.target();
    if (length == 0 || !target) {
        return;
    }
    Engine &shared = engine();
    std::shared_ptr<const ShapedText> shaped;
    {
        const std::lock_guard lock(shared.mutex);
        shaped = shapedText(font, text, length, kern, rightToLeft);
    }
    const D2D1_COLOR_F ink{
        static_cast<FLOAT>(color.red),
        static_cast<FLOAT>(color.green),
        static_cast<FLOAT>(color.blue),
        static_cast<FLOAT>(color.alpha)
    };
    // Lines go to whole pixels.
    const auto baseline = static_cast<float>(std::round(y * drawing.scale) / drawing.scale);
    for (const auto &run : shaped->runs) {
        const auto description = run.description();
        const float origin = run.origin(x);
        target->SetTextRenderingParams(
            run.size * drawing.scale > outlineSize ? shared.outlineRendering.Get() : shared.rendering.Get()
        );
        if (!run.isColor) {
            drawGlyphs(description, origin, baseline, ink);
            continue;
        }
        // Its layers are over one another, so they fade together.
        ComPtr<ID2D1Layer> group;
        const bool fades = ink.a < 1 && SUCCEEDED(target->CreateLayer(group.GetAddressOf()));
        if (fades) {
            auto parameters = D2D1::LayerParameters();
            parameters.opacity = ink.a;
            target->PushLayer(parameters, group.Get());
        }
        drawColorGlyphs(description, origin, baseline, {ink.r, ink.g, ink.b, 1});
        if (fades) {
            target->PopLayer();
        }
    }
}

std::vector<uint8_t> finishDrawing(size_t width, size_t height, PixelRect) {
    Drawing finished = std::exchange(drawing, {});
    if (const auto target = finished.canvas.target()) {
        target->PopAxisAlignedClip();
    }
    auto pixels = finished.canvas.finish();
    pixels.resize(width * height * 4);
    return pixels;
}
} // namespace typeset::detail::canvas
