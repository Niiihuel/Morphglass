//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Images/Image.h"
#include "Source/Images/Internal/SymbolAccessibilityLabel.h"
#include "Morphglass/Resources/ResourceBundle.h"
#include "Source/Images/Internal/EncodedImageSource.h"
#include "Source/Images/Internal/HorizontallyFlippedImageSource.h"
#include "Source/Images/Internal/SymbolImage.h"
#include "Source/Images/Internal/TintedImageSource.h"
#include "Source/Resources/Internal/ResourceBundleAccess.h"
#include <cmath>
#include <fstream>
#include <mutex>

namespace morphglass {
namespace {
std::shared_ptr<const Image> fromEncoded(std::vector<uint8_t> bytes, double scale) {
    const auto owner = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
    return Image::fromSource(detail::EncodedImageSource::create(owner, *owner), scale);
}
} // namespace

Image::Image(std::shared_ptr<const lightmorph::ImageSource> source, double scale)
    : source_(std::move(source)), scale_(scale) {}

std::shared_ptr<const Image>
Image::fromSource(std::shared_ptr<const lightmorph::ImageSource> source, double scale) {
    if (!source || !std::isfinite(scale) || scale <= 0) {
        return nullptr;
    }
    const auto size = source->pixelSize();
    if (!std::isfinite(size.width) || !std::isfinite(size.height) || size.width <= 0 || size.height <= 0) {
        return nullptr;
    }
    return std::shared_ptr<const Image>(new Image(std::move(source), scale));
}

std::shared_ptr<const Image> Image::fromData(std::span<const uint8_t> data, double scale) {
    if (data.empty() || !std::isfinite(scale) || scale <= 0) {
        return nullptr;
    }
    return fromEncoded({data.begin(), data.end()}, scale);
}

std::shared_ptr<const Image> Image::fromFile(const std::filesystem::path &path, double scale) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return nullptr;
    }
    const auto size = file.tellg();
    if (size <= 0 || size > 64 * 1024 * 1024) {
        return nullptr;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char *>(bytes.data()), size)) {
        return nullptr;
    }
    return fromEncoded(std::move(bytes), scale);
}

std::shared_ptr<const Image> Image::named(
    std::string_view name, const ResourceBundle &bundle, const ImageSymbolConfiguration &configuration
) {
    const auto &archive = detail::ResourceBundleAccess::archive(bundle);
    if (archive.containsVectorGlyph(name)) {
        return detail::SymbolImageDescription::image(
            bundle.shared_from_this(), name, configuration, std::nullopt
        );
    }
    const double preferredScale = configuration.displayScale.value_or(3);
    if (!std::isfinite(preferredScale) || preferredScale <= 0) {
        return nullptr;
    }
    // The smallest scale at least as large as requested, otherwise the largest.
    const auto variants = archive.imageVariants(name);
    const detail::ImageVariant *selected = nullptr;
    for (const auto &variant : variants) {
        selected = &variant;
        if (variant.scale >= preferredScale) {
            break;
        }
    }
    if (!selected) {
        return nullptr;
    }
    auto &caches = detail::ResourceBundleAccess::caches(bundle);
    std::lock_guard lock(caches.mutex);
    if (auto image = caches.images[selected->index].lock()) {
        return image;
    }
    auto image = fromSource(
        detail::EncodedImageSource::create(bundle.shared_from_this(), selected->data, true), selected->scale
    );
    caches.images[selected->index] = image;
    return image;
}

std::shared_ptr<const Image>
Image::systemNamed(std::string_view name, const ImageSymbolConfiguration &configuration) {
    auto bundle = ResourceBundle::system();
    return bundle
               ? detail::SymbolImageDescription::image(std::move(bundle), name, configuration, std::nullopt)
               : nullptr;
}

lightmorph::Size Image::size() const {
    const auto pixels = pixelSize();
    return {pixels.width / scale_, pixels.height / scale_};
}

lightmorph::Size Image::pixelSize() const {
    return source_->pixelSize();
}

double Image::scale() const {
    return scale_;
}

const std::shared_ptr<const lightmorph::ImageSource> &Image::source() const {
    return source_;
}

std::shared_ptr<lightmorph::ImageContent> Image::makeContent() const {
    auto content = std::make_shared<lightmorph::ImageContent>(source_);
    content->setScale(scale_);
    return content;
}

std::shared_ptr<lightmorph::ImageContent> Image::sharedContent() const {
    static std::mutex mutex;
    std::lock_guard lock(mutex);
    auto content = content_.lock();
    if (!content) {
        content_ = content = makeContent();
    }
    return content;
}

std::string Image::accessibilityLabel() const {
    return symbol_ ? detail::symbolAccessibilityLabel(symbol_->name) : std::string();
}

bool Image::isSymbolImage() const {
    return symbol_ != nullptr;
}

const ImageSymbolConfiguration *Image::symbolConfiguration() const {
    return symbol_ ? &symbol_->configuration : nullptr;
}

std::shared_ptr<const Image> Image::withConfiguration(const ImageSymbolConfiguration &configuration) const {
    if (!symbol_) {
        return shared_from_this();
    }
    if (dynamicTint_) {
        const auto image = dynamicTint_->image->withConfiguration(configuration);
        return image ? image->withTintColor(dynamicTint_->color, renderingMode_) : nullptr;
    }
    auto image =
        detail::SymbolImageDescription::image(symbol_->bundle, symbol_->name, configuration, symbol_->tint);
    if (image && horizontallyFlipped_) {
        image = image->withHorizontallyFlippedOrientation();
    }
    return image ? image->withRenderingMode(renderingMode_) : nullptr;
}

std::shared_ptr<const Image>
Image::applyingSymbolConfiguration(const ImageSymbolConfiguration &configuration) const {
    return symbol_ ? withConfiguration(symbol_->configuration.applying(configuration)) : shared_from_this();
}

ImageRenderingMode Image::renderingMode() const {
    return renderingMode_;
}

std::shared_ptr<const Image> Image::withRenderingMode(ImageRenderingMode mode) const {
    return mode == renderingMode_ ? shared_from_this() : copyWithRenderingMode(mode);
}

bool Image::rendersAsTemplate() const {
    return renderingMode_ == ImageRenderingMode::AlwaysTemplate ||
           (renderingMode_ == ImageRenderingMode::Automatic && symbol_ && !symbol_->tint);
}

std::shared_ptr<const Image> Image::withTintColor(Color color, ImageRenderingMode mode) const {
    const auto base = dynamicTint_ ? dynamicTint_->image : shared_from_this();
    const auto components = color.components();
    std::shared_ptr<Image> image;
    if (base->symbol_) {
        auto symbol = detail::SymbolImageDescription::image(
            base->symbol_->bundle, base->symbol_->name, base->symbol_->configuration, components
        );
        if (!symbol) {
            return nullptr;
        }
        if (base->horizontallyFlipped_) {
            symbol = symbol->withHorizontallyFlippedOrientation();
        }
        if (!color.isDynamic()) {
            return symbol->withRenderingMode(mode);
        }
        image.reset(new Image(symbol->source_, symbol->scale_));
        image->symbol_ = symbol->symbol_;
        image->baselineOffset_ = symbol->baselineOffset_;
    } else {
        image.reset(
            new Image(std::make_shared<detail::TintedImageSource>(base->source_, components), base->scale_)
        );
        image->baselineOffset_ = base->baselineOffset_;
    }
    image->horizontallyFlipped_ = base->horizontallyFlipped_;
    image->renderingMode_ = mode;
    if (color.isDynamic()) {
        image->dynamicTint_ = std::make_shared<const DynamicTint>(DynamicTint{base, std::move(color)});
    }
    return image;
}

std::shared_ptr<const Image> Image::withTraitCollection(const TraitCollection &traits) const {
    if (!dynamicTint_) {
        return shared_from_this();
    }
    return dynamicTint_->image->withTintColor(dynamicTint_->color.resolvedColor(traits), renderingMode_);
}

std::shared_ptr<const Image> Image::withHorizontallyFlippedOrientation() const {
    if (dynamicTint_) {
        // The untinted image flips, so resolving the tint for other traits keeps the orientation.
        const auto base = dynamicTint_->image->withHorizontallyFlippedOrientation();
        return base ? base->withTintColor(dynamicTint_->color, renderingMode_) : nullptr;
    }
    std::shared_ptr<Image> image(
        new Image(detail::HorizontallyFlippedImageSource::flipping(source_), scale_)
    );
    image->renderingMode_ = renderingMode_;
    image->symbol_ = symbol_;
    image->baselineOffset_ = baselineOffset_;
    image->horizontallyFlipped_ = !horizontallyFlipped_;
    return image;
}

bool Image::hasBaseline() const {
    return baselineOffset_.has_value();
}

double Image::baselineOffsetFromBottom() const {
    return baselineOffset_.value_or(0);
}

double Image::alignmentRise() const {
    if (!symbol_ || !baselineOffset_ || !(scale_ > 0)) {
        return 0;
    }
    // The middle of the system font's capitals, which the symbols are drawn around.
    constexpr double capitals = 0.352;
    const double pointSize =
        symbol_->configuration.pointSize.value_or(detail::SymbolImageDescription::defaultPointSize);
    return std::round((size().height / 2 - *baselineOffset_ - capitals * pointSize) * scale_) / scale_;
}

std::shared_ptr<const Image> Image::copyWithRenderingMode(ImageRenderingMode mode) const {
    std::shared_ptr<Image> image(new Image(source_, scale_));
    image->renderingMode_ = mode;
    image->symbol_ = symbol_;
    image->baselineOffset_ = baselineOffset_;
    image->dynamicTint_ = dynamicTint_;
    image->horizontallyFlipped_ = horizontallyFlipped_;
    return image;
}
} // namespace morphglass
