//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once
#include "Morphglass/Interactions/LargeContentViewerInteraction/LargeContentViewerInteraction.h"
#include "Morphglass/Animation/SpringState.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Interactions/FlexInteraction/FlexInteraction.h"
#include "Morphglass/Gestures/ContinuousSelectionGestureRecognizer/ContinuousSelectionGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include <algorithm>
#include <array>

namespace morphglass {
namespace detail {
class Subscription;
} // namespace detail

namespace detail::tabBar {
class ContentView;
} // namespace detail::tabBar

namespace detail::glass {
class GlassGroupView;
} // namespace detail::glass
class TabBar;
class LiquidLensView;
class Label;
class Button;

struct TabBarItem {
    std::string identifier;
    std::string title;
    // Template icon and title, laid out in a 94 x 54 point cell by the native host.
    std::shared_ptr<lightmorph::LayerContent> content;
    bool enabled = true;
    // Optional selected-state template content using a different image or title weight.
    std::shared_ptr<lightmorph::LayerContent> selectedContent;
    // No value hides the badge. An empty value shows a disc.
    std::optional<std::string> badgeValue = std::nullopt;
    std::optional<Color> badgeColor = std::nullopt;
    // Of the image in the template, whose upper corner has the badge.
    double imageWidth = 30;
    // The image alone, centered in the same template. The minimized bar shows it.
    std::shared_ptr<lightmorph::LayerContent> minimizedContent = nullptr;
    // Shown with the title while a finger rests on the item, with the text at an accessibility size.
    std::shared_ptr<const Image> largeContentImage = nullptr;
    // Its own, as in the row of titles at the top of a wide window. Without one the items share the bar
    // evenly, and those with one that do not fit turn in pages.
    double width = 0;
    // The last items may stay at the end of the bar while the others turn.
    bool pinned = false;
    // Whether the last one, pinned, is always in a circle of its own beside the others.
    bool apart = false;
};

class TabBarDelegate {
    public:
    virtual ~TabBarDelegate() = default;

    virtual bool shouldSelectItem(TabBar &, size_t) {
        return true;
    }

    virtual void didSelectItem(TabBar &, size_t) {}

    // A tap on the minimized bar.
    virtual void didSelectMinimizedBar(TabBar &) {}
};

class TabBar : public View, public LargeContentViewerInteractionDelegate {
    public:
    TabBar();

    std::optional<LargeContent>
    largeContentAt(LargeContentViewerInteraction &interaction, lightmorph::Point point) override;

    ~TabBar() override;

    void setItems(std::vector<TabBarItem> items);

    // Updates one badge in place, preserving the current selection and any in-flight gesture.
    void setBadgeValue(size_t index, std::optional<std::string> value);

    void setBadgeColor(size_t index, std::optional<Color> color);

    std::vector<TabBarItem> items() const {
        return items_;
    }

    std::optional<size_t> selectedIndex() const {
        return selectedIndex_;
    }

    std::optional<TabBarItem> selectedItem() const;

    void setSelectedIndex(size_t index, bool animated = false);

    void setDelegate(std::shared_ptr<TabBarDelegate> delegate) {
        delegate_ = delegate;
    }

    std::shared_ptr<TabBarDelegate> delegate() const {
        return delegate_.lock();
    }

    void setSelectionChanged(std::function<void(std::shared_ptr<TabBar>, size_t)> callback) {
        selectionChanged_ = std::move(callback);
    }

    bool isTrackingSelection() const {
        return tracking_;
    }

    std::optional<size_t> previewIndex() const;

    lightmorph::Rect selectionRect() const {
        return lensRect_;
    }

    FlexUpdate flexOutput() const;

    // The platter's contact effect is independent of the selection lens's movement effect.
    std::shared_ptr<FlexInteraction> flexInteraction() const {
        return flexInteraction_;
    }

    std::shared_ptr<ContinuousSelectionGestureRecognizer> selectionGestureRecognizer() const {
        return selectionGesture_;
    }

    std::vector<std::shared_ptr<Control>> itemViews() const {
        return buttons_;
    }

    std::shared_ptr<View> itemPlatterView() const;

    // The diameter of a minimized bar.
    static constexpr double minimizedHeight = 48;

    // A minimized bar is a circle at its leading edge with the image of the selected item. A pinned item
    // parts from the others, into a circle of its own at the other edge.
    bool isMinimized() const {
        return minimized_;
    }

    void setMinimized(bool minimized, bool animated = false);

    // From 0, at its full size, to 1. It goes past both while it springs.
    double minimizationProgress() const {
        return minimization_.value();
    }

    // How far something beside a minimized bar is from its place above the whole one, which it leaves
    // sideways before it goes down.
    lightmorph::Point accessoryProgress() const {
        return {accessoryX_.value(), accessoryY_.value()};
    }

    // As wide as the bar is with this room, if its items share it.
    double rowWidth(double available) const;

    // As the bar minimizes the item that stands apart leaves its place to what the controller has there.
    void setPinnedItemReplaced(bool replaced);

    // Where the platter goes as the bar is minimized, or the pinned item.
    lightmorph::Rect minimizedFrame(bool pinned = false) const;

    // A phone's bar with few items is as wide as they are unless it fills its row.
    void setFillsWidth(bool fills);

    // Within the platter before its items, if these have their own widths, and as high as they are.
    void setLeadingView(std::shared_ptr<View> view, double width = 0);

    // Of the items with their own widths, when the bar is narrower than all of them.
    size_t numberOfPages() const {
        return std::max<size_t>(pages_.size(), 1);
    }

    size_t currentPage() const {
        return page_;
    }

    void setCurrentPage(size_t page, bool animated = false);

    void setMinimizationChanged(std::function<void()> callback) {
        minimizationChanged_ = std::move(callback);
    }

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    // The arrows select the tab beside the one that is.
    bool canBecomeFocused() const override {
        return !items_.empty();
    }

    bool handleKeyEvent(const KeyEvent &event) override;

    AccessibilityContainerType accessibilityContainerType() const override {
        return AccessibilityContainerType::TabBar;
    }

    std::vector<AccessibilityElement> accessibilityElements() const override;

    std::optional<FocusEffect> focusEffect() const override;

    void focusDidChange(bool focused) override;

    bool pointInside(lightmorph::Point point) const override;

    // A right-to-left bar places its first item at the right.
    void setSemanticContentAttribute(SemanticContentAttribute attribute) override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    bool advanceAnimations(double timestamp) override;

    void safeAreaInsetsDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    void ensureSubviews();

    void bindGesture();

    void handleSelection(ContinuousSelectionGestureRecognizer &recognizer);

    bool acceptsTouch(const Touch &touch) const;

    void cancelSelection(bool animated);

    void requestLensRelease();

    void resetMotion();

    // Resolves the platter's regular glass for its size, color scheme and display scale.
    void updatePlatterGlass();

    void updateMaterial();

    void synchronizeSelection();

    // As a touch does.
    void chooseItem(size_t index);

    std::optional<size_t> pinnedIndex() const;

    bool hasItemApart() const {
        return !items_.empty() && items_.back().apart;
    }

    // Those that share the platter.
    size_t rowCount() const {
        return items_.size() - (hasItemApart() ? 1 : 0);
    }

    // Where the lens rests. An item apart has none, and leaves it to the one before.
    std::optional<size_t> lensIndex() const {
        return selectedIndex_ && items_[*selectedIndex_].apart ? remainingIndex_ : selectedIndex_;
    }

    double lensPosition() const {
        return lensIndex() ? itemCenter(*lensIndex()) : 0;
    }

    // The platter and the item apart.
    lightmorph::Rect rowFrame() const;

    // Whether the pinned item has a platter of its own, or is on its way to it.
    bool showsPinnedPlatter() const;

    bool touchesPinnedItem(lightmorph::Point point) const;

    void layoutPinnedPlatter();

    // Whether a phone's bar is as wide as it can be.
    bool fillsRow() const {
        return traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone &&
               (fillsWidth_ || items_.size() > 3);
    }

    // Where the image that remains of a minimized bar ends: the platter keeps its leading edge.
    lightmorph::Point circleCenter() const;

    // What is left of the row's size as the bar is minimized.
    double rowScale() const;

    // A position of the whole bar in the platter, which has the row at its leading edge.
    double rowPosition(double position) const;

    void updateBadge(size_t index);

    void synchronizeLensContent();

    double itemCenter(size_t index) const;

    double itemWidth(size_t index) const;

    // The selection's as it passes from one item to another.
    double itemWidthAt(double position) const;

    bool hasItemWidths() const;

    // Of the items with their own widths together, without the margins around them.
    double itemWidths() const;

    double pinnedWidth() const;

    // What the leading view takes of the platter.
    double leadingWidth() const {
        return hasItemWidths() ? leadingWidth_ : 0;
    }

    // The item platter's frame in the bar without its Flex transform. Item centers, the lens and
    // the selection target are positioned in these layout coordinates.
    lightmorph::Rect platterFrame() const;

    // The platter's frame at its full size.
    lightmorph::Rect expandedPlatterFrame() const;

    // A location in the item platter's coordinates, which undo its Flex transform, in the bar's
    // layout coordinates. Touches are read there, so the lens follows the contact on the
    // transformed platter.
    lightmorph::Point layoutLocation(lightmorph::Point platterLocation) const;

    std::optional<size_t> itemAtPosition(double x) const;

    // Whole items beside each other, from `start` in the row of all of them.
    struct Page {
        double start = 0;
        double width = 0;
    };

    // What is seen of the row, between two pages while they turn.
    struct Turn {
        double width = 0;
        // How much there is of the button for the previous page and of that for the next, from 0 to 1.
        double previous = 0;
        double next = 0;
    };

    bool isPaged() const {
        return !pages_.empty();
    }

    void updatePages();

    Turn turn() const;

    // Of an item in the row of all of them.
    double itemStart(size_t index) const;

    // Those of the page and the pinned ones begin after this in the platter, from its leading edge.
    double itemsInset() const;

    double itemInset() const;

    double titleRowHeight() const;

    // From 1, whole in the page, to 0, more than half out of it.
    double itemPresence(size_t index) const;

    size_t pageOfItem(size_t index) const;

    void turnToPage(size_t page, const Spring &spring, std::optional<double> velocity = std::nullopt);

    void pagesDidMove();

    void handlePaging(PanGestureRecognizer &pan);

    void layoutPageButtons();

    std::shared_ptr<View> itemPlatterView_;
    std::vector<TabBarItem> items_;
    std::vector<std::shared_ptr<Control>> buttons_;
    std::vector<std::shared_ptr<Label>> badges_;
    std::shared_ptr<View> leadingView_;
    double leadingWidth_ = 0;
    std::shared_ptr<detail::glass::GlassGroupView> glassGroupView_;
    std::unique_ptr<detail::Subscription> glassTintSubscription_;
    std::shared_ptr<detail::tabBar::ContentView> contentView_;
    std::shared_ptr<LiquidLensView> selectionLensView_;
    std::shared_ptr<FlexInteraction> flexInteraction_;
    // Those of the pinned item, while the bar is not whole.
    std::shared_ptr<View> pinnedPlatterView_;
    std::shared_ptr<detail::tabBar::ContentView> pinnedContentView_;
    bool pinnedItemReplaced_ = false;
    // The last one selected that is not pinned: a minimized bar has its image.
    std::optional<size_t> remainingIndex_;
    std::shared_ptr<ContinuousSelectionGestureRecognizer> selectionGesture_;
    std::shared_ptr<GestureRecognizerDelegate> gestureDelegate_;
    std::vector<Page> pages_;
    size_t page_ = 0;
    SpringState pageOffset_{0.0, Spring::fromResponse(0.25, 1)};
    std::optional<double> pagingTime_;
    double pagingOrigin_ = 0;
    // To the previous page and to the next.
    std::array<std::shared_ptr<Button>, 2> pageButtons_;
    std::shared_ptr<PanGestureRecognizer> pagingGesture_;
    std::shared_ptr<GestureRecognizerDelegate> pagingDelegate_;
    std::weak_ptr<TabBarDelegate> delegate_;
    std::function<void(std::shared_ptr<TabBar>, size_t)> selectionChanged_;
    std::optional<size_t> selectedIndex_;
    std::optional<size_t> highlightedIndex_;
    std::optional<double> animationTime_;
    uint64_t itemsRevision_ = 0;
    lightmorph::Rect layoutBounds_;
    SpringState position_{0.0, Spring::fromResponse(0.4, 0.85)};
    SpringState minimization_{0.0, Spring::fromResponse(0.29, 0.8)};
    SpringState accessoryX_{0.0, Spring::fromResponse(0.36, 0.72)};
    SpringState accessoryY_{0.0, Spring::fromResponse(0.42, 0.76)};
    // Of the one that starts later.
    double accessoryDelay_ = 0;
    bool fillsWidth_ = false;
    std::function<void()> minimizationChanged_;
    std::optional<double> minimizationTime_;
    bool minimized_ = false;
    double selectionInitialX_ = 0;
    double selectionAnchor_ = 0.5;
    bool shouldReselect_ = false;
    bool tracking_ = false;
    bool releaseLensWhenNearTarget_ = false;
    bool configured_ = false;
    lightmorph::Rect lensRect_;
};
} // namespace morphglass
