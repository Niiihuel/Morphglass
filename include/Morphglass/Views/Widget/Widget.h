//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/EdgeInsets.h"
#include "Scene/Layer.h"
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Image;
class View;

// The sizes of a widget on a Mac.
enum class WidgetFamily { Small, Medium, Large, ExtraLarge, ExtraLargePortrait };

lightmorph::Size sizeOfWidget(WidgetFamily family);

enum class WidgetRenderingMode {
    FullColor,
    // All in one white and without its background, as the desktop's while a window is over it.
    Accented
};

// What a widget is asked to draw itself for.
struct WidgetContext {
    // Of its placement on a board, for widgets of a kind that are configured each in its way. None in the
    // gallery.
    std::string identifier;
    WidgetFamily family = WidgetFamily::Small;
    // Of the content, between the margins.
    lightmorph::Size size;
    EdgeInsets margins;
    WidgetRenderingMode renderingMode = WidgetRenderingMode::FullColor;
    // In the gallery, where it shows an example at once.
    bool isPreview = false;

    bool operator==(const WidgetContext &) const = default;
};

// A part of a widget's content that is brighter than the rest when the widget steps back, such as its main
// figure. What it is inside of draws nothing of its own.
void setWidgetAccentable(View &view, bool isAccentable = true);

// What a widget shows from a date until that of the next.
struct WidgetEntry {
    using Date = std::chrono::system_clock::time_point;

    Date date;
    std::function<std::shared_ptr<View>(const WidgetContext &)> makeContent;
};

struct WidgetTimeline {
    // By date.
    std::vector<WidgetEntry> entries;
    // When to ask for another; without a date, after the last entry has begun.
    std::optional<WidgetEntry::Date> reloadDate;
    // Whether to ask for another at all before the app calls for it.
    bool reloads = true;
};

// A kind of widget, as an app offers it.
struct Widget {
    // Unique among those of a board.
    std::string kind;
    std::string application;
    std::shared_ptr<const Image> applicationImage;
    // In the gallery.
    std::string name;
    std::string description;
    // By size, from the smallest.
    std::vector<WidgetFamily> families{WidgetFamily::Small, WidgetFamily::Medium, WidgetFamily::Large};
    // Calls back with the entries, at once or later.
    std::function<void(const WidgetContext &, std::function<void(WidgetTimeline)>)> timeline;
    // What fills it behind its content, white or black without it.
    std::function<std::shared_ptr<View>(const WidgetContext &)> makeBackground;
    // Glass in place of the white or the black.
    bool hasGlass = false;
    // The controls that configure one of them, for its identifier. With it, the widget's menu opens them, and
    // its timeline is asked for again when they close.
    std::function<std::shared_ptr<View>(const std::string &identifier)> makeConfiguration;
    // Whether its content stays 18 points from its edges.
    bool hasMargins = true;
};
} // namespace morphglass
