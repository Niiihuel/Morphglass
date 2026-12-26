//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryOverviewController.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "Source/Resources/Internal/ResourceLocation.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include <algorithm>
#include <iostream>
#include <random>
#include <span>

namespace morphglass::detail {
std::span<const uint8_t> kitGalleryResourceArchive();
} // namespace morphglass::detail

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// Every component is in one section, and the overview, scrolled to its end, shows them all.
void openOverview(UserInterfaceIdiom idiom, lightmorph::Size size) {
    std::vector<size_t> components;
    for (const auto &section : galleryCatalogSections()) {
        components.insert(components.end(), section.components.begin(), section.components.end());
    }
    std::sort(components.begin(), components.end());
    require(components.size() == galleryCatalogSize, "A component is in no section, or in two");
    for (size_t index = 0; index < components.size(); ++index) {
        require(components[index] == index, "A component is in no section, or in two");
    }

    ComponentScene f(size);
    auto traits = f.scene->traitCollection();
    traits.userInterfaceIdiom = idiom;
    f.scene->setTraitCollection(traits);
    std::optional<size_t> selected;
    const auto overview =
        std::make_shared<GalleryOverviewController>([&](size_t component) { selected = component; });
    f.window->setRootViewController(overview);
    f.root.reset();
    f.advance(0.3);
    const auto collection = overview->collectionView();
    for (size_t section = 0; section < galleryCatalogSections().size(); ++section) {
        for (size_t item = 0; item < galleryCatalogSections()[section].components.size(); ++item) {
            const IndexPath path{section, item};
            collection->scrollToItemAtIndexPath(
                path, CollectionViewScrollPosition::CenteredVertically, false
            );
            f.advance(0.05);
            require(collection->cellForItemAtIndexPath(path) != nullptr, "A component has no tile");
        }
    }
    const size_t section = galleryCatalogSections().size() - 1;
    const size_t item = galleryCatalogSections()[section].components.size() - 1;
    const auto cell = collection->cellForItemAtIndexPath({section, item});
    f.tap(f.centerOf(cell));
    f.advance(0.3);
    require(selected == galleryCatalogSections()[section].components[item], "A tile opens another component");
}

// Opens a page of the gallery, or the gallery itself, uses it at random and closes it in the middle of
// whatever it is doing. Nothing may throw, and nothing of it may stay.
void use(std::optional<size_t> page, UserInterfaceIdiom idiom, lightmorph::Size size, std::mt19937 &random) {
    std::weak_ptr<ViewController> controller;
    std::weak_ptr<View> view;
    std::weak_ptr<Window> window;
    {
        ComponentScene f(size);
        window = f.window;
        auto traits = f.scene->traitCollection();
        traits.userInterfaceIdiom = idiom;
        f.scene->setTraitCollection(traits);
        std::shared_ptr<ViewController> shown;
        if (page) {
            const auto navigation = std::make_shared<NavigationController>();
            shown = makeGalleryPage(*page);
            navigation->setViewControllers({shown}, false);
            f.window->setRootViewController(navigation);
        } else {
            shown = makeGallerySplitViewController();
            f.window->setRootViewController(shown);
        }
        f.root.reset();
        f.advance(0.3);
        controller = shown;
        view = shown->view();
        shown.reset();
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
    if (end == galleryCatalogSize) {
        std::mt19937 random(seed);
        try {
            openOverview(UserInterfaceIdiom::Mac, {820, 720});
            openOverview(UserInterfaceIdiom::Phone, {420, 800});
            use(std::nullopt, UserInterfaceIdiom::Mac, {1100, 720}, random);
            use(std::nullopt, UserInterfaceIdiom::Phone, {420, 800}, random);
        } catch (const std::exception &error) {
            std::cerr << "FAILED: the gallery, seed " << seed << ": " << error.what() << '\n';
            return 1;
        }
    }
    for (size_t page = first; page < end; ++page) {
        std::mt19937 random(seed);
        try {
            use(page, UserInterfaceIdiom::Mac, {820, 720}, random);
            use(page, UserInterfaceIdiom::Phone, {420, 800}, random);
        } catch (const std::exception &error) {
            std::cerr << "FAILED: page " << page << " (" << makeGalleryPage(page)->title() << "), seed "
                      << seed << ": " << error.what() << '\n';
            return 1;
        }
    }
}
