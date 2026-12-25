//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "UiUi/Views/SearchBar/SearchBar.h"

using namespace uiui;
using namespace uiui::testing;

namespace {
struct Delegate : SearchBarDelegate {
    int changes = 0, searches = 0, cancels = 0, starts = 0, ends = 0;
    size_t scope = 0;

    void searchBarTextDidBeginEditing(SearchBar &) override {
        ++starts;
    }

    void searchBarTextDidEndEditing(SearchBar &) override {
        ++ends;
    }

    void searchBarTextDidChange(SearchBar &, const std::string &) override {
        ++changes;
    }

    void searchBarSearchButtonClicked(SearchBar &) override {
        ++searches;
    }

    void searchBarCancelButtonClicked(SearchBar &bar) override {
        ++cancels;
        bar.setText({});
        bar.searchTextField()->resignFirstResponder();
    }

    void searchBarSelectedScopeButtonIndexDidChange(SearchBar &, size_t index) override {
        scope = index;
    }
};
} // namespace

int main() {
    ComponentScene f;
    auto bar = std::make_shared<SearchBar>();
    const auto delegate = std::make_shared<Delegate>();
    bar->setDelegate(delegate);
    bar->setFrame({10, 30, 360, 84});
    bar->setPlaceholder("Find notes");
    bar->setScopeButtonTitles({"Everything", "Titles", "Body"});
    bar->setShowsScopeBar(true);
    bar->setShowsCancelButton(true);
    bar->setText("a");
    f.root->view()->addSubview(bar);
    f.advance();
    require(bar->placeholder() == "Find notes" && bar->sizeThatFits({360, 300}).height == 84, "scope sizing");
    f.tap({27, 52});
    require(
        f.scene->textInput() == bar->searchTextField() && delegate->starts == 1,
        "icon focuses the search field"
    );
    bar->searchTextField()->insertText("b");
    f.key(Key::Return);
    require(delegate->searches == 1 && delegate->changes == 1, "Return and user edits");
    f.tap({300, 94});
    f.advance(0.5);
    require(delegate->scope == 2 && bar->selectedScopeButtonIndex() == 2, "tap a scope");
    bar->setScopeButtonTitles({"All", "Titles"});
    require(bar->selectedScopeButtonIndex() == 1, "clamp after reducing scopes");
    f.tap({340, 52});
    require(delegate->cancels == 1 && bar->text().empty() && delegate->ends == 1, "delegate handles cancel");
    bar->setShowsScopeBar(false);
    bar->setShowsCancelButton(false);
    require(bar->sizeThatFits({360, 300}).height == 44, "compact size");
    bar->setDelegate(nullptr);
    f.advance();
    f.tap({26, 52});
    f.key(Key::Return);
    require(delegate->searches == 1, "detached delegate");
    return 0;
}
