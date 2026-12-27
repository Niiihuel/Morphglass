//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <functional>
#include <limits>
#include <memory>

namespace morphglass {
class Control;
class SearchBar;
class SearchController;

class SearchResultsUpdating {
    public:
    virtual ~SearchResultsUpdating() = default;

    // The text, the tokens or the scope changed, or the search began or ended.
    virtual void updateSearchResults(SearchController &searchController) = 0;
};

class SearchControllerDelegate {
    public:
    virtual ~SearchControllerDelegate() = default;

    virtual void willPresentSearchController(SearchController &) {}

    virtual void didPresentSearchController(SearchController &) {}

    virtual void willDismissSearchController(SearchController &) {}

    virtual void didDismissSearchController(SearchController &) {}
};

// When the scopes of a search show, if its bar has any.
enum class SearchScopeActivation {
    // On a Mac as the search begins, elsewhere with its first text. They stay until it ends.
    Automatic,
    // Only SearchBar::setShowsScopeBar shows them.
    Manual,
    OnTextEntry,
    OnSearchActivation
};

// A search of a screen's content. Its bar goes below the title of the navigation item it is set to; while the
// search is active the title leaves its place to the bar, and the results cover the content.
class SearchController : public ViewController {
    public:
    // Without a results controller the content itself shows the results.
    static std::shared_ptr<SearchController>
    create(std::shared_ptr<ViewController> searchResultsController = nullptr);

    ~SearchController() override;

    const std::shared_ptr<SearchBar> &searchBar() const {
        return bar_;
    }

    const std::shared_ptr<ViewController> &searchResultsController() const {
        return results_;
    }

    void setSearchResultsUpdater(const std::shared_ptr<SearchResultsUpdating> &updater) {
        updater_ = updater;
    }

    void setDelegate(const std::shared_ptr<SearchControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    bool isActive() const {
        return active_;
    }

    // The search also becomes active when its field begins editing.
    void setActive(bool active, bool animated = true);

    bool hidesNavigationBarDuringPresentation() const {
        return hidesNavigationBar_;
    }

    void setHidesNavigationBarDuringPresentation(bool hides) {
        hidesNavigationBar_ = hides;
    }

    // Dims the content while there are no results to show. Touching it ends the search.
    bool obscuresBackgroundDuringPresentation() const {
        return obscuresBackground_;
    }

    void setObscuresBackgroundDuringPresentation(bool obscures);

    // The results show while the field has text, or always while the search is active.
    bool showsSearchResultsController() const {
        return showsResults_;
    }

    void setShowsSearchResultsController(bool shows);

    SearchScopeActivation scopeActivation() const {
        return scopeActivation_;
    }

    void setScopeActivation(SearchScopeActivation activation);

    protected:
    void loadView() override;

    void viewWillLayoutSubviews() override;

    private:
    friend class NavigationController;
    friend class TabBarController;
    class Dimming;

    void install(std::shared_ptr<ViewController> results);

    void contentDidChange(bool animated);

    void updateContent();

    bool hasQuery() const;

    void updateScopes(bool animated);

    std::shared_ptr<SearchBar> bar_;
    std::shared_ptr<ViewController> results_;
    std::shared_ptr<Control> dimming_;
    std::weak_ptr<SearchResultsUpdating> updater_;
    std::weak_ptr<SearchControllerDelegate> delegate_;
    // The navigation controller's: lays the bar and the content out for the current state.
    std::function<void()> layout_;
    bool active_ = false;
    bool changing_ = false;
    bool hidesNavigationBar_ = true;
    bool obscuresBackground_ = false;
    bool showsResults_ = false;
    SearchScopeActivation scopeActivation_ = SearchScopeActivation::Automatic;
    // How much of its room below the title the content that scrolled has: at first all, as Apple's.
    double hiddenRoom_ = std::numeric_limits<double>::infinity();
    // Its field is in the navigation bar, where nothing but its end and Escape leave it.
    bool joinsBar_ = false;
};
} // namespace morphglass
