//
//  Created by niihuel on 2026/12/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/RoutePicker/RoutePickerDemo.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Events/EventDispatcher.h"
#include "UiUi/Events/Timer/Timer.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace uiui;

namespace {
constexpr double imageScale = 3;

// An image drawn by a function from a point, in points, to its color. The gallery ships no symbol artwork,
// so the demo's icons and artwork are drawn here.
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

// The gallery's Waves wallpaper in small.
std::shared_ptr<const Image> artwork() {
    return Image::fromSource(
        std::make_shared<DrawnImageSource>(
            ipr::Size{64, 64},
            [](double x, double y) {
                double shade = 1;
                for (const double top : {22.0, 34.0, 46.0}) {
                    shade -= y > top + 5 * std::sin(x / 9 + top) ? 0.18 : 0;
                }
                return ipr::Color{
                    static_cast<float>(0.36 * shade),
                    static_cast<float>(0.78 * shade),
                    static_cast<float>(0.90 * shade),
                    1
                };
            }
        ),
        imageScale
    );
}

std::vector<AudioRoute> demoRoutes(size_t count) {
    std::vector<AudioRoute> routes{
        {"iPhone Speaker", phoneIcon(), std::nullopt, 0.25},
        {"AirPods", earbudsIcon(), 0.93, 0.5},
        {"Living Room TV", televisionIcon(), std::nullopt, 0.4},
        {"Bedroom TV", televisionIcon(), std::nullopt, 0.3},
        {"Kitchen iPad", phoneIcon(), 0.6, 0.5},
        {"Studio Display", televisionIcon(), std::nullopt, 0.7},
        {"Office TV", televisionIcon(), std::nullopt, 0.2},
        {"Workout Earbuds", earbudsIcon(), 0.35, 0.6},
    };
    routes.resize(std::min(count, routes.size()));
    return routes;
}

// Adds an output above the others, or removes it when it is there and not selected.
void toggleOutput(RoutePickerController &picker) {
    static const std::string name = "Garden Speaker";
    auto routes = picker.routes();
    size_t selected = picker.selectedIndex();
    if (routes.front().name == name) {
        if (selected == 0) {
            return;
        }
        routes.erase(routes.begin());
        --selected;
    } else {
        routes.insert(routes.begin(), {name, televisionIcon(), std::nullopt, 0.6});
        ++selected;
    }
    picker.setRoutes(std::move(routes), selected);
}

std::string description(const AudioRoute &route) {
    return route.name + ", " + std::to_string(std::lround(route.volume * 100)) + "%";
}

// The preview: the buttons sit in a controller's view, which presents the pickers over the preview.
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
        controller_->view()->setFrame({0, 0, size.width, size.height});
        const double width = std::min(320.0, std::max(0.0, size.width - 32));
        const double x = (size.width - width) / 2;
        double y = 24;
        for (const auto &button : buttons_) {
            button->setFrame({x, y, width, 36});
            y += 40;
        }
        result_->setFrame({x, y + 12, width, 22});
    }

    private:
    void configure() {
        setBackgroundColor(Color::systemBackground());
        controller_ = std::make_shared<ViewController>();
        const auto content = controller_->view();
        addSubview(content);
        result_ = std::make_shared<Label>();
        result_->setTextColor(Color::secondaryLabel());
        result_->setTextAlignment(TextAlignment::Center);
        const std::weak_ptr<Label> weakResult = result_;
        const std::weak_ptr<ViewController> weakController = controller_;
        for (const auto &sample : routePickerDemoSamples()) {
            const auto picker = makeDemoRoutePicker(sample, [weakResult](const AudioRoute &route) {
                if (const auto result = weakResult.lock()) {
                    result->setText(description(route));
                }
            });
            if (buttons_.empty()) {
                result_->setText(description(picker->routes()[picker->selectedIndex()]));
            }
            auto button = std::make_shared<Button>(ButtonType::System);
            button->setTitle(sample.name);
            const std::weak_ptr<View> weakButton = button;
            button->setAction([weakController, weakButton, picker, &sample](auto) {
                presentDemoRoutePicker(weakController.lock(), sample, picker, weakButton.lock());
            });
            content->addSubview(button);
            buttons_.push_back(button);
        }
        content->addSubview(result_);
    }

    std::shared_ptr<ViewController> controller_;
    std::vector<std::shared_ptr<Button>> buttons_;
    std::shared_ptr<Label> result_;
};
} // namespace

const std::vector<RoutePickerDemoSample> &routePickerDemoSamples() {
    static const std::vector<RoutePickerDemoSample> samples = {
        {"Titles", "Short Title", "Solaris"},
        {"Titles", "Long Title", "Sunrise over the Bay, Live at the Waterfront"},
        {"Outputs", "Many Outputs", "Solaris", 8},
        {"Outputs", "Changing Outputs", "Solaris", 3, true},
    };
    return samples;
}

std::string_view routePickerDemoArtist() {
    return "iPadOS Waves";
}

std::shared_ptr<const Image> routePickerDemoSymbol() {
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

std::shared_ptr<RoutePickerController>
makeDemoRoutePicker(const RoutePickerDemoSample &sample, std::function<void(const AudioRoute &)> changed) {
    const auto picker = RoutePickerController::create(demoRoutes(sample.outputs));
    picker->setNowPlaying(artwork(), sample.song, std::string(routePickerDemoArtist()));
    const std::weak_ptr<RoutePickerController> weak = picker;
    const auto report = [weak, changed = std::move(changed)](size_t index) {
        if (const auto picker = weak.lock()) {
            changed(picker->routes()[index]);
        }
    };
    picker->setSelectionHandler(report);
    picker->setVolumeHandler([report](size_t index, double) { report(index); });
    return picker;
}

bool presentDemoRoutePicker(
    const std::shared_ptr<ViewController> &presenter,
    const RoutePickerDemoSample &sample,
    const std::shared_ptr<RoutePickerController> &picker,
    const std::shared_ptr<View> &source
) {
    if (!presenter || !presenter->window()) {
        return false;
    }
    // From the root, so that the picker covers the page's bars too.
    auto root = presenter;
    while (const auto parent = root->parentViewController()) {
        root = parent;
    }
    if (root->presentedViewController() || root->isTransitioning()) {
        return false;
    }
    picker->setSourceView(source);
    presenter->present(picker, true);
    if (sample.changes) {
        const std::weak_ptr<RoutePickerController> weak = picker;
        presenter->window()->eventDispatcher()->addTimer(Timer::create(2, false, [weak](Timer &) {
            if (const auto picker = weak.lock()) {
                toggleOutput(*picker);
            }
        }));
    }
    return true;
}

std::shared_ptr<View> makeRoutePickerDemo() {
    return RoutePickerDemo::create();
}
