//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/ContentUnavailable/ContentUnavailableDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/ContentUnavailable/ContentUnavailableConfiguration.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"

using namespace morphglass;

namespace {
class ContentUnavailableDemoController final : public ViewController {
    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        view()->setBackgroundColor(Color::systemBackground());
        content_ = std::make_shared<ViewController>();
        addChild(content_);
        view()->addSubview(content_->view());
        content_->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));

        choice_ = std::make_shared<SegmentedControl>();
        choice_->insertSegment({"Empty"}, 0);
        choice_->insertSegment({"Loading"}, 1);
        choice_->insertSegment({"Search"}, 2);
        choice_->setSelectedSegmentIndex(0);
        choice_->addAction(
            [weak = weak_from_this()](const std::shared_ptr<Control> &) {
                if (const auto self =
                        std::static_pointer_cast<ContentUnavailableDemoController>(weak.lock())) {
                    self->show();
                }
            },
            ControlEvent::ValueChanged
        );
        view()->addSubview(choice_);
        show();
    }

    void viewDidLayoutSubviews() override {
        const auto size = view()->bounds().size;
        const auto safe = view()->safeAreaInsets();
        content_->view()->setFrame({0, 0, size.width, size.height});
        const auto choice = galleryControlSize(*choice_, {360, 32});
        const double width = std::min(choice.width, size.width - safe.left - safe.right - 32);
        choice_->setFrame(
            {safe.left + (size.width - safe.left - safe.right - width) / 2,
             safe.top + 16,
             width,
             choice.height}
        );
    }

    private:
    void show() {
        auto shown = ContentUnavailableConfiguration::empty();
        switch (choice_->selectedSegmentIndex().value_or(0)) {
            case 1:
                shown = ContentUnavailableConfiguration::loading();
                break;
            case 2:
                shown = ContentUnavailableConfiguration::search("Aurora");
                break;
            default:
                shown.image = Image::systemNamed("tray");
                shown.text = "No Mail";
                shown.secondaryText = "New messages you receive will appear here.";
                shown.button.configuration.title = "Look for Messages";
                shown.button.action = [weak = std::weak_ptr(choice_), self = weak_from_this()] {
                    const auto choice = weak.lock();
                    const auto demo = std::static_pointer_cast<ContentUnavailableDemoController>(self.lock());
                    if (choice && demo) {
                        choice->setSelectedSegmentIndex(1);
                        demo->show();
                    }
                };
        }
        content_->setContentUnavailableConfiguration(
            std::make_shared<ContentUnavailableConfiguration>(shown)
        );
    }

    std::shared_ptr<ViewController> content_;
    std::shared_ptr<SegmentedControl> choice_;
};
} // namespace

std::shared_ptr<ViewController> makeContentUnavailableDemoController() {
    return std::make_shared<ContentUnavailableDemoController>();
}
