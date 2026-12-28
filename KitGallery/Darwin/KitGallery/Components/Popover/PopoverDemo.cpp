//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Popover/PopoverDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/VisualEffects/BlurEffect.h"

using namespace morphglass;

namespace {
class BrightnessController final : public ViewController {
    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        title_ = std::make_shared<Label>();
        title_->setText("Brightness");
        title_->setFont(Font::systemFont(17, FontWeight::Semibold));
        view()->addSubview(title_);
        slider_ = std::make_shared<Slider>();
        slider_->setValue(0.6F, false);
        view()->addSubview(slider_);
        more_ = std::make_shared<Button>(ButtonType::System);
        more_->setTitle("Show More");
        more_->addAction(
            [weak = weak_from_this()](const std::shared_ptr<Control> &) {
                if (const auto self = std::static_pointer_cast<BrightnessController>(weak.lock())) {
                    const bool tall = self->preferredContentSize().height > 160;
                    self->more_->setTitle(tall ? "Show More" : "Show Less");
                    self->setPreferredContentSize({260, tall ? 150.0 : 240.0});
                }
            },
            ControlEvent::TouchUpInside
        );
        view()->addSubview(more_);
    }

    void viewDidLayoutSubviews() override {
        const auto size = view()->bounds().size;
        title_->setFrame({20, 18, size.width - 40, 22});
        slider_->setFrame({20, 54, size.width - 40, 34});
        more_->setFrame({20, size.height - 48, size.width - 40, 36});
    }

    private:
    std::shared_ptr<Label> title_;
    std::shared_ptr<Slider> slider_;
    std::shared_ptr<Button> more_;
};

class PopoverDemoController final : public ViewController {
    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        wallpaper_ = std::make_shared<GalleryWallpaperView>(GalleryWallpaper::Waves);
        wallpaper_->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
        wallpaper_->setClipsToBounds(true);
        view()->addSubview(wallpaper_);
        for (const auto *title : {"Top", "Leading", "Actions", "Trailing", "Bottom", "Panel", "Panel"}) {
            auto button = std::make_shared<Button>(ButtonType::System);
            ButtonConfiguration configuration;
            configuration.style = ButtonConfiguration::Style::Filled;
            configuration.title = title;
            configuration.cornerRadius = 18;
            button->setConfiguration(configuration);
            button->addAction(
                [weak = weak_from_this()](const std::shared_ptr<Control> &sender) {
                    if (const auto self = weak.lock()) {
                        static_cast<PopoverDemoController &>(*self).open(sender);
                    }
                },
                ControlEvent::TouchUpInside
            );
            view()->addSubview(button);
            buttons_.push_back(std::move(button));
        }
        // Away from a Mac, its glass becomes what it opens.
        barItem_ = BarButtonItem::systemItem(BarButtonSystemItem::Action, [weak = weak_from_this()] {
            if (const auto self = weak.lock()) {
                static_cast<PopoverDemoController &>(*self).open(nullptr);
            }
        });
        navigationItem()->setRightBarButtonItem(barItem_);
    }

    void viewDidLayoutSubviews() override {
        const auto size = view()->bounds().size;
        const auto safe = view()->safeAreaInsets();
        wallpaper_->setFrame({0, 0, size.width, size.height});
        lightmorph::Size button{104, 36};
        for (const auto &each : buttons_) {
            button = galleryControlSize(*each, button);
        }
        const double left = safe.left + 16;
        const double right = size.width - safe.right - 16 - button.width;
        const double top = safe.top + 16;
        const double bottom = size.height - safe.bottom - 16 - button.height;
        const double middleX = (left + right) / 2;
        const double middleY = (top + bottom) / 2;
        const std::array<lightmorph::Point, 7> origins{
            {{middleX, top},
             {left, middleY},
             {middleX, middleY},
             {right, middleY},
             {middleX, bottom},
             {left, top},
             {right, top}}
        };
        for (size_t index = 0; index < buttons_.size(); ++index) {
            buttons_[index]->setFrame({origins[index].x, origins[index].y, button.width, button.height});
        }
    }

    private:
    void open(const std::shared_ptr<View> &source) {
        std::shared_ptr<ViewController> content;
        if (!source || source == buttons_[2]) {
            auto sheet =
                AlertController::create("Photo", "Choose an action", AlertController::Style::ActionSheet);
            sheet->addAction(AlertAction::create("Share", AlertAction::Style::Default));
            sheet->addAction(AlertAction::create("Duplicate", AlertAction::Style::Default));
            sheet->addAction(AlertAction::create("Delete", AlertAction::Style::Destructive));
            sheet->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
            content = sheet;
        } else {
            content = std::make_shared<BrightnessController>();
            content->setPreferredContentSize({260, 150});
        }
        content->setModalPresentationStyle(PresentationStyle::Popover);
        const auto popover = content->popoverPresentationController();
        popover->setSourceView(source);
        popover->setSourceItem(source ? nullptr : barItem_);
        popover->setAdaptsToSheet(false);
        if (source == buttons_[1] || source == buttons_[3]) {
            popover->setPermittedArrowDirections(PopoverArrowDirection::Left | PopoverArrowDirection::Right);
        }
        if (source == buttons_[5] || source == buttons_[6]) {
            // Without an arrow, as those of a menu bar.
            popover->setPanelAlignment(
                source == buttons_[5] ? PopoverPanelAlignment::Leading : PopoverPanelAlignment::Trailing
            );
        }
        if (source == buttons_[3]) {
            // A material in place of the glass, the arrow included.
            popover->setBackgroundEffect(BlurEffect::effectWithStyle(BlurEffectStyle::SystemMaterial));
        }
        present(content);
    }

    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::vector<std::shared_ptr<Button>> buttons_;
    std::shared_ptr<BarButtonItem> barItem_;
};
} // namespace

std::shared_ptr<ViewController> makePopoverDemoController() {
    return std::make_shared<PopoverDemoController>();
}
