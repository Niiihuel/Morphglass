//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Images/Internal/SymbolImage.h"
#include "Source/Images/Internal/PathRasterizer.h"
#include "Source/Images/Internal/VectorGlyphImageSource.h"
#include "Source/Resources/Internal/ResourceArchive.h"
#include "Source/Resources/Internal/ResourceBundleAccess.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace morphglass::detail {
namespace {
constexpr double defaultDisplayScale = 3;

int glyphWeight(ImageSymbolWeight weight) {
    // UltraLight through Black are 1 through 9; unspecified is Regular.
    return weight == ImageSymbolWeight::Unspecified ? static_cast<int>(ImageSymbolWeight::Regular)
                                                    : static_cast<int>(weight);
}

int glyphSizeClass(ImageSymbolScale scale) {
    switch (scale) {
        case ImageSymbolScale::Small:
            return 1;
        case ImageSymbolScale::Large:
            return 3;
        default:
            return 2;
    }
}

// One closed outline of a layer.
struct Outline {
    const VectorGlyph::Layer *layer = nullptr;
    size_t firstVerb = 0;
    size_t verbCount = 0;
    size_t firstPoint = 0;
    size_t pointCount = 0;
    double left = 0;
    double right = 0;
    double bottom = 0;
    // The end points of its curves, which are enough to tell what is inside.
    std::vector<lightmorph::Point> corners;
    size_t depth = 0;
    std::optional<size_t> parent;
};

size_t pointsOf(VectorGlyph::Verb verb) {
    switch (verb) {
        case VectorGlyph::Verb::Move:
        case VectorGlyph::Verb::Line:
            return 1;
        case VectorGlyph::Verb::Quad:
            return 2;
        case VectorGlyph::Verb::Cubic:
            return 3;
        case VectorGlyph::Verb::Close:
            return 0;
    }
    return 0;
}

std::vector<Outline> outlinesOf(const VectorGlyph &glyph) {
    std::vector<Outline> result;
    for (const auto &layer : glyph.layers) {
        size_t point = 0;
        for (size_t verb = 0; verb < layer.verbs.size(); ++verb) {
            if (layer.verbs[verb] == VectorGlyph::Verb::Move) {
                result.push_back({.layer = &layer, .firstVerb = verb, .firstPoint = point});
            }
            const size_t count = pointsOf(layer.verbs[verb]);
            auto &outline = result.back();
            if (count > 0) {
                const size_t last = 2 * (point + count - 1);
                outline.corners.push_back({layer.points[last], layer.points[last + 1]});
            }
            ++outline.verbCount;
            outline.pointCount += count;
            point += count;
        }
    }
    for (auto &outline : result) {
        const auto [left, right] =
            std::ranges::minmax(outline.corners, {}, [](const lightmorph::Point &corner) {
                return corner.x;
            });
        outline.left = left.x;
        outline.right = right.x;
        outline.bottom =
            std::ranges::min(outline.corners, {}, [](const lightmorph::Point &corner) { return corner.y; }).y;
    }
    return result;
}

bool contains(const Outline &outline, lightmorph::Point point) {
    bool inside = false;
    for (size_t index = 0, last = outline.corners.size() - 1; index < outline.corners.size();
         last = index++) {
        const auto &a = outline.corners[index];
        const auto &b = outline.corners[last];
        if ((a.y > point.y) != (b.y > point.y) &&
            point.x < (b.x - a.x) * (point.y - a.y) / (b.y - a.y) + a.x) {
            inside = !inside;
        }
    }
    return inside;
}

// The parts of a symbol that keep their color while the others light up.
size_t fixedParts(std::string_view name) {
    return name.starts_with("speaker.wave") ? 2 : 0;
}
} // namespace

std::shared_ptr<const Image> SymbolImageDescription::image(
    std::shared_ptr<const ResourceBundle> bundle,
    std::string_view name,
    const ImageSymbolConfiguration &configuration,
    std::optional<lightmorph::Color> tint
) {
    const double pointSize = configuration.pointSize.value_or(defaultPointSize);
    const double displayScale = configuration.displayScale.value_or(defaultDisplayScale);
    if (!bundle || !canRasterizeVectorGlyphs() || !std::isfinite(pointSize) || !(pointSize > 0) ||
        !std::isfinite(displayScale) || !(displayScale > 0)) {
        return nullptr;
    }
    const auto &archive = ResourceBundleAccess::archive(*bundle);
    if (!archive.containsVectorGlyph(name)) {
        return nullptr;
    }
    const int weight = glyphWeight(configuration.weight);
    const int sizeClass = glyphSizeClass(configuration.scale);
    const bool hierarchical = configuration.renderingMode == ImageSymbolRenderingMode::Hierarchical;
    const auto color = tint.value_or(lightmorph::Color{0, 0, 0, 1});
    const SymbolImageKey key{
        std::string(name),
        pointSize,
        weight,
        sizeClass,
        hierarchical,
        displayScale,
        tint.has_value(),
        color.red,
        color.green,
        color.blue,
        color.alpha
    };
    auto &caches = ResourceBundleAccess::caches(*bundle);
    std::lock_guard lock(caches.mutex);
    auto &variants = caches.symbols[key];
    std::erase_if(variants, [](const auto &variant) { return variant.expired(); });
    std::shared_ptr<const Image> equivalent;
    for (const auto &variant : variants) {
        if (auto existing = variant.lock()) {
            if (*existing->symbolConfiguration() == configuration) {
                return existing;
            }
            equivalent = std::move(existing);
        }
    }
    std::shared_ptr<Image> image;
    if (equivalent) {
        // Equal raster sizes can have different explicit size, weight or scale overrides.
        image.reset(new Image(equivalent->source(), displayScale));
        image->baselineOffset_ = equivalent->baselineOffset_;
    } else {
        const auto source = VectorGlyphImageSource::create(
            archive.vectorGlyph(name, {weight, sizeClass, hierarchical}), pointSize, displayScale, color
        );
        if (!source) {
            caches.symbols.erase(key);
            return nullptr;
        }
        image.reset(new Image(source, displayScale));
        image->baselineOffset_ = source->baselinePixels() / displayScale;
    }
    image->symbol_ = std::make_shared<const SymbolImageDescription>(
        SymbolImageDescription{std::move(bundle), std::string(name), configuration, tint}
    );
    image->renderingMode_ = tint ? ImageRenderingMode::AlwaysOriginal : ImageRenderingMode::Automatic;
    variants.emplace_back(image);
    if (caches.symbols.size() > caches.symbolPruneThreshold) {
        std::erase_if(caches.symbols, [](const auto &entry) {
            return std::ranges::all_of(entry.second, [](const auto &variant) { return variant.expired(); });
        });
        caches.symbolPruneThreshold = std::max<size_t>(64, caches.symbols.size() * 2);
    }
    return image;
}

std::shared_ptr<const Image> SymbolImageDescription::filled(const std::shared_ptr<const Image> &image) {
    const auto symbol = image ? image->symbol_ : nullptr;
    if (!symbol || symbol->name.ends_with(".fill")) {
        return image;
    }
    auto result = SymbolImageDescription::image(
        symbol->bundle, symbol->name + ".fill", symbol->configuration, symbol->tint
    );
    if (result && image->isHorizontallyFlipped()) {
        result = result->withHorizontallyFlippedOrientation();
    }
    return result ? result->withRenderingMode(image->renderingMode()) : image;
}

SymbolImageDescription::Parts SymbolImageDescription::parts(const Image &image) {
    const auto description = image.symbol_;
    if (!description || !description->bundle) {
        return {};
    }
    const auto &configuration = description->configuration;
    const auto glyph = ResourceBundleAccess::archive(*description->bundle)
                           .vectorGlyph(
                               description->name,
                               {glyphWeight(configuration.weight),
                                glyphSizeClass(configuration.scale),
                                configuration.renderingMode == ImageSymbolRenderingMode::Hierarchical}
                           );
    // What erases a part of the layers below cannot be divided from them.
    if (!glyph || std::ranges::any_of(glyph->layers, [](const auto &layer) {
            return layer.operation == VectorGlyph::Operation::Clear;
        })) {
        return {};
    }
    auto outlines = outlinesOf(*glyph);
    for (size_t index = 0; index < outlines.size(); ++index) {
        for (size_t other = 0; other < outlines.size(); ++other) {
            if (index != other && contains(outlines[other], outlines[index].corners.front())) {
                ++outlines[index].depth;
            }
        }
    }
    // A hole goes with the closest outline around it, and what is inside a hole is on its own.
    std::vector<size_t> roots;
    for (size_t index = 0; index < outlines.size(); ++index) {
        if (outlines[index].depth % 2 == 0) {
            roots.push_back(index);
            continue;
        }
        for (size_t other = 0; other < outlines.size(); ++other) {
            if (outlines[other].depth + 1 == outlines[index].depth &&
                contains(outlines[other], outlines[index].corners.front())) {
                outlines[index].parent = other;
            }
        }
    }
    const double middle = glyph->alignmentWidth / 2;
    const bool centered = std::ranges::all_of(roots, [&](size_t root) {
        return std::abs((outlines[root].left + outlines[root].right) / 2 - middle) <
               glyph->alignmentWidth * 0.1;
    });
    std::ranges::stable_sort(roots, {}, [&](size_t root) {
        return centered ? outlines[root].bottom : outlines[root].left;
    });
    Parts result{{}, std::min(fixedParts(description->name), roots.size())};
    const double displayScale = configuration.displayScale.value_or(defaultDisplayScale);
    for (const size_t root : roots) {
        auto part = std::make_shared<VectorGlyph>(*glyph);
        part->layers.clear();
        VectorGlyph::Layer layer{
            .fillRule = outlines[root].layer->fillRule, .level = outlines[root].layer->level
        };
        for (size_t index = 0; index < outlines.size(); ++index) {
            const auto &outline = outlines[index];
            if (index != root && outline.parent != root) {
                continue;
            }
            const auto verbs = outline.layer->verbs.begin() + static_cast<std::ptrdiff_t>(outline.firstVerb);
            const auto points =
                outline.layer->points.begin() + static_cast<std::ptrdiff_t>(2 * outline.firstPoint);
            layer.verbs.insert(
                layer.verbs.end(), verbs, verbs + static_cast<std::ptrdiff_t>(outline.verbCount)
            );
            layer.points.insert(
                layer.points.end(), points, points + static_cast<std::ptrdiff_t>(2 * outline.pointCount)
            );
        }
        part->layers.push_back(std::move(layer));
        const auto source = VectorGlyphImageSource::create(
            std::move(part),
            configuration.pointSize.value_or(defaultPointSize),
            displayScale,
            description->tint.value_or(lightmorph::Color{0, 0, 0, 1})
        );
        if (!source) {
            return {};
        }
        std::shared_ptr<Image> divided(new Image(source, displayScale));
        divided->renderingMode_ = image.renderingMode_;
        result.images.push_back(
            image.isHorizontallyFlipped() ? divided->withHorizontallyFlippedOrientation() : divided
        );
    }
    return result;
}
} // namespace morphglass::detail
