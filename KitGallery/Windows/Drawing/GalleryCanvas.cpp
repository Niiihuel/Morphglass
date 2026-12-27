//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/Drawing/GalleryCanvas.h"
#include "KitGallery/Desktop/PixelSource.h"
#include "Typeset/Platform/Windows/PixelCanvas.h"
#include <cmath>
#include <d2d1helper.h>

// The Windows GalleryCanvas: a Direct2D picture at three pixels per point with a top-left origin.
namespace {
using Microsoft::WRL::ComPtr;

D2D1_RECT_F rectangle(lightmorph::Rect rect) {
    return D2D1::RectF(
        static_cast<FLOAT>(rect.origin.x),
        static_cast<FLOAT>(rect.origin.y),
        static_cast<FLOAT>(rect.origin.x + rect.size.width),
        static_cast<FLOAT>(rect.origin.y + rect.size.height)
    );
}

class Direct2DCanvas final : public GalleryCanvas {
    public:
    explicit Direct2DCanvas(ID2D1RenderTarget &target) : target_(target) {}

    void fillRect(lightmorph::Rect rect, GalleryColor color) override {
        if (const auto ink = brush(color)) {
            target_.FillRectangle(rectangle(rect), ink.Get());
        }
    }

    void fillEllipse(lightmorph::Rect rect, GalleryColor color) override {
        const auto width = static_cast<FLOAT>(rect.size.width / 2);
        const auto height = static_cast<FLOAT>(rect.size.height / 2);
        const D2D1_POINT_2F center{
            static_cast<FLOAT>(rect.origin.x) + width, static_cast<FLOAT>(rect.origin.y) + height
        };
        if (const auto ink = brush(color)) {
            target_.FillEllipse({center, width, height}, ink.Get());
        }
    }

    void drawImage(const std::shared_ptr<const morphglass::Image> &image, lightmorph::Rect frame) override {
        std::vector<uint8_t> pixels;
        const auto size = image->pixelSize();
        if (!(size.width >= 1) || !(size.height >= 1) ||
            !image->source()->rasterize(size_t(size.width), size_t(size.height), size, pixels)) {
            return;
        }
        const D2D1_SIZE_U extent{static_cast<UINT32>(size.width), static_cast<UINT32>(size.height)};
        const auto properties = D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
        );
        ComPtr<ID2D1Bitmap> bitmap;
        if (SUCCEEDED(target_.CreateBitmap(
                extent, pixels.data(), extent.width * 4, properties, bitmap.GetAddressOf()
            ))) {
            target_.DrawBitmap(bitmap.Get(), rectangle(frame));
        }
    }

    private:
    ComPtr<ID2D1SolidColorBrush> brush(GalleryColor color) {
        ComPtr<ID2D1SolidColorBrush> result;
        target_.CreateSolidColorBrush(
            D2D1::ColorF(
                static_cast<FLOAT>(color.red),
                static_cast<FLOAT>(color.green),
                static_cast<FLOAT>(color.blue),
                static_cast<FLOAT>(color.alpha)
            ),
            result.GetAddressOf()
        );
        return result;
    }

    ID2D1RenderTarget &target_;
};
} // namespace

std::shared_ptr<lightmorph::ImageContent>
makeGalleryImageContent(lightmorph::Size size, const std::function<void(GalleryCanvas &)> &draw) {
    const double scale = 3;
    const auto width = static_cast<size_t>(std::ceil(size.width * scale));
    const auto height = static_cast<size_t>(std::ceil(size.height * scale));
    typeset::detail::PixelCanvas picture(width, height);
    if (picture.target()) {
        picture.target()->SetTransform(D2D1::Matrix3x2F::Scale(FLOAT(scale), FLOAT(scale)));
        Direct2DCanvas canvas(*picture.target());
        draw(canvas);
    }
    auto pixels = picture.finish();
    pixels.resize(width * height * 4);
    auto result = std::make_shared<lightmorph::ImageContent>(
        std::make_shared<PixelSource>(width, height, std::move(pixels))
    );
    result->setScale(scale);
    return result;
}
