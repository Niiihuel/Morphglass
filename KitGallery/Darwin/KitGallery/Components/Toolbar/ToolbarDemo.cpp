//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Toolbar/ToolbarDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"

using namespace morphglass;

namespace {
class ToolbarCard final : public View {
    public:
    static std::shared_ptr<ToolbarCard> create(GalleryWallpaper wallpaper) {
        auto card = std::make_shared<ToolbarCard>();
        card->wallpaper_ = std::make_shared<GalleryWallpaperView>(wallpaper);
        card->wallpaper_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        card->addSubview(card->wallpaper_);
        card->bar = std::make_shared<Toolbar>();
        card->addSubview(card->bar);
        return card;
    }

    std::shared_ptr<Toolbar> bar;

    protected:
    void layoutSubviews() override {
        const auto size = bounds().size;
        wallpaper_->setFrame(bounds());
        bar->setFrame({0, size.height - 44 - 16, size.width, 44});
    }

    private:
    std::shared_ptr<GalleryWallpaperView> wallpaper_;
};
} // namespace

std::vector<GallerySection> toolbarDemoSections() {
    auto chosen = std::make_shared<Label>();
    chosen->setText("Nothing tapped yet");
    const auto say = [weak = std::weak_ptr(chosen)](const std::string &name) {
        if (const auto label = weak.lock()) {
            label->setText("Tapped " + name);
        }
    };
    const auto symbol = [say](const char *symbol, const std::string &name) {
        auto item = std::make_shared<BarButtonItem>("", [say, name] { say(name); });
        item->setImage(Image::systemNamed(symbol));
        return item;
    };
    const auto choice = [say](const char *title, const char *image) {
        return Action::create(title, image ? Image::systemNamed(image) : nullptr, {}, [say, title](Action &) {
            say(title);
        });
    };
    auto adjust = std::make_shared<BarButtonItem>();
    adjust->setImage(Image::systemNamed("slider.horizontal.3"));
    adjust->setMenu(
        Menu::create(
            {},
            nullptr,
            {},
            {},
            {choice("Crop", nullptr), choice("Rotate", nullptr), choice("Filters", nullptr)}
        )
    );
    const auto photo = ToolbarCard::create(GalleryWallpaper::Coast);
    photo->bar->setItems(
        {symbol("square.and.arrow.up", "Share"),
         BarButtonItem::flexibleSpace(),
         symbol("heart", "Favorite"),
         symbol("info.circle", "Info"),
         adjust,
         BarButtonItem::flexibleSpace(),
         symbol("trash", "Delete")}
    );

    const auto mail = ToolbarCard::create(GalleryWallpaper::Waves);
    auto withMenu = std::make_shared<BarButtonItem>();
    withMenu->setImage(Image::systemNamed("ellipsis"));
    withMenu->setMenu(
        Menu::create(
            {},
            nullptr,
            {},
            {},
            {choice("Move", "folder"), choice("Archive", "archivebox"), choice("Print", "printer")}
        )
    );
    auto send = std::make_shared<BarButtonItem>("Send", [say] { say("Send"); });
    send->setProminent(true);
    const std::vector<std::shared_ptr<BarButtonItem>> reading{
        withMenu,
        BarButtonItem::flexibleSpace(),
        std::make_shared<BarButtonItem>("Reply", [say] { say("Reply"); }),
        send
    };
    const std::vector<std::shared_ptr<BarButtonItem>> selecting{
        symbol("folder", "Move"),
        symbol("tag", "Label"),
        BarButtonItem::flexibleSpace(),
        symbol("trash", "Delete")
    };
    mail->bar->setItems(reading);
    auto selects = std::make_shared<Switch>();
    selects->addAction(
        [weak = std::weak_ptr(mail->bar), reading, selecting](const std::shared_ptr<Control> &sender) {
            if (const auto bar = weak.lock()) {
                bar->setItems(std::static_pointer_cast<Switch>(sender)->isOn() ? selecting : reading, true);
            }
        },
        ControlEvent::ValueChanged
    );
    return {
        {"Grouped Items", {GalleryRow::card(photo, 200)}, "Items next to each other share their glass, and a menu grows out of all of it."},
        {"Menu & Prominent Item",
         {GalleryRow::card(mail, 200), GalleryRow::value("Select Messages", selects)},
         "The switch replaces the items."},
        {"Last Action", {GalleryRow::sample(chosen, 24)}},
    };
}
