//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Toolbar/ToolbarDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/Toolbar/Toolbar.h"

using namespace morphglass;

namespace {
// A photograph with its bar, whose items give way to others while things are being selected.
class PhotographWithBar final : public View {
    public:
    void install() {
        bar_ = std::make_shared<Toolbar>();
        addSubview(bar_);
        const auto symbol = [](const char *name) {
            auto item = std::make_shared<BarButtonItem>();
            item->setImage(Image::systemNamed(name));
            return item;
        };
        const auto turn = [weak = std::weak_ptr(
                               std::static_pointer_cast<PhotographWithBar>(shared_from_this())
                           )](bool selects) {
            return [weak, selects] {
                if (const auto self = weak.lock()) {
                    self->bar_->setItems(selects ? self->selecting_ : self->viewing_, true);
                }
            };
        };
        const auto adjust = symbol("slider.horizontal.3");
        adjust->setMenu(
            Menu::create({Action::create("Crop"), Action::create("Rotate"), Action::create("Filters")})
        );
        const auto done = std::make_shared<BarButtonItem>("Done", turn(false));
        done->setProminent(true);
        viewing_ = {
            symbol("square.and.arrow.up"),
            BarButtonItem::flexibleSpace(),
            symbol("heart"),
            symbol("info.circle"),
            adjust,
            BarButtonItem::flexibleSpace(),
            std::make_shared<BarButtonItem>("Select", turn(true))
        };
        selecting_ = {
            symbol("trash"),
            BarButtonItem::flexibleSpace(),
            symbol("folder"),
            symbol("tag"),
            BarButtonItem::flexibleSpace(),
            done
        };
        bar_->setItems(viewing_);
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const auto safe = safeAreaInsets();
        bar_->setFrame(
            {safe.left, size.height - safe.bottom - 44 - 12, size.width - safe.left - safe.right, 44}
        );
    }

    private:
    std::shared_ptr<Toolbar> bar_;
    std::vector<std::shared_ptr<BarButtonItem>> viewing_;
    std::vector<std::shared_ptr<BarButtonItem>> selecting_;
};
} // namespace

std::shared_ptr<ViewController> makeToolbarDemo() {
    const auto view = std::make_shared<PhotographWithBar>();
    view->install();
    return makeGalleryStage({{.content = view, .photograph = GalleryWallpaper::Coast}});
}
