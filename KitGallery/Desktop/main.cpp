//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// KitGallery on the desktop: the same split-view gallery as in the browser, in an SDL window rendered by
// IPR's Vulkan backend. The first argument, if any, names the initial component page.

#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "Platform/SDL/include/UiUiSDLHost.h"
#include "Source/Resources/Internal/ResourceLocation.h"
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

namespace uiui::detail {
std::span<const uint8_t> kitGalleryResourceArchive();
} // namespace uiui::detail

int main(int argc, char **argv) {
    std::optional<size_t> component;
    if (argc > 1) {
        for (size_t index = 0; index < galleryComponentCount(); ++index) {
            if (galleryComponentName(index) == std::string_view(argv[1])) {
                component = index;
            }
        }
        if (!component) {
            std::cerr << "Unknown component " << argv[1] << ". The components are:\n";
            for (size_t index = 0; index < galleryComponentCount(); ++index) {
                std::cerr << "  " << galleryComponentName(index) << '\n';
            }
            return EXIT_FAILURE;
        }
    }
    uiui::detail::registerEmbeddedResource("KitGallery.resources", uiui::detail::kitGalleryResourceArchive());
    uiui::SDLHost::Options options;
    options.title = "UIKit Gallery";
    // The bar buttons would touch the title bar.
    options.safeAreaInsets.top = 10;
    options.enablesValidation = std::getenv("IPR_REQUIRE_VALIDATION_LAYERS") != nullptr;
    const auto host = uiui::SDLHost::create(options, [&] {
        auto split = makeGallerySplitViewController(component);
        if (const auto navigation = std::dynamic_pointer_cast<uiui::NavigationController>(
                split->viewController(uiui::SplitViewController::Column::Primary)
            )) {
            if (!navigation->viewControllers().empty()) {
                navigation->viewControllers().front()->setTitle("UIKit Gallery");
            }
        }
        return split;
    });
    if (!host) {
        return EXIT_FAILURE;
    }
    host->run();
    return EXIT_SUCCESS;
}
