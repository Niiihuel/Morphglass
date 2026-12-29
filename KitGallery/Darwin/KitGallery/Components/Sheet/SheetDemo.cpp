//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Sheet/SheetDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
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

std::shared_ptr<Button> button(const char *title, std::vector<Detent> detents, bool undimmed = false) {
    return makeStageButton(
        title, [detents = std::move(detents), undimmed](const std::shared_ptr<View> &source) {
            const auto navigation = std::make_shared<NavigationController>();
            navigation->setViewControllers({std::make_shared<Places>()});
            navigation->setModalPresentationStyle(PresentationStyle::PageSheet);
            const auto sheet = navigation->sheetPresentationController();
            sheet->setDetents(detents);
            sheet->setPrefersGrabberVisible(detents.size() > 1);
            if (undimmed) {
                sheet->setLargestUndimmedDetentIdentifier(
                    SheetPresentationController::mediumDetentIdentifier
                );
            }
            source->viewControllerForAncestor()->present(navigation, true);
        }
    );
}
} // namespace

std::shared_ptr<ViewController> makeSheetDemo() {
    return makeGalleryStage({GalleryStagePane::grid(
        {},
        {button("Medium", {Detent::medium(), Detent::large()}),
         button("Large", {Detent::large()}),
         button("Undimmed", {Detent::medium(), Detent::large()}, true)},
        1,
        galleryStageButtonSize
    )});
}
