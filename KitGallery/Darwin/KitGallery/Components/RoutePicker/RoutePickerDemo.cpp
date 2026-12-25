//
//  Created by niihuel on 2026/12/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/RoutePicker/RoutePickerDemo.h"
#include "UiUi/Controllers/RoutePickerController/RoutePickerController.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include "UiUi/Views/Label/Label.h"
#include "UiUi/Views/ProgressView/ProgressView.h"
#include "UiUi/Views/Slider/Slider.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace uiui;

namespace {
constexpr double imageScale = 3;
constexpr double playSide = 88;

// An image drawn by a function from a point, in points, to its color. The gallery ships no symbol artwork,
// so the demo's icons and cover are drawn here.
class DrawnImageSource final : public ipr::ImageSource {
    public:
    using Shader = std::function<ipr::Color(double x, double y)>;

    DrawnImageSource(ipr::Size size, Shader shader) : size_(size), shader_(std::move(shader)) {}

    ipr::Size pixelSize() const override {
        return {size_.width * imageScale, size_.height * imageScale};
    }

    bool rasterize(size_t width, size_t height, ipr::Size, std::vector<uint8_t> &pixels) const override {
        const auto channel = [](double value) {
            return static_cast<uint8_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255));
        };
        pixels.resize(width * height * 4);
        for (size_t row = 0; row < height; ++row) {
            for (size_t column = 0; column < width; ++column) {
                const auto color =
                    shader_((column + 0.5) / width * size_.width, (row + 0.5) / height * size_.height);
                const uint8_t texel[4] = {
                    channel(color.blue * color.alpha),
                    channel(color.green * color.alpha),
                    channel(color.red * color.alpha),
                    channel(color.alpha)
                };
                std::copy(texel, texel + 4, pixels.data() + (row * width + column) * 4);
            }
        }
        return true;
    }

    private:
    ipr::Size size_;
    Shader shader_;
};

// Signed distances in points, negative inside; an icon is the coverage of one.
double box(double x, double y, ipr::Rect rect, double radius = 0) {
    const double dx = std::abs(x - rect.origin.x - rect.size.width / 2) - rect.size.width / 2 + radius;
    const double dy = std::abs(y - rect.origin.y - rect.size.height / 2) - rect.size.height / 2 + radius;
    return std::hypot(std::max(dx, 0.0), std::max(dy, 0.0)) + std::min(std::max(dx, dy), 0.0) - radius;
}

double ellipse(double x, double y, double centerX, double centerY, double radiusX, double radiusY) {
    return (std::hypot((x - centerX) / radiusX, (y - centerY) / radiusY) - 1) * std::min(radiusX, radiusY);
}

// A triangle with its apex to the right of a vertical edge.
double play(double x, double y, double left, double centerY, double width, double height) {
    const double slope = height / 2 / width;
    const double side = (std::abs(y - centerY) - (left + width - x) * slope) / std::hypot(1, slope);
    return std::max(left - x, side);
}

double outline(double distance, double width) {
    return std::abs(distance + width / 2) - width / 2;
}

std::shared_ptr<const Image> icon(ipr::Size size, std::function<double(double x, double y)> distance) {
    auto source =
        std::make_shared<DrawnImageSource>(size, [distance = std::move(distance)](double x, double y) {
            return ipr::Color{
                0, 0, 0, static_cast<float>(std::clamp(0.5 - distance(x, y) * imageScale, 0.0, 1.0))
            };
        });
    return Image::fromSource(std::move(source), imageScale)
        ->withRenderingMode(ImageRenderingMode::AlwaysTemplate);
}

std::shared_ptr<const Image> phoneIcon() {
    return icon({12.6, 20.7}, [](double x, double y) {
        return std::min(
            {outline(box(x, y, {0, 0, 12.6, 20.7}, 2.9), 1.6),
             box(x, y, {4.5, 2, 3.6, 1.6}, 0.8),
             box(x, y, {3.8, 17.4, 5, 1}, 0.5)}
        );
    });
}

std::shared_ptr<const Image> earbudsIcon() {
    return icon({22.8, 17.3}, [](double x, double y) {
        const double mirrored = x < 11.4 ? x : 22.8 - x;
        const double head = std::max(
            {ellipse(mirrored, y, 4.9, 4.65, 4.9, 4.65),
             -ellipse(mirrored, y, 5.3, 4.4, 1.1, 0.8),
             -ellipse(mirrored, y, 1.9, 5.6, 0.45, 1.4)}
        );
        return std::min(head, box(mirrored, y, {4.3, 9.9, 3.9, 7.4}, 0.9));
    });
}

std::shared_ptr<const Image> televisionIcon() {
    return icon({22, 17}, [](double x, double y) {
        return std::min(
            outline(box(x, y, {0.5, 0.5, 21, 13.4}, 2.2), 1.5), box(x, y, {6.5, 15.2, 9, 1.4}, 0.7)
        );
    });
}

std::shared_ptr<const Image> airPlayIcon() {
    return icon({24, 22}, [](double x, double y) {
        const double angle = std::atan2(y - 11, x - 12);
        // The arcs open towards the triangle at the bottom.
        const double gap = std::abs(angle - std::numbers::pi / 2) - 0.72;
        double arcs = 1e9;
        for (const double radius : {4.0, 7.0, 10.0}) {
            arcs = std::min(arcs, std::abs(std::hypot(x - 12, y - 11) - radius) - 0.7);
        }
        arcs = std::max(arcs, -gap * std::hypot(x - 12, y - 11));
        const double side = (std::abs(x - 12) - (y - 12.5) * 0.72) / std::hypot(1, 0.72);
        return std::min(arcs, std::max(side, y - 21));
    });
}

std::shared_ptr<const Image> forwardIcon() {
    return icon({34, 20}, [](double x, double y) {
        return std::min(play(x, y, 0.5, 10, 16, 18), play(x, y, 17, 10, 16, 18));
    });
}

std::shared_ptr<const Image> pauseIcon() {
    return icon({26, 30}, [](double x, double y) {
        return std::min(box(x, y, {2, 1, 8, 28}, 1.6), box(x, y, {16, 1, 8, 28}, 1.6));
    });
}

std::shared_ptr<const Image> coverImage() {
    return Image::fromSource(
        std::make_shared<DrawnImageSource>(
            ipr::Size{320, 320},
            [](double x, double y) {
                const double sun = std::hypot(x - 206, y - 128);
                const double sky = y / 320;
                ipr::Color color{
                    static_cast<float>(0.16 + 0.72 * sky),
                    static_cast<float>(0.10 + 0.26 * sky),
                    static_cast<float>(0.26 + 0.06 * sky),
                    1
                };
                if (sun < 62) {
                    color = {1.0f, static_cast<float>(0.86 - sun * 0.004), 0.62f, 1};
                }
                for (int ridge = 0; ridge < 3; ++ridge) {
                    const double top = 196 + ridge * 38 + 16 * std::sin(x / (46 - ridge * 9) + ridge * 2.1);
                    if (y > top) {
                        const float shade = static_cast<float>(0.34 - ridge * 0.11);
                        color = {shade * 1.1f, shade * 0.52f, shade * 0.74f, 1};
                    }
                }
                return color;
            }
        ),
        imageScale
    );
}

class RoutePickerDemo final : public View {
    public:
    static std::shared_ptr<RoutePickerDemo> create() {
        auto demo = std::make_shared<RoutePickerDemo>();
        demo->configure();
        return demo;
    }

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        const auto safe = safeAreaInsets();
        controller_->view()->setFrame({0, 0, size.width, size.height});
        // A sidebar covers the page's leading edge, inside the safe area's inset.
        const double centerX = (safe.left + size.width - safe.right) / 2;
        const double width = std::clamp(size.width - safe.left - safe.right - 64, 0.0, 366.0);
        const double x = centerX - width / 2;
        const double bottom = size.height - std::max(16.0, safe.bottom);
        const double coverTop = safe.top + 16;
        const double coverSide = std::clamp(bottom - 372 - coverTop, 0.0, width);
        cover_->setFrame({centerX - coverSide / 2, coverTop, coverSide, coverSide});
        song_->setFrame({x, bottom - 354, width, 28});
        artist_->setFrame({x, bottom - 321, width, 26});
        progress_->setFrame({x, bottom - 266, width, 6});
        const std::array<double, 3> centers{0.2, 0.5, 0.8};
        for (size_t index = 0; index < transport_.size(); ++index) {
            transport_[index]->setFrame(
                {x + width * centers[index] - playSide / 2, bottom - 181 - playSide / 2, playSide, playSide}
            );
        }
        volume_->setFrame({x, bottom - 120, width, 34});
        airPlay_->setFrame({centerX - 22, bottom - 67, 44, 44});
        output_->setFrame({centerX + 24, bottom - 55, width / 2 - 24, 20});
    }

    private:
    void configure() {
        setBackgroundColor(Color::systemBackground());
        controller_ = std::make_shared<ViewController>();
        const auto content = controller_->view();
        addSubview(content);
        cover_ = std::make_shared<ImageView>(coverImage());
        cover_->setContentGravity(ipr::ContentGravity::ResizeAspectFill);
        cover_->layer()->setCornerRadius(10);
        cover_->setClipsToBounds(true);
        song_ = std::make_shared<Label>();
        song_->setFont(Font::systemFont(22, FontWeight::Semibold));
        song_->setTextColor(Color::label());
        song_->setText("Atardecer en la Cordillera de los Andes");
        artist_ = std::make_shared<Label>();
        artist_->setFont(Font::systemFont(20));
        artist_->setTextColor(Color::secondaryLabel());
        artist_->setText("UIKit");
        progress_ = std::make_shared<ProgressView>();
        progress_->setProgress(0.35f);
        progress_->setProgressTintColor(Color::label().withAlphaComponent(0.8f));
        const auto forward = forwardIcon();
        transport_ = {
            std::make_shared<ImageView>(forward->withHorizontallyFlippedOrientation()),
            std::make_shared<ImageView>(pauseIcon()),
            std::make_shared<ImageView>(forward)
        };
        for (const auto &view : transport_) {
            view->setTintColor(Color::label());
            view->setContentGravity(ipr::ContentGravity::Center);
        }
        // Lies behind the picker's glass, which takes its color.
        transport_[1]->setTintColor(Color::black().withAlphaComponent(0.8f));
        transport_[1]->setBackgroundColor(Color::systemGreen());
        transport_[1]->layer()->setCornerRadius(playSide / 2);
        volume_ = std::make_shared<Slider>();
        volume_->setSliderStyle(SliderStyle::Thumbless);
        volume_->setMinimumTrackTintColor(Color::label().withAlphaComponent(0.8f));
        volume_->setValue(static_cast<float>(routes_[selected_].volume));
        volume_->setAction([this](auto) { routes_[selected_].volume = volume_->value(); });
        output_ = std::make_shared<Label>();
        output_->setFont(Font::systemFont(13));
        output_->setTextColor(Color::secondaryLabel());
        output_->setText(routes_[selected_].name);
        airPlay_ = std::make_shared<Button>(ButtonType::System);
        airPlay_->setImage(airPlayIcon());
        airPlay_->setTintColor(Color::label().withAlphaComponent(0.8f));
        airPlay_->setAction([this](auto) { presentPicker(); });
        for (const auto &view : std::initializer_list<std::shared_ptr<View>>{
                 cover_,
                 song_,
                 artist_,
                 progress_,
                 transport_[0],
                 transport_[1],
                 transport_[2],
                 volume_,
                 output_,
                 airPlay_
             }) {
            content->addSubview(view);
        }
    }

    void presentPicker() {
        // The page's controller when there is one, so that the picker covers the page's bars too.
        const auto page = viewControllerForAncestor();
        const auto presenter = page ? page : controller_;
        auto root = presenter;
        while (const auto parent = root->parentViewController()) {
            root = parent;
        }
        if (root->presentedViewController() || root->isTransitioning()) {
            return;
        }
        const auto picker = RoutePickerController::create(routes_, selected_);
        picker->setNowPlaying(cover_->image(), song_->text(), artist_->text());
        picker->setSourceView(airPlay_);
        // Shows the glass as with the system's Liquid Glass slider at Clear, whose colors come through best.
        for (const auto &view : picker->view()->subviews()) {
            if (const auto glass = std::dynamic_pointer_cast<VisualEffectView>(view)) {
                glass->setGlassTintAmountOverride(0);
            }
        }
        const std::weak_ptr<View> weak = weak_from_this();
        picker->setSelectionHandler([this, weak](size_t index) {
            if (weak.lock()) {
                selected_ = index;
                output_->setText(routes_[index].name);
                volume_->setValue(static_cast<float>(routes_[index].volume), true);
            }
        });
        picker->setVolumeHandler([this, weak](size_t index, double volume) {
            if (weak.lock()) {
                routes_[index].volume = volume;
                volume_->setValue(static_cast<float>(volume));
            }
        });
        presenter->present(picker, true);
    }

    std::vector<AudioRoute> routes_{
        {"iPhone Speaker", phoneIcon(), std::nullopt, 0.25},
        {"AirPods", earbudsIcon(), 0.93, 0.5},
        {"Living Room TV", televisionIcon(), std::nullopt, 0.4},
    };
    size_t selected_ = 0;
    std::shared_ptr<ViewController> controller_;
    std::shared_ptr<ImageView> cover_;
    std::shared_ptr<Label> song_;
    std::shared_ptr<Label> artist_;
    std::shared_ptr<ProgressView> progress_;
    std::array<std::shared_ptr<ImageView>, 3> transport_;
    std::shared_ptr<Slider> volume_;
    std::shared_ptr<Label> output_;
    std::shared_ptr<Button> airPlay_;
};
} // namespace

std::shared_ptr<View> makeRoutePickerDemo() {
    return RoutePickerDemo::create();
}
