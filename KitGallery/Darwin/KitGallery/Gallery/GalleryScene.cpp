//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include <array>

namespace {
const std::array<std::string_view, galleryCatalogSize> names = {
    "Tab Bar",
    "Segmented Control",
    "Switch",
    "Liquid Lens",
    "Control & Flex",
    "Image View",
    "View",
    "Button",
    "Text",
    "Scroll View",
    "Navigation",
    "Collection View",
    "Alert",
    "Slider",
    "Visual Effect",
    "Progress View",
    "Activity Indicator",
    "Stepper",
    "Page Control",
    "Pointer",
    "Picker View",
    "Context Menu",
    "Route Picker",
    "Text Field",
    "Stack View",
    "Page View Controller",
    "Tab Bar Controller",
    "Refresh Control",
    "Calendar View",
    "Toolbar",
    "Date Picker",
    "Content Unavailable",
    "Popover",
    "Text View",
    "Search Bar",
    "Table View",
    "Color Well",
    "Gauge",
    "Disclosure Group",
    "Control Group",
    "Search Controller",
    "Grid",
    "Async Image",
    "Mesh Gradient",
    "Form",
    "Outline",
    "Edit Menu & Tool Tips",
    "Table & Inspector",
    "Document",
    "Drag & Drop",
    "Shapes & Gradients",
    "Symbol Effects",
    "Text Transitions",
    "Animators",
    "Canvas & Timeline",
    "Scroll Transitions",
    "Zoom Transition",
    "Zooming",
    "Tips",
    "Split View",
    "Matched Geometry",
    "Dragging in Lists",
    "Scroll Edge Effects",
    "Background Extension",
    "Corners",
    "Split View Controller",
    "Glass Transitions",
    "Text Loupe",
    "Font Picker",
    "Sheet",
    "Text Formatting",
    "Video Player",
    "Now Playing",
    "Device Card",
    "Welcome",
    "File Picker",
    "Charts",
    "Control Tile",
    "Posters & Cards",
    "Face Scan",
    "Dock",
    "Widgets"
};
} // namespace

size_t galleryComponentCount() {
    return names.size();
}

std::string_view galleryComponentName(size_t index) {
    return names.at(index);
}
