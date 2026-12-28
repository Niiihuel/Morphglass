//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// KitGallery on the desktop: the same split-view gallery as in the browser, in an SDL window rendered by
// Lightmorph's Vulkan backend. The first argument, if any, names the initial component page. Built with
// FFmpeg, the player's page plays the video beside the executable, or the one of the second argument.

#include "KitGallery/Darwin/KitGallery/Components/Player/PlayerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "Platform/SDL/include/MorphglassSDLHost.h"
#include "Source/Resources/Internal/ResourceLocation.h"
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

namespace morphglass::detail {
std::span<const uint8_t> kitGalleryResourceArchive();
} // namespace morphglass::detail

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
    morphglass::detail::registerEmbeddedResource(
        "KitGallery.resources", morphglass::detail::kitGalleryResourceArchive()
    );
#ifdef MORPHGLASS_HAS_FFMPEG
    const auto directory = morphglass::detail::executableDirectory();
    if (argc > 2 || directory) {
        const auto source = argc > 2 ? std::string(argv[2]) : (*directory / "landscapes.mp4").string();
        setPlayerDemoMedia([source] { return morphglass::MediaPlayer::open(source); });
    }
#endif
    morphglass::SDLHost::Options options;
    options.title = "Morphglass Gallery";
    // The bar buttons would touch the title bar.
    options.safeAreaInsets.top = 10;
    options.isTelevision = std::getenv("MORPHGLASS_TV") != nullptr;
    if (options.isTelevision) {
        options.size = {1280, 720};
    }
    options.enablesValidation = std::getenv("LIGHTMORPH_REQUIRE_VALIDATION_LAYERS") != nullptr;
    const auto host =
        morphglass::SDLHost::create(options, [&] { return makeGallerySplitViewController(component); });
    if (!host) {
        return EXIT_FAILURE;
    }
    host->run();
    return EXIT_SUCCESS;
}
