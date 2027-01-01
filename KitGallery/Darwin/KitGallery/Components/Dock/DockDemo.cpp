//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Dock/DockDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Dock/Dock.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>

using namespace morphglass;

namespace {
// A symbol on a rounded square of two colors, with the margin that the icons of a Dock have.
class IconSource final : public lightmorph::ImageSource {
    public:
    IconSource(const char *symbol, lightmorph::Color top, lightmorph::Color bottom)
        : symbol_(makeSymbol(symbol)), top_(top), bottom_(bottom) {}

    lightmorph::Size pixelSize() const override {
        return {side, side};
    }

    bool rasterize(
        size_t width, size_t height, lightmorph::Size contentSize, std::vector<uint8_t> &pixels
    ) const override {
        if (width < side || height < side || contentSize != pixelSize()) {
            return false;
        }
        pixels.assign(width * height * 4, 0);
        constexpr double half = side / 2.0;
        constexpr double radius = side * 0.8125 / 2;
        for (size_t y = 0; y < side; ++y) {
            for (size_t x = 0; x < side; ++x) {
                const double u = std::abs(x + 0.5 - half) / radius;
                const double v = std::abs(y + 0.5 - half) / radius;
                const double edge = std::pow(std::pow(u, 5) + std::pow(v, 5), 0.2);
                const double alpha = std::clamp((1 - edge) * radius + 0.5, 0.0, 1.0);
                const double part = double(y) / side;
                uint8_t *pixel = &pixels[(y * width + x) * 4];
                pixel[2] = channel(std::lerp(top_.red, bottom_.red, part) * alpha);
                pixel[1] = channel(std::lerp(top_.green, bottom_.green, part) * alpha);
                pixel[0] = channel(std::lerp(top_.blue, bottom_.blue, part) * alpha);
                pixel[3] = channel(alpha);
            }
        }
        drawSymbol(width, pixels);
        return true;
    }

    private:
    // Of `symbolSize` pixels, whatever density symbols have.
    static std::shared_ptr<const Image> makeSymbol(const char *name) {
        const auto sized = [&](double size) {
            return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size));
        };
        const auto symbol = sized(symbolSize);
        return symbol && symbol->scale() != 1 ? sized(symbolSize / symbol->scale()) : symbol;
    }

    static uint8_t channel(double value) {
        return uint8_t(std::lround(std::clamp(value, 0.0, 1.0) * 255));
    }

    void drawSymbol(size_t stride, std::vector<uint8_t> &pixels) const {
        if (!symbol_) {
            return;
        }
        const auto size = symbol_->pixelSize();
        const size_t width = size_t(size.width);
        const size_t height = size_t(size.height);
        std::vector<uint8_t> drawn;
        if (width > side || height > side || !symbol_->source()->rasterize(width, height, size, drawn)) {
            return;
        }
        const size_t left = (side - width) / 2;
        const size_t top = (side - height) / 2;
        for (size_t y = 0; y < height; ++y) {
            for (size_t x = 0; x < width; ++x) {
                const double alpha = drawn[(y * width + x) * 4 + 3] / 255.0;
                uint8_t *pixel = &pixels[((y + top) * stride + x + left) * 4];
                for (size_t index = 0; index < 3; ++index) {
                    pixel[index] = uint8_t(std::lround(std::lerp(double(pixel[index]), 255.0, alpha)));
                }
            }
        }
    }

    // In pixels, for the largest picture of a Dock at twice the density.
    static constexpr size_t side = 256;
    static constexpr double symbolSize = 104;
    std::shared_ptr<const Image> symbol_;
    lightmorph::Color top_;
    lightmorph::Color bottom_;
};

DockItem item(const char *title, const char *symbol, lightmorph::Color top, lightmorph::Color bottom) {
    DockItem result;
    result.identifier = result.title = title;
    result.image = makeAppIcon(symbol, top, bottom);
    return result;
}

std::vector<DockItem> makeItems() {
    auto finder = item("Files", "folder.fill", {0.35, 0.78, 1, 1}, {0.05, 0.45, 0.95, 1});
    finder.isRunning = finder.isFixed = true;
    auto mail = item("Mail", "envelope.fill", {0.3, 0.75, 1, 1}, {0.1, 0.35, 0.95, 1});
    mail.badge = "3";
    auto music = item("Music", "music.note", {1, 0.4, 0.5, 1}, {0.95, 0.15, 0.3, 1});
    music.isRunning = true;
    auto notes = item("Notes", "square.and.pencil", {1, 0.85, 0.35, 1}, {0.95, 0.65, 0.1, 1});
    notes.isRunning = notes.isRecent = true;
    auto trash = item("Trash", "trash.fill", {0.75, 0.78, 0.82, 1}, {0.5, 0.53, 0.58, 1});
    trash.isFixed = true;
    return {
        std::move(finder),
        std::move(mail),
        item("Messages", "bubble.left.fill", {0.45, 0.95, 0.5, 1}, {0.1, 0.75, 0.25, 1}),
        item("Photos", "photo", {1, 0.75, 0.35, 1}, {0.95, 0.45, 0.2, 1}),
        std::move(music),
        item("Calendar", "calendar", {0.95, 0.45, 0.42, 1}, {0.85, 0.2, 0.2, 1}),
        item("Settings", "gearshape.fill", {0.65, 0.67, 0.7, 1}, {0.35, 0.37, 0.4, 1}),
        DockItem::separator("recent"),
        std::move(notes),
        DockItem::separator("separator"),
        item("Downloads", "tray", {0.45, 0.8, 1, 1}, {0.15, 0.55, 0.95, 1}),
        std::move(trash)
    };
}

DockStack makeDownloads() {
    DockStack result{.title = "Downloads", .openTitle = [](size_t left) {
                         return left ? std::to_string(left) + " More in Files" : "Open in Files";
                     }};
    const auto add =
        [&](const char *title, const char *symbol, lightmorph::Color top, lightmorph::Color bottom) {
            const auto file = item(title, symbol, top, bottom);
            result.items.push_back({file.identifier, file.title, file.image});
        };
    add("Budget.pdf", "doc.fill", {1, 0.5, 0.45, 1}, {0.85, 0.2, 0.2, 1});
    add("Coast.jpg", "photo", {1, 0.75, 0.35, 1}, {0.95, 0.45, 0.2, 1});
    add("Demo.m4a", "music.note", {0.8, 0.55, 1, 1}, {0.5, 0.25, 0.9, 1});
    add("Trip", "folder.fill", {0.35, 0.78, 1, 1}, {0.05, 0.45, 0.95, 1});
    return result;
}

// Fills the stage, and does for the Dock what a desktop would.
class Desktop final : public View, public DockDelegate {
    public:
    void install() {
        dock_ = Dock::create(makeItems());
        dock_->setDelegate(std::static_pointer_cast<Desktop>(shared_from_this()));
        addSubview(dock_);
    }

    // A window to put into the Dock.
    void addNote() {
        note_ = std::make_shared<View>();
        note_->setBackgroundColor(Color::secondarySystemBackground());
        note_->layer()->setCornerRadius(16);
        note_->layer()->setShadowOpacity(0.35f);
        note_->layer()->setShadowRadius(14);
        note_->layer()->setShadowOffset({0, 8});
        auto configuration = ButtonConfiguration::glass();
        configuration.title = "Minimize";
        minimize_ = std::make_shared<Button>(ButtonType::System);
        minimize_->setConfiguration(configuration);
        minimize_->addAction(
            [weak = weak_from_this()](const auto &) {
                if (const auto self = std::static_pointer_cast<Desktop>(weak.lock())) {
                    auto window = item("Note", "square.and.pencil", {1, 0.85, 0.35, 1}, {0.95, 0.65, 0.1, 1});
                    window.isFixed = true;
                    self->dock_->minimize(self->note_, std::move(window));
                }
            },
            ControlEvent::TouchUpInside
        );
        note_->addSubview(minimize_);
        insertSubview(note_, 0);
    }

    const std::shared_ptr<Dock> &dock() const {
        return dock_;
    }

    void dockDidSelectItem(Dock &dock, const DockItem &item) override {
        if (item.identifier == "Note") {
            dock.restore(item.identifier);
        } else if (item.identifier == "Downloads") {
            dock.showStack(item.identifier, makeDownloads());
        } else if (!item.isRunning && !item.isFixed) {
            dock.bounceItem(item.identifier);
            opening_[item.identifier] = -1;
            setNeedsAnimationUpdate();
        }
    }

    void dockDidRemoveItem(Dock &, const DockItem &item) override {
        if (item.isRunning) {
            leaving_.insert(item.identifier);
        }
    }

    void dockDidMoveItem(Dock &, const DockItem &item) override {
        leaving_.erase(item.identifier);
    }

    std::shared_ptr<Menu> dockMenuForItem(Dock &dock, const DockItem &item) override {
        if (item.isSeparator) {
            return makeDockMenu(dock);
        }
        std::vector<std::shared_ptr<MenuElement>> rows;
        const auto weak = weak_from_this();
        const auto row = [&](const char *title, void (Desktop::*perform)(const std::string &)) {
            return Action::create(title, [weak, perform, identifier = item.identifier](Action &) {
                if (const auto self = std::static_pointer_cast<Desktop>(weak.lock())) {
                    ((*self).*perform)(identifier);
                }
            });
        };
        if (!item.isFixed) {
            rows.push_back(
                Menu::create(
                    "Options",
                    {item.isRecent ? row("Keep in Dock", &Desktop::keep)
                                   : row("Remove from Dock", &Desktop::remove)}
                )
            );
        }
        rows.push_back(
            Menu::create(
                "",
                nullptr,
                {},
                MenuOptions::DisplayInline,
                {item.isRunning && !item.isFixed ? row("Quit", &Desktop::quit) : row("Open", &Desktop::open)}
            )
        );
        return Menu::create(std::move(rows));
    }

    protected:
    void layoutSubviews() override {
        dock_->setFrame(bounds());
        if (note_) {
            constexpr lightmorph::Size size{220, 130};
            const auto inset = safeAreaInsets();
            const lightmorph::Size area{bounds().size.width - inset.left - inset.right, bounds().size.height};
            note_->setBounds({0, 0, size.width, size.height});
            note_->setCenter({inset.left + area.width / 2, area.height * 0.4});
            const auto fitting = minimize_->sizeThatFits(size);
            minimize_->setFrame(
                {(size.width - fitting.width) / 2,
                 (size.height - fitting.height) / 2,
                 fitting.width,
                 fitting.height}
            );
        }
    }

    // An app takes a while to open.
    bool advanceAnimations(double timestamp) override {
        const bool runs = View::advanceAnimations(timestamp);
        constexpr double wait = 2;
        std::vector<std::string> opened;
        for (auto &[identifier, start] : opening_) {
            if (start < 0) {
                start = timestamp;
            } else if (timestamp - start >= wait) {
                opened.push_back(identifier);
            }
        }
        for (const auto &identifier : opened) {
            opening_.erase(identifier);
            dock_->stopBouncingItem(identifier);
            setRunning(identifier, true);
        }
        return runs || !opening_.empty();
    }

    private:
    void setRunning(const std::string &identifier, bool running) {
        auto items = dock_->items();
        for (auto &item : items) {
            if (item.identifier == identifier) {
                item.isRunning = running;
            }
        }
        dock_->setItems(std::move(items));
    }

    void open(const std::string &identifier) {
        for (const auto &item : dock_->items()) {
            if (item.identifier == identifier) {
                dockDidSelectItem(*dock_, DockItem(item));
                return;
            }
        }
    }

    void quit(const std::string &identifier) {
        const auto &items = dock_->items();
        const auto item = std::ranges::find(items, identifier, &DockItem::identifier);
        if (item != items.end() && (item->isRecent || leaving_.erase(identifier))) {
            remove(identifier);
        } else {
            setRunning(identifier, false);
        }
    }

    // At the end of those that stay.
    void keep(const std::string &identifier) {
        auto items = dock_->items();
        const auto item = std::ranges::find(items, identifier, &DockItem::identifier);
        const auto end = std::ranges::find(items, "recent", &DockItem::identifier);
        item->isRecent = false;
        std::rotate(end, item, std::next(item));
        dock_->setItems(std::move(items));
    }

    void remove(const std::string &identifier) {
        auto items = dock_->items();
        std::erase_if(items, [&](const auto &item) { return item.identifier == identifier; });
        dock_->setItems(std::move(items));
    }

    std::shared_ptr<Menu> makeDockMenu(Dock &dock) {
        const auto weak = std::weak_ptr(dock_);
        const auto row = [&](std::string title, auto change) {
            return Action::create(std::move(title), [weak, change](Action &) {
                if (const auto dock = weak.lock()) {
                    change(*dock);
                }
            });
        };
        const auto side = [&](const char *title, DockEdge edge) {
            const auto action = row(title, [edge](Dock &dock) { dock.setEdge(edge); });
            action->setState(dock.edge() == edge ? MenuElementState::On : MenuElementState::Off);
            return action;
        };
        return Menu::create(
            {row(dock.autohides() ? "Turn Hiding Off" : "Turn Hiding On",
                 [](Dock &dock) { dock.setAutohides(!dock.autohides()); }),
             row(dock.magnifiedSize() ? "Turn Magnification Off" : "Turn Magnification On",
                 [](Dock &dock) {
                     dock.setMagnifiedSize(dock.magnifiedSize() ? std::nullopt : std::optional(96.0));
                 }),
             Menu::create(
                 "Position on Screen",
                 {side("Left", DockEdge::Left),
                  side("Bottom", DockEdge::Bottom),
                  side("Right", DockEdge::Right)}
             )}
        );
    }

    std::shared_ptr<Dock> dock_;
    std::shared_ptr<View> note_;
    std::shared_ptr<Button> minimize_;
    // The apps that are opening, since when.
    std::map<std::string, double> opening_;
    // Those that run and are not kept any more: they go when they end.
    std::set<std::string> leaving_;
};

GalleryStagePane pane(
    const char *title, const char *caption, const std::function<void(Dock &)> &configure, bool hasNote = false
) {
    const auto desktop = std::make_shared<Desktop>();
    desktop->install();
    if (hasNote) {
        desktop->addNote();
    }
    desktop->dock()->setTileSize(48);
    configure(*desktop->dock());
    return {
        .title = title,
        .content = desktop,
        .photograph = GalleryWallpaper::Coast,
        .caption = makeStageCaption(caption)
    };
}
} // namespace

std::shared_ptr<const Image>
makeAppIcon(const char *symbol, lightmorph::Color top, lightmorph::Color bottom) {
    return Image::fromSource(std::make_shared<IconSource>(symbol, top, bottom), 4);
}

std::shared_ptr<ViewController> makeDockDemo() {
    return makeGalleryStage(
        {pane(
             "Magnified",
             "Drag an item to move it or take it out, and press the other button for its menu",
             [](Dock &dock) { dock.setMagnifiedSize(80); },
             true
         ),
         pane("Side", "At an edge of the screen", [](Dock &dock) { dock.setEdge(DockEdge::Left); }),
         pane("Hidden", "Take the pointer to the bottom edge", [](Dock &dock) { dock.setAutohides(true); })}
    );
}
