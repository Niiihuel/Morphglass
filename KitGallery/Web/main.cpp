//
//  Created by ktiays on 2026/11/10.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

// KitGallery in the browser: the split-view gallery (a split view with the component list in
// its sidebar, collapsing to the list's navigation stack in a narrow window) rendered by Lightmorph's WebGPU
// backend into the page's canvas. `?component=<name>` selects the initial component page.

#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "Platform/Web/include/MorphglassCanvasHost.h"
#include "Source/Resources/Internal/ResourceLocation.h"
#include <emscripten/emscripten.h>
#include <optional>
#include <string>

namespace morphglass::detail {
std::span<const uint8_t> kitGalleryResourceArchive();
} // namespace morphglass::detail

// clang-format off
EM_JS(void, gallery_requested_component, (char *out, int capacity), {
    var name = new URLSearchParams(globalThis.location ? globalThis.location.search : "").get("component") || "";
    stringToUTF8(name, out, capacity);
});
// clang-format on

namespace {
std::optional<size_t> requestedComponent() {
    char name[256] = {};
    gallery_requested_component(name, sizeof(name));
    for (size_t component = 0; component < galleryComponentCount(); ++component) {
        if (galleryComponentName(component) == name) {
            return component;
        }
    }
    return std::nullopt;
}
} // namespace

int main() {
    morphglass::detail::registerEmbeddedResource(
        "KitGallery.resources", morphglass::detail::kitGalleryResourceArchive()
    );
    static const auto host = morphglass::CanvasHost::start("#canvas", [] {
        auto split = makeGallerySplitViewController(requestedComponent());
        if (const auto navigation = std::dynamic_pointer_cast<morphglass::NavigationController>(
                split->viewController(morphglass::SplitViewController::Column::Primary)
            )) {
            if (!navigation->viewControllers().empty()) {
                navigation->viewControllers().front()->setTitle("Morphglass Gallery");
            }
        }
        return split;
    });
    return 0;
}
