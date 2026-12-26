//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Sheet/SheetDemo.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"

using namespace morphglass;
using Detent = SheetPresentationController::Detent;

namespace {
class Places final : public ViewController {
    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        setTitle("Places");
        const auto item = [](const char *title, const char *symbol) {
            OutlineNode node;
            node.title = title;
            node.image = Image::systemNamed(symbol);
            return node;
        };
        std::vector<OutlineNode> nodes;
        for (int i = 0; i < 4; ++i) {
            nodes.insert(
                nodes.end(),
                {item("Favorites", "star"),
                 item("Recents", "clock"),
                 item("Shared", "person.2"),
                 item("Projects", "folder"),
                 item("Photos", "photo")}
            );
        }
        list_ = OutlineView::create(std::move(nodes), CollectionLayoutListAppearance::InsetGrouped);
        view()->addSubview(list_);
        const auto close = [weak = weak_from_this()] {
            if (const auto self = std::static_pointer_cast<Places>(weak.lock())) {
                self->dismiss();
            }
        };
        const auto cancel = std::make_shared<BarButtonItem>("", close);
        cancel->setImage(Image::systemNamed("xmark"));
        const auto done = std::make_shared<BarButtonItem>("", close);
        done->setImage(Image::systemNamed("checkmark"));
        done->setProminent(true);
        navigationItem()->setLeftBarButtonItems({cancel});
        navigationItem()->setRightBarButtonItems({done});
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        list_->setFrame(view()->bounds());
    }

    private:
    std::shared_ptr<OutlineView> list_;
};

GalleryRow
row(const std::shared_ptr<std::weak_ptr<ViewController>> &page,
    const char *title,
    std::vector<Detent> detents,
    bool undimmed = false) {
    return GalleryRow::action(title, [page, detents = std::move(detents), undimmed] {
        const auto presenter = page->lock();
        if (!presenter) {
            return;
        }
        const auto navigation = std::make_shared<NavigationController>();
        navigation->setViewControllers({std::make_shared<Places>()});
        navigation->setModalPresentationStyle(PresentationStyle::PageSheet);
        const auto sheet = navigation->sheetPresentationController();
        sheet->setDetents(detents);
        sheet->setPrefersGrabberVisible(detents.size() > 1);
        if (undimmed) {
            sheet->setLargestUndimmedDetentIdentifier(SheetPresentationController::mediumDetentIdentifier);
        }
        presenter->present(navigation, true);
    });
}
} // namespace

std::shared_ptr<ViewController> makeSheetDemo() {
    const auto presenter = std::make_shared<std::weak_ptr<ViewController>>();
    const auto low = Detent::custom("low", [](const SheetPresentationController::DetentResolutionContext &) {
        return 260;
    });
    const auto page = std::make_shared<GalleryListPage>(
        "Sheet",
        std::vector<GallerySection>{
            {"Heights",
             {row(presenter, "Large", {Detent::large()}),
              row(presenter, "Medium and Large", {Detent::medium(), Detent::large()}),
              row(presenter, "Medium, Without Dimming", {Detent::medium(), Detent::large()}, true),
              row(presenter, "260 Points and Medium", {low, Detent::medium()})},
             "In a window as wide as a phone a sheet that is not at its full height is glass, and it turns "
             "opaque "
             "as it grows. In a wider one it is a panel in the middle."}
        }
    );
    *presenter = page;
    return page;
}
