//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Controllers/FontPickerViewController/FontPickerViewController.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Receiver final : FontPickerViewControllerDelegate {
    int picked = 0;
    int cancelled = 0;

    void fontPickerViewControllerDidPickFont(FontPickerViewController &) override {
        ++picked;
    }

    void fontPickerViewControllerDidCancel(FontPickerViewController &) override {
        ++cancelled;
    }
};

template <typename T> std::shared_ptr<T> find(const std::shared_ptr<View> &view) {
    if (const auto found = std::dynamic_pointer_cast<T>(view)) {
        return found;
    }
    for (const auto &child : view->subviews()) {
        if (const auto found = find<T>(child)) {
            return found;
        }
    }
    return nullptr;
}

void choosesAFamily(const std::string &family) {
    ComponentScene f;
    const auto receiver = std::make_shared<Receiver>();
    const auto picker = std::make_shared<FontPickerViewController>();
    picker->setDelegate(receiver);
    f.root->present(picker, false);
    f.advance(0.5);
    const auto list = find<OutlineView>(picker->view());
    size_t rows = 0;
    for (size_t section = 0; list && section < list->numberOfSections(); ++section) {
        rows += list->numberOfItemsInSection(section);
    }
    require(rows == Font::familyNames().size(), "It lists every family");
    require(!list->node({0}).header.empty(), "Under their first letters");
    require(list->node({0}).font->familyName() == Font::familyNames().front(), "Each in its own font");
    const auto bar = find<SearchBar>(picker->view());
    require(bar != nullptr, "It can be searched");
    bar->searchTextField()->becomeFirstResponder();
    bar->searchTextField()->insertText(family);
    f.advance(1);
    const size_t found = list->numberOfItemsInSection(0);
    require(found >= 1 && list->node({0}).title.find(family) != std::string::npos, "By the name");
    require(!list->node({0}).isChecked, "None is chosen yet");
    f.tap(f.centerOf(list->cellForNode({0})));
    f.advance(0.5);
    require(receiver->picked == 1 && picker->selectedFont(), "A tap chooses it");
    require(picker->selectedFont()->familyName() == list->node({0}).title, "The one touched");
    require(list->node({0}).isChecked, "Which is marked");
    require(picker->presentingViewController() != nullptr, "The app dismisses it");
    picker->dismiss();
    f.advance(1);
    require(receiver->cancelled == 0, "It was not cancelled");
}

void choosesAFace(const std::string &family) {
    ComponentScene f;
    const auto receiver = std::make_shared<Receiver>();
    const auto picker = std::make_shared<FontPickerViewController>(FontPickerConfiguration{
        .includeFaces = true,
        .displayUsingSystemFont = true,
        .filter = [&](const std::string &name) { return name == family; },
    });
    picker->setDelegate(receiver);
    f.root->present(picker, false);
    f.advance(0.5);
    const auto list = find<OutlineView>(picker->view());
    require(list->numberOfItemsInSection(0) == 1 && !list->node({0}).font, "One family, in the system font");
    const auto faces = Font::faces(family);
    f.tap(f.centerOf(list->cellForNode({0})));
    f.advance(1);
    require(receiver->picked == 0 && list->node({0}).children.size() == faces.size(), "It opens its faces");
    const size_t last = faces.size() - 1;
    f.tap(f.centerOf(list->cellForNode({0, last})));
    f.advance(0.5);
    const auto &font = picker->selectedFont();
    require(receiver->picked == 1 && font && font->familyName() == family, "A face of the family");
    require(
        font->weight() == faces[last].weight && font->isItalic() == faces[last].italic, "The one touched"
    );
    require(list->node({0}).isExpanded && list->node({0, last}).isChecked, "Which is marked where it was");
    require(!list->node({0}).isChecked && !list->node({0, 0}).isChecked, "And only it");
}

void cancels() {
    ComponentScene f;
    const auto receiver = std::make_shared<Receiver>();
    const auto picker = std::make_shared<FontPickerViewController>();
    picker->setDelegate(receiver);
    const auto last = Font::familyNames().back();
    picker->setSelectedFont(Font::ofFamily(last, 40));
    require(picker->selectedFont()->pointSize() == Font::labelFontSize, "A size is not part of the choice");
    f.root->present(picker, false);
    f.advance(0.5);
    const auto list = find<OutlineView>(picker->view());
    require(
        list->cellForNode({Font::familyNames().size() - 1}) != nullptr, "It opens where the chosen one is"
    );
    const auto bar = find<NavigationBar>(picker->view());
    require(near(bar->center().y - bar->bounds().size.height / 2, 16), "A sheet's bar is away from its top");
    require(
        list->traitCollection().userInterfaceLevel == UserInterfaceLevel::Elevated,
        "A sheet has the colors of what is under it"
    );
    picker->dismiss();
    f.advance(1);
    require(receiver->cancelled == 1 && receiver->picked == 0, "It was dismissed without choosing");
}
} // namespace

int main() {
    try {
        // A family with several faces; a platform without families has nothing to choose.
        for (const auto &family : Font::familyNames()) {
            if (Font::faces(family).size() > 1) {
                choosesAFamily(family);
                choosesAFace(family);
                cancels();
                break;
            }
        }
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
