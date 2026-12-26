//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Outline/OutlineDemo.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"

using namespace morphglass;

namespace {
class OutlineDemo final : public ViewController {
    protected:
    void loadView() override {
        const auto file = [](std::string title, const char *symbol = "doc.on.doc") {
            return OutlineNode{.title = std::move(title), .image = Image::systemNamed(symbol)};
        };
        const auto folder =
            [](std::string title, std::vector<OutlineNode> children, bool isExpanded = false) {
                return OutlineNode{
                    .title = std::move(title),
                    .image = Image::systemNamed("folder"),
                    .children = std::move(children),
                    .isExpanded = isExpanded
                };
            };
        setView(
            OutlineView::create({
                folder(
                    "Documents",
                    {folder("Letters", {file("To Ada"), file("To Alan")}),
                     folder("Invoices", {file("December")}),
                     file("Notes")},
                    true
                ),
                folder(
                    "Pictures",
                    {file("Aconcagua", "photo"),
                     file("Nahuel Huapi", "photo"),
                     folder("Trips", {file("Ushuaia", "photo"), file("Salta", "photo")})}
                ),
                folder("Music", {file("Songs", "music.note.list"), file("Albums", "music.note.list")}),
                file("Trash", "trash"),
            })
        );
    }
};
} // namespace

std::shared_ptr<ViewController> makeOutlineDemo() {
    return std::make_shared<OutlineDemo>();
}
