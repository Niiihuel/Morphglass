//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Menus/DeferredMenuElement/DeferredMenuElement.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Text/Font/Font.h"
#include <array>
#include <functional>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace morphglass::detail::contextMenu {
namespace metrics {
inline constexpr double maximumMenuHeight = 520;
inline constexpr double separatorHeight = 1;
inline constexpr double minIntraItemSpacing = 4;
// Between a title and its keyboard shortcut.
inline constexpr double shortcutSpacing = 16;
inline constexpr double maximumImageWidth = 36;
// menuGutterWidth, set only by the base metrics.
inline constexpr double menuGutterWidth = 12;
inline constexpr double smallRowHeight = 52;
inline constexpr double mediumItemCornerRadius = 24;
inline constexpr double paletteItemHighlightInset = 8;
inline constexpr double paletteItemCornerRadius = 8;
// The chevrons of the Mac's lists that do not fit, of which macOS 27's are 9 points wide in a band of 12, for
// a title of 13: the symbol's size and the band's height, in titles, and how long the pointer waits over one
// for each row.
inline constexpr double chevronPointSize = 0.62;
inline constexpr double chevronHeight = 12.0 / 13;
inline constexpr double chevronStep = 0.08;
// A one-line title shrinks to 90% before it truncates, and a submenu's title before it takes more lines than
// its row.
inline constexpr double titleMinimumScaleFactor = 0.9;
} // namespace metrics

// How a television marks a row: a plate over it, with a copy of its content in the light appearance.
struct RowPlate {
    Color fill;
    double cornerRadius = 0;
    // How much it is larger than the row on each side; its content grows along.
    double growth = 0;
};

// What differs between devices. These are the phone's.
struct Metrics {
    FontTextStyle title = FontTextStyle::Body;
    FontTextStyle mediumTitle = FontTextStyle::Caption1;
    // The menu is this wide whatever its titles, except at accessibility sizes and with keyboard shortcuts.
    double defaultMenuWidth = 250;
    double maximumMenuWidth = 360;
    // As wide as its titles need.
    bool fitsTitles = false;
    // What every title leaves at its end in a menu with a submenu, if it is more than the title's own.
    double submenuTrailing = 0;
    double cornerRadius = 32;
    // Above the first row and under the last, and on each side of a separator.
    double edgeInset = 10;
    double sectionInset = 10;
    double separatorInset = 24;
    // menuItemInternalPadding {0, 28, 0, 28}: the cells' unscaled leading and trailing padding.
    double menuItemInternalPadding = 28;
    // The selection (checkmark) column a menu with a selected element adds to its leading margin.
    double leadingIndentationWidth = 15;
    double leadingDecorationViewOffset = 6;
    // The leading image column: its box, the offset of its centre and the gap to the text.
    double dynamicImageBoxWidth = 40;
    double leadingImageOffset = -8;
    double trailingDecorationViewOffset = 11;
    // MenuTitlePadding {20, 24, 8, 24} and headerPadding {12, 24, 16, 24}: the menu title's and a section
    // title's top and bottom margins; their leading margins follow the rows'
    // (alignMenuHeaderAndItemContents).
    double menuTitleTop = 20;
    double menuTitleBottom = 8;
    double headerTop = 12;
    double headerBottom = 16;
    double itemTopToFirstBaseline = 27;
    double itemBaselineToBaseline = 19;
    double itemLastBaselineToBottom = 15;
    double itemLastBaselineToBottomWithSubtitle = 14;
    // Default height of a menu row without a title or subtitle.
    double emptyRowHeight = 44;
    // The icon centred (41 + 15) / 2 points down, the caption's first baseline 41 + 15 points down and 21
    // points below its last; captions keep 2 points from the item's sides.
    double mediumItemTopToFirstBaseline = 41;
    double mediumItemBaselineToBaseline = 15;
    double mediumItemLastBaselineToBottom = 21;
    double mediumItemMinimumHorizontalMargin = 2;
    double groupHorizontalInset = 8;
    double highlightInset = 10;
    double largeItemCornerRadius = 22;
    std::optional<RowPlate> plate;
};

const Metrics &metricsFor(const TraitCollection &traits);

// Where a large row draws its text, its leading image and its selection indicator, for a submenu's
// title that expands from it.
struct RowLeading {
    double textLeading = 0;
    std::optional<double> imageCenterX;
    double selectionCenterX = 0;
};

// One level of a displayed menu: header, sections and rows, without the glass behind it.
//
// On the Mac a list that does not fit goes by whole rows, and a chevron takes the place of those beyond each
// end.
class ListView final : public View, public ScrollViewDelegate {
    public:
    // A submenu shows its title as an expanded header with a downward chevron.
    ListView(std::shared_ptr<Menu> menu, bool submenu, bool rightToLeft);

    ~ListView() override;

    const std::shared_ptr<Menu> &menu() const {
        return menu_;
    }

    void setMenu(std::shared_ptr<Menu> menu);

    // Lists the elements from the bottom, below the title.
    void setReversed(bool reversed);

    // The list laid out at the menu's width: that width and the rows' height, up to the maximum menu
    // height.
    lightmorph::Size preferredSize(double width) const;

    // What the titles that decide the width take in one line: those with a keyboard shortcut, or all.
    double widthForTitles() const;

    // Whether the rows reserve the selection column: an element on display is selected.
    bool reservesSelectionColumn() const {
        return reservesSelection_;
    }

    // The centre of a row's selection indicator from the list's leading edge, and of the child
    // indicator from its trailing edge, for the list's traits.
    double selectionIndicatorCenterX() const;

    double childIndicatorCenterFromTrailing() const;

    // Where an element's large row draws its text and its leading image, from the leading edge.
    std::optional<RowLeading> rowLeading(const MenuElement &element) const;

    // The parent row a submenu's title expands from (its row-style copy draws it there).
    void setExpansionSource(const RowLeading &leading);

    // The highlightable element at a point in the receiver, or null.
    std::shared_ptr<MenuElement> elementAtPoint(lightmorph::Point point) const;

    // The row of an element in the receiver's coordinates.
    std::optional<lightmorph::Rect> rectForElement(const MenuElement &element) const;

    std::shared_ptr<MenuElement> highlightedElement() const {
        return highlighted_.lock();
    }

    void setHighlightedElement(const std::shared_ptr<MenuElement> &element);

    // Removes the highlight at once, without its fade.
    void clearHighlightImmediately();

    // The height it takes of the one there is: on the Mac, what whole rows and a chevron fill.
    double heightThatFits(lightmorph::Size available) const;

    // Whether the rows are taller than the list and scroll.
    bool scrollsContent() const {
        return scrollView_ != nullptr;
    }

    // Shows the scroll indicator briefly when the rows scroll.
    void flashScrollIndicators() {
        if (scrollView_) {
            scrollView_->flashScrollIndicators();
        }
    }

    // Those on display, in order.
    std::vector<std::shared_ptr<MenuElement>> elements() const;

    // The highlightable elements in display order, for keyboard navigation.
    std::vector<std::shared_ptr<MenuElement>> highlightableElements() const;

    // Scrolls the least distance that shows an element's row.
    void scrollToElement(const MenuElement &element);

    // Goes on by itself, row by row, while a pointer is at this point: over one of the chevrons. Without a
    // point it stops.
    void scrollFromChevron(std::optional<lightmorph::Point> point);

    void scrollViewDidScroll(ScrollView &scrollView) override;

    // The submenu header row, which navigates back when selected.
    bool isHeaderPoint(lightmorph::Point point) const;

    // Content alpha multiplier while a submenu covers this list. A covered parent list disables its scroll
    // view's pan; the menu view fades its content.
    void setEmphasized(bool emphasized);

    void setContentAlpha(double alpha);

    // A submenu's title expansion from the parent's row (0) to the title (1). The other rows fade
    // with it only while collapsing.
    void setTitleExpansion(double progress, bool collapsing);

    void setConcealedElement(const std::shared_ptr<MenuElement> &element);

    const std::shared_ptr<MenuElement> &concealedElement() const {
        return concealed_;
    }

    // Rebuilds rows after element state or deferred fulfillment changes.
    void reloadData();

    // Called when a deferred element of this list fulfills.
    void setDeferredElementHandler(std::function<void()> handler) {
        deferredHandler_ = std::move(handler);
    }

    protected:
    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    private:
    // Row geometry for the list's traits: the title font's scaled metrics, rounded to pixels.
    struct Layout;

    const Metrics &metrics() const {
        return metricsFor(traitCollection());
    }

    const Layout &layout() const;

    struct RowParts {
        std::shared_ptr<View> title;
        lightmorph::Rect titleFrame;
        std::shared_ptr<View> chevron;
    };

    struct Row;
    void buildRows();

    void requestDeferredElements();

    void ensureViews();

    void measureRows(double width) const;

    // The space a large row keeps after its text.
    double trailingInset(const Row &row) const;

    // Where a row draws its text and its leading image.
    RowLeading leadingForRow(const Row &row) const;

    // Where a submenu's title row draws its text and its image.
    RowLeading titleLeading() const;

    // The highlight and selection background shape of a grouped item in row coordinates.
    std::pair<lightmorph::Rect, double> groupItemHighlightShape(const Row &row, size_t index) const;

    std::shared_ptr<View> makeRowView(
        const Row &row, double width, bool rowStyle = false, RowParts *parts = nullptr, bool onPlate = false
    ) const;

    // Puts the plate on a row, or on none.
    void movePlate(const Row *row, bool animated);

    void applyTitleExpansion();

    bool goesByRows() const;

    // What a chevron takes from the list's edge.
    double chevronHeight() const;

    // Where a list that goes by rows can stop, from the top to the end.
    std::vector<double> stops() const;

    // How far the rows on display are from the top.
    double shownOffset() const;

    // From where to where the rows are seen at an offset, in their own coordinates.
    std::pair<double, double> shownRows(double offset) const;

    void updateShownRows();

    std::shared_ptr<View> makeScrollChevron(bool up) const;

    double mirroredX(double x, double width, double containerWidth) const {
        return rightToLeft_ ? containerWidth - x - width : x;
    }

    std::shared_ptr<Menu> menu_;
    bool submenu_ = false;
    bool reversed_ = false;
    bool rightToLeft_ = false;
    mutable std::vector<std::unique_ptr<Row>> rows_;
    std::shared_ptr<ScrollView> scrollView_;
    std::shared_ptr<View> contentView_;
    std::shared_ptr<View> selectionView_;
    std::shared_ptr<View> plate_;
    const Row *platedRow_ = nullptr;
    // Up and down.
    std::array<std::shared_ptr<View>, 2> chevrons_;
    // Towards which end it goes on by itself, and since when it rests.
    int scrollDirection_ = 0;
    double steppedAt_ = -1;
    std::weak_ptr<MenuElement> highlighted_;
    std::function<void()> deferredHandler_;
    mutable double contentHeight_ = 0;
    mutable double measuredWidth_ = -1;
    double builtWidth_ = -1;
    double titleExpansion_ = 1;
    bool titleCollapsing_ = false;
    std::shared_ptr<MenuElement> concealed_;
    bool reservesSelection_ = false;
    // A row opens a submenu, so the trailing margins keep the disclosure gutter.
    bool hasSubmenus_ = false;
    std::optional<RowLeading> expansionSource_;
    mutable std::unique_ptr<Layout> layout_;
    // The uncached deferred elements this list requested; their elements are current.
    std::set<const DeferredMenuElement *> requestedElements_;
    bool requestsPending_ = false;
};
} // namespace morphglass::detail::contextMenu
