//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Images/Internal/ImageDecoder.h"
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace morphglass::detail {
namespace {
class DecodedImageSource final : public lightmorph::ImageSource {
    public:
    DecodedImageSource(size_t width, size_t height, std::vector<uint8_t> pixels)
        : width_(width), height_(height), pixels_(std::move(pixels)) {}

    lightmorph::Size pixelSize() const override {
        return {double(width_), double(height_)};
    }

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override {
        if (contentSize != pixelSize() || width < width_ || height < height_ || width > SIZE_MAX / 4 ||
            height > SIZE_MAX / (width * 4)) {
            return false;
        }
        pixels.assign(width * height * 4, 0);
        for (size_t y = 0; y < height_; ++y) {
            std::memcpy(pixels.data() + y * width * 4, pixels_.data() + y * width_ * 4, width_ * 4);
        }
        return true;
    }

    // The region's rows, copied from the decoded pixels: Lightmorph asks for one when the image is too
    // large for its shared atlas, and each window it draws copies only that window's pixels.
    bool rasterizeRegion(lightmorph::Rect region, std::vector<uint8_t> &pixels) const override {
        if (!(region.origin.x >= 0) || !(region.origin.y >= 0) || !(region.size.width >= 1) ||
            !(region.size.height >= 1) || region.origin.x + region.size.width > double(width_) ||
            region.origin.y + region.size.height > double(height_) ||
            region.origin.x != std::floor(region.origin.x) ||
            region.origin.y != std::floor(region.origin.y) ||
            region.size.width != std::floor(region.size.width) ||
            region.size.height != std::floor(region.size.height)) {
            return false;
        }
        const auto x = size_t(region.origin.x);
        const auto y = size_t(region.origin.y);
        const auto width = size_t(region.size.width);
        const auto height = size_t(region.size.height);
        pixels.resize(width * height * 4);
        for (size_t row = 0; row < height; ++row) {
            std::memcpy(
                pixels.data() + row * width * 4, pixels_.data() + ((y + row) * width_ + x) * 4, width * 4
            );
        }
        return true;
    }

    private:
    size_t width_;
    size_t height_;
    std::vector<uint8_t> pixels_;
};

// The source of encoded data, which the caller releases; null for what is too large or no picture.
CGImageSourceRef imageSource(std::span<const uint8_t> data) {
    if (data.empty() || data.size() > 64 * 1024 * 1024) {
        return nullptr;
    }
    CFDataRef bytes = CFDataCreate(kCFAllocatorDefault, data.data(), data.size());
    CGImageSourceRef source = CGImageSourceCreateWithData(bytes, nullptr);
    CFRelease(bytes);
    return source;
}

std::shared_ptr<const lightmorph::ImageSource> decode(std::span<const uint8_t> data) {
    CGImageSourceRef source = imageSource(data);
    if (!source) {
        return nullptr;
    }
    NSDictionary *properties = CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr));
    const double width = [properties[(__bridge NSString *)kCGImagePropertyPixelWidth] doubleValue];
    const double height = [properties[(__bridge NSString *)kCGImagePropertyPixelHeight] doubleValue];
    if (!(width > 0 && height > 0)) {
        CFRelease(source);
        return nullptr;
    }
    // Canonicalize EXIF orientation once; the engine always receives top-down sRGB BGRA8.
    NSDictionary *options = @{
        (__bridge NSString *)kCGImageSourceCreateThumbnailFromImageAlways : @YES,
        (__bridge NSString *)kCGImageSourceCreateThumbnailWithTransform : @YES,
        (__bridge NSString *)kCGImageSourceThumbnailMaxPixelSize : @(
            std::floor(std::max(width, height) * std::min(1.0, std::sqrt(mostImagePixels / (width * height))))
        ),
        (__bridge NSString *)kCGImageSourceShouldCacheImmediately : @YES
    };
    CGImageRef image = CGImageSourceCreateThumbnailAtIndex(source, 0, (__bridge CFDictionaryRef)options);
    CFRelease(source);
    if (!image) {
        return nullptr;
    }
    const size_t w = CGImageGetWidth(image);
    const size_t h = CGImageGetHeight(image);
    std::vector<uint8_t> pixels(w * h * 4);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate(
        pixels.data(),
        w,
        h,
        8,
        w * 4,
        space,
        kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst)
    );
    CGColorSpaceRelease(space);
    if (!context) {
        CGImageRelease(image);
        return nullptr;
    }
    // A bitmap context stores its first row at the image's top edge, so drawing without a
    // flip already yields the top-down rows the engine expects.
    CGContextDrawImage(context, CGRectMake(0, 0, w, h), image);
    CGContextRelease(context);
    CGImageRelease(image);
    return std::make_shared<DecodedImageSource>(w, h, std::move(pixels));
}
} // namespace

std::shared_ptr<const lightmorph::ImageSource> decodeImage(std::span<const uint8_t> data) {
    // The thread that decodes ahead has no pool of its own.
    @autoreleasepool {
        return decode(data);
    }
}

std::optional<lightmorph::Size> opaqueImageSize(std::span<const uint8_t> data) {
    CGImageSourceRef source = imageSource(data);
    if (!source) {
        return std::nullopt;
    }
    NSDictionary *properties = CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr));
    CFRelease(source);
    const double width = [properties[(__bridge NSString *)kCGImagePropertyPixelWidth] doubleValue];
    const double height = [properties[(__bridge NSString *)kCGImagePropertyPixelHeight] doubleValue];
    // ImageIO rounds the sides of one that is made smaller, and only it knows how.
    if (!(width > 0 && height > 0) || width * height > mostImagePixels ||
        [properties[(__bridge NSString *)kCGImagePropertyHasAlpha] boolValue]) {
        return std::nullopt;
    }
    // From 5 on, a camera that lay on its side.
    return [properties[(__bridge NSString *)kCGImagePropertyOrientation] intValue] >= 5
               ? lightmorph::Size(height, width)
               : lightmorph::Size(width, height);
}

// shortcut: ImageIO decodes a photo whole. It can make a JPEG smaller on the way, to be written where a Mac
// measures it.
std::shared_ptr<const lightmorph::ImageSource> decodeHalvedImage(std::span<const uint8_t>, unsigned &) {
    return nullptr;
}
} // namespace morphglass::detail
