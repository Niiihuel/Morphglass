//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Source/Images/Internal/PixelImageSource.h"
#include "Morphglass/Views/AsyncImageView/AsyncImageView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/MeshGradientView/MeshGradientView.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <thread>

namespace {
using namespace morphglass;

std::vector<uint8_t> pixels(const View &view) {
    std::vector<uint8_t> result;
    std::dynamic_pointer_cast<lightmorph::ImageContent>(view.layer()->content())->copyPixels(96, 96, result);
    return result;
}

// One pixel, as a PNG.
constexpr unsigned char dot[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48,
    0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00,
    0x00, 0x90, 0x77, 0x53, 0xde, 0x00, 0x00, 0x00, 0x0c, 0x49, 0x44, 0x41, 0x54, 0x78,
    0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0x00, 0x00, 0x03, 0x01, 0x01, 0x00, 0xc9, 0xfe, 0x92,
    0xef, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

// Without a loader another thread reads the file.
void testFiles() {
    using namespace morphglass::testing;
    ComponentScene f;
    const auto path = std::filesystem::temp_directory_path() / "MorphglassAsyncImageViewTests.png";
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char *>(dot), sizeof(dot));
    const auto show = [&](const std::shared_ptr<AsyncImageView> &view) {
        for (int i = 0; i < 500 && view->phase() == AsyncImagePhase::Empty; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            f.advance();
        }
        return view->phase();
    };
    const auto view = AsyncImageView::create("file://" + path.string());
    f.root->view()->addSubview(view);
    require(show(view) == AsyncImagePhase::Success, "It shows once it was read");
    const auto image = view->imageView()->image();
    const auto again = AsyncImageView::create(path.string());
    require(
        again->phase() == AsyncImagePhase::Success && again->imageView()->image() == image,
        "One read lately is at hand"
    );
    std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(2));
    again->reload();
    f.root->view()->addSubview(again);
    // The other thread may be done before `reload` returns, so what it shows tells, and not when.
    require(
        show(again) == AsyncImagePhase::Success && again->imageView()->image() != image,
        "One that has changed is read again"
    );
    std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(2));
    again->reload();
    again->setURL("");
    for (int i = 0; i < 5; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        f.advance();
    }
    require(again->phase() == AsyncImagePhase::Empty, "One that nobody waits for does not show");
    std::ofstream(path, std::ios::trunc) << "not a picture";
    std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(4));
    again->setURL(path.string());
    require(show(again) == AsyncImagePhase::Failure, "What is not a picture fails");
    std::filesystem::remove(path);
}
} // namespace

int main() {
    testFiles();
    using namespace morphglass::testing;
    ComponentScene f;
    std::map<std::string, AsyncImageView::Completion> waiting;
    AsyncImageView::setLoader([&](const std::string &url, AsyncImageView::Completion completion) {
        waiting[url] = std::move(completion);
    });
    const auto picture = Image::fromSource(
        std::make_shared<detail::PixelImageSource>(lightmorph::Size{2, 2}, std::vector<uint8_t>(16, 255))
    );
    int changes = 0;
    const auto view = AsyncImageView::create("one");
    view->setPhaseChanged([&](AsyncImageView &) { ++changes; });
    view->setFrame({0, 0, 100, 100});
    f.root->view()->addSubview(view);
    f.advance();
    require(view->phase() == AsyncImagePhase::Empty && waiting.contains("one"), "It asks for its image");
    view->setURL("two");
    waiting["one"](picture);
    require(view->phase() == AsyncImagePhase::Empty, "An answer to another address is late");
    waiting["two"](picture);
    require(view->phase() == AsyncImagePhase::Success && changes == 1, "Its own shows");
    f.advance(1);
    require(view->imageView()->image() == picture && near(view->imageView()->alpha(), 1), "In full");
    const auto retry = std::make_shared<View>();
    view->setFailureView(retry);
    view->reload();
    require(near(view->imageView()->alpha(), 0) && near(retry->alpha(), 0), "Loading again starts over");
    waiting["two"](nullptr);
    f.advance(1);
    require(view->phase() == AsyncImagePhase::Failure && near(retry->alpha(), 1), "And it may fail");
    AsyncImageView::setLoader([&](const std::string &, const AsyncImageView::Completion &completion) {
        completion(picture);
    });
    view->setURL("three");
    require(near(view->imageView()->layer()->opacity(), 1), "One that was at hand does not fade in");
    AsyncImageView::setLoader({});
    view->setURL("file:///nowhere.png");
    require(view->phase() == AsyncImagePhase::Failure, "Without a loader it reads files");

    const auto mesh = MeshGradientView::create(
        2,
        2,
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {Color(1, 0, 0), Color(0, 1, 0), Color(0, 0, 1), Color(1, 1, 1)}
    );
    mesh->setFrame({0, 200, 100, 100});
    f.root->view()->addSubview(mesh);
    f.advance();
    auto drawn = pixels(*mesh);
    const auto at = [&](size_t x, size_t y) { return drawn.data() + (y * 96 + x) * 4; };
    require(at(0, 0)[2] > 250 && at(0, 0)[1] < 5, "Each corner has its color");
    require(at(95, 0)[1] > 250 && at(0, 95)[0] > 250 && at(95, 95)[2] > 250, "All of them");
    for (size_t index = 3; index < drawn.size(); index += 4) {
        require(drawn[index] == 255, "The mesh leaves no holes");
    }
    mesh->setPoints({{0.5, 0}, {1, 0}, {0.5, 1}, {1, 1}});
    drawn = pixels(*mesh);
    require(at(10, 50)[3] == 0 && at(90, 50)[3] == 255, "Nothing shows where the mesh does not reach");
    mesh->setPoints({{0, 0}, {1, 0}, {0, 1}, {1, 1}}, true);
    f.advance(0.25);
    drawn = pixels(*mesh);
    require(at(10, 50)[3] == 0 && at(40, 50)[3] == 255, "Halfway there");
    f.advance(1);
    drawn = pixels(*mesh);
    require(at(10, 50)[3] == 255, "And back in full");
    bool rejected = false;
    try {
        mesh->setPoints({{0, 0}});
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    require(rejected, "A mesh keeps its number of points");
}
