//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include <array>

namespace morphglass {
class SearchBar;
class SegmentedControl;
class VisualEffectView;
class SearchController;

// What is behind the field of a bar that is not in another one. On a desktop there is nothing in any style.
enum class SearchBarStyle {
    // A bar of the system background, with a line at each end.
    Default,
    Prominent,
    // Nothing.
    Minimal
};

class SearchBarDelegate {
    public:
    virtual ~SearchBarDelegate() = default;

    virtual void searchBarTextDidBeginEditing(SearchBar &) {}

    virtual void searchBarTextDidEndEditing(SearchBar &) {}

    virtual void searchBarTextDidChange(SearchBar &, const std::string &) {}

    virtual void searchBarSearchButtonClicked(SearchBar &) {}

    virtual void searchBarCancelButtonClicked(SearchBar &) {}

    virtual void searchBarBookmarkButtonClicked(SearchBar &) {}

    virtual void searchBarSelectedScopeButtonIndexDidChange(SearchBar &, size_t) {}
};

// The delegate performs the search and decides what Cancel does with the query.
class SearchBar : public View {
    public:
    SearchBar();

    void setDelegate(const std::shared_ptr<SearchBarDelegate> &delegate) {
        delegate_ = delegate;
    }

    std::shared_ptr<SearchBarDelegate> delegate() const {
        return delegate_.lock();
    }

    const std::shared_ptr<SearchTextField> &searchTextField() const {
        return field_;
    }

    std::string text() const {
        return field_->text();
    }

    void setText(std::string_view text) {
        field_->setText(text);
    }

    const std::string &placeholder() const {
        return field_->placeholder();
    }

    void setPlaceholder(std::string placeholder) {
        field_->setPlaceholder(std::move(placeholder));
    }

    SearchBarStyle searchBarStyle() const {
        return style_;
    }

    void setSearchBarStyle(SearchBarStyle style);

    // It is enabled while the text is edited. A tablet does not show it.
    bool showsCancelButton() const;
    void setShowsCancelButton(bool shows, bool animated = false);

    // A book in the field, which gives way to the clear button.
    bool showsBookmarkButton() const {
        return field_->rightView() != nullptr;
    }

    void setShowsBookmarkButton(bool shows);

    bool showsScopeBar() const {
        return showsScopeBar_;
    }

    void setShowsScopeBar(bool shows);

    const std::vector<std::string> &scopeButtonTitles() const {
        return titles_;
    }

    void setScopeButtonTitles(std::vector<std::string> titles);
    size_t selectedScopeButtonIndex() const;
    void setSelectedScopeButtonIndex(size_t index, bool animated = false);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;
    bool pointInside(lightmorph::Point point) const override;

    protected:
    void layoutSubviews() override;
    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    friend class SearchController;
    friend class NavigationController;
    friend class TabBarController;
    void installActions();

    // On a television: the field without glass, its letters and the scopes, one under the other.
    void layoutForTelevision(lightmorph::Size size);

    // For a bar in another one, which has the margins: the field fills it, and it can always be left.
    void embed();

    // Whether it floats over the content, where its way out materializes.
    void setFloating(bool floating);

    // Whether it is only as wide as it is high, as a button that opens it.
    void setCollapsed(bool collapsed);

    void open();

    // The row that a bar in another one has for its scopes, in this bar and out of its bounds, and how far
    // above it they come from.
    void setScopeRow(const lightmorph::Rect &row, double rise);

    bool hasScopes() const {
        return showsScopeBar_ && !titles_.empty();
    }

    // Shows or takes away the scopes; the room for them is up to what this bar is in.
    void displayScopes(bool shows, bool animated);

    double scopeRoom() const;

    void updateCancelButton();

    bool displaysCancelButton() const;

    void displayCancelButton(bool animated);

    std::weak_ptr<SearchBarDelegate> delegate_;
    std::shared_ptr<SearchTextField> field_;
    std::shared_ptr<GestureRecognizer> opening_;
    std::shared_ptr<View> barBackground_;
    std::shared_ptr<View> keyboard_;
    std::array<std::shared_ptr<View>, 2> lines_;
    std::shared_ptr<VisualEffectView> background_;
    std::shared_ptr<Button> cancel_;
    std::shared_ptr<VisualEffectView> scopeGlass_;
    std::shared_ptr<SegmentedControl> scope_;
    std::vector<std::string> titles_;
    SearchBarStyle style_ = SearchBarStyle::Default;
    bool showsCancelButton_ = false;
    bool cancelDisplayed_ = false;
    bool showsScopeBar_ = false;
    bool scopesLeave_ = false;
    lightmorph::Rect scopeRow_{};
    double scopeRise_ = 0;
    bool embedded_ = false;
    // Of the field in a bar with others of another height. Less than it is a part of it that hides.
    std::optional<double> wholeHeight_;
    bool floating_ = false;
};
} // namespace morphglass
