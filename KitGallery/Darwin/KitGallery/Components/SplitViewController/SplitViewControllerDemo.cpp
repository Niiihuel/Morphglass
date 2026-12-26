//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/SplitViewController/SplitViewControllerDemo.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListPage.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Switch/Switch.h"
#include <array>
#include <functional>

using namespace morphglass;

namespace {
using Column = SplitViewController::Column;
using DisplayMode = SplitViewController::DisplayMode;
using SplitBehavior = SplitViewController::SplitBehavior;

class Mailboxes final : public ViewController {
    protected:
    void loadView() override {
        const auto box = [](std::string title, const char *symbol) {
            return OutlineNode{.title = std::move(title), .image = Image::systemNamed(symbol)};
        };
        setView(
            OutlineView::create(
                {
                    box("Inbox", "tray"),
                    box("Flagged", "flag"),
                    box("Sent", "paperplane"),
                    box("Archive", "archivebox"),
                    box("Trash", "trash"),
                },
                CollectionLayoutListAppearance::Sidebar
            )
        );
        setTitle("Mailboxes");
    }
};

std::shared_ptr<ViewController> messages() {
    GallerySection section;
    for (const auto *subject :
         {"Lunch on Friday", "The photos of the trip", "Your receipt", "Notes", "Welcome"}) {
        auto label = std::make_shared<Label>();
        label->setText(subject);
        section.rows.push_back(GalleryRow::sample(label, 24));
    }
    return std::make_shared<GalleryListPage>("Inbox", std::vector{std::move(section)});
}

std::shared_ptr<SegmentedControl>
choices(std::vector<std::string> titles, size_t selected, std::function<void(size_t)> choose) {
    const auto control = std::make_shared<SegmentedControl>();
    for (auto &title : titles) {
        control->insertSegment({.title = std::move(title)}, control->numberOfSegments());
    }
    control->setSelectedSegmentIndex(selected);
    control->addAction(
        [choose = std::move(choose)](const std::shared_ptr<Control> &sender) {
            if (const auto index =
                    std::static_pointer_cast<SegmentedControl>(sender)->selectedSegmentIndex()) {
                choose(*index);
            }
        },
        ControlEvent::ValueChanged
    );
    return control;
}

// The message's place has what changes the columns.
std::shared_ptr<ViewController> settings(const std::shared_ptr<SplitViewController> &split) {
    const auto weak = std::weak_ptr(split);
    const auto columns = choices({"One", "Two", "Three"}, 2, [weak](size_t index) {
        if (const auto self = weak.lock()) {
            // The behavior makes them its own.
            constexpr std::array modes{
                DisplayMode::SecondaryOnly, DisplayMode::OneBesideSecondary, DisplayMode::TwoBesideSecondary
            };
            self->setPreferredDisplayMode(modes.at(index), true);
        }
    });
    const auto behavior = choices({"Tile", "Overlay", "Displace"}, 0, [weak](size_t index) {
        if (const auto self = weak.lock()) {
            constexpr std::array behaviors{
                SplitBehavior::Tile, SplitBehavior::Overlay, SplitBehavior::Displace
            };
            self->setPreferredSplitBehavior(behaviors.at(index));
        }
    });
    const auto material = std::make_shared<Switch>();
    material->setOn(true);
    material->addAction(
        [weak](const std::shared_ptr<Control> &sender) {
            if (const auto self = weak.lock()) {
                self->setPrimaryBackgroundStyle(
                    std::static_pointer_cast<Switch>(sender)->isOn()
                        ? SplitViewController::BackgroundStyle::Sidebar
                        : SplitViewController::BackgroundStyle::None
                );
            }
        },
        ControlEvent::ValueChanged
    );
    const auto page = std::make_shared<GalleryListPage>(
        "Message",
        std::vector<GallerySection>{
            {"Columns",
             {GalleryRow::sample(columns, 32), GalleryRow::sample(behavior, 32)},
             "Drag the edge of a column to make it wider, or well past its minimum to hide it. With a "
             "finger, "
             "drag from the edge of the window to bring it back."},
            {"Sidebar", {GalleryRow::value("Material", material)}, {}},
        }
    );
    const auto done = std::make_shared<BarButtonItem>("Done", [weak] {
        if (const auto self = weak.lock()) {
            self->dismiss(true);
        }
    });
    done->setProminent(true);
    page->navigationItem()->setRightBarButtonItems({done});
    return page;
}

std::shared_ptr<ViewController> mail() {
    const auto split = std::make_shared<SplitViewController>();
    split->setViewController(std::make_shared<Mailboxes>(), Column::Primary);
    split->setViewController(messages(), Column::Supplementary);
    split->setViewController(settings(split), Column::Secondary);
    split->setColumnWidth({.minimum = 160, .preferred = 200, .maximum = 320}, Column::Primary);
    split->setColumnWidth({.minimum = 200, .preferred = 260, .maximum = 360}, Column::Supplementary);
    split->setPreferredSplitBehavior(SplitBehavior::Tile);
    split->setPreferredDisplayMode(DisplayMode::TwoBesideSecondary);
    split->setModalPresentationStyle(PresentationStyle::FullScreen);
    return split;
}
} // namespace

std::shared_ptr<ViewController> makeSplitViewControllerDemo() {
    const auto presenter = std::make_shared<std::weak_ptr<ViewController>>();
    const auto page = std::make_shared<GalleryListPage>(
        "Split View Controller",
        std::vector<GallerySection>{
            {"Three Columns",
             {GalleryRow::action(
                 "Open Mail",
                 [presenter] {
                     if (const auto self = presenter->lock()) {
                         self->present(mail(), true);
                     }
                 }
             )},
             "A window as narrow as a phone shows one column at a time. The gallery itself has two."},
        }
    );
    *presenter = page;
    return page;
}
