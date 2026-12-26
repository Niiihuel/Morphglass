//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "Source/Resources/Internal/ResourceLocation.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include <iostream>
#include <random>
#include <span>

namespace morphglass::detail {
std::span<const uint8_t> kitGalleryResourceArchive();
} // namespace morphglass::detail

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// Opens a page of the gallery, uses it at random and closes it in the middle of whatever it is doing.
// Nothing may throw, and nothing of the page may stay.
void use(size_t page, UserInterfaceIdiom idiom, lightmorph::Size size, std::mt19937 &random) {
    std::weak_ptr<ViewController> controller;
    std::weak_ptr<View> view;
    std::weak_ptr<Window> window;
    {
        ComponentScene f(size);
        window = f.window;
        auto traits = f.scene->traitCollection();
        traits.userInterfaceIdiom = idiom;
        f.scene->setTraitCollection(traits);
        const auto navigation = std::make_shared<NavigationController>();
        navigation->setViewControllers({makeGalleryPage(page)}, false);
        controller = navigation->topViewController();
        f.window->setRootViewController(navigation);
        f.root.reset();
        f.advance(0.3);
        view = navigation->topViewController()->view();
        const auto anywhere = [&] {
            return lightmorph::Point{
                std::uniform_real_distribution<>(1, size.width - 1)(random),
                std::uniform_real_distribution<>(1, size.height - 1)(random)
            };
        };
        for (int step = 0; step < 40; ++step) {
            const auto point = anywhere();
            switch (random() % 8) {
                case 0:
                    f.drag(point, anywhere());
                    break;
                case 1:
                    // Long enough for a menu or a drag.
                    f.send(PointerPhase::Began, point);
                    f.advance(0.7);
                    f.send(PointerPhase::Moved, {point.x + 30, point.y + 20});
                    f.send(PointerPhase::Ended, {point.x + 30, point.y + 20});
                    break;
                case 2:
                    f.key(Key::Escape);
                    break;
                case 3:
                    f.key(random() % 2 ? Key::Tab : Key::Return);
                    break;
                default:
                    f.tap(point);
                    break;
            }
            f.advance(random() % 3 ? 0.05 : 0.5);
        }
        f.tap(anywhere());
    }
    require(controller.expired() && view.expired() && window.expired(), "Something retains the page");
}
} // namespace

// MorphglassGalleryTests <first page> <end> [seed]
int main(int argc, char **argv) {
    const size_t first = argc > 1 ? std::stoul(argv[1]) : 0;
    const size_t end = std::min(argc > 2 ? std::stoul(argv[2]) : first + 1, galleryCatalogSize);
    const unsigned seed = argc > 3 ? std::stoul(argv[3]) : 1;
    detail::registerEmbeddedResource("KitGallery.resources", detail::kitGalleryResourceArchive());
    for (size_t page = first; page < end; ++page) {
        std::mt19937 random(seed);
        try {
            use(page, UserInterfaceIdiom::Mac, {820, 720}, random);
            use(page, UserInterfaceIdiom::Phone, {420, 800}, random);
        } catch (const std::exception &error) {
            std::cerr << "FAILED: page " << page << " (" << makeGalleryPage(page)->title() << "), seed " << seed
                      << ": " << error.what() << '\n';
            return 1;
        }
    }
}
