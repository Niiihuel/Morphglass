//
//  Created by ktiays on 2026/9/20.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Morphglass/Views/TabBar/TabBar.h"
#include "Source/Views/Control/Internal/ArrowStep.h"
#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Animation/Internal/RectInterpolation.h"
#include "Source/Application/Internal/GlobalState.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Source/Views/TabBar/Internal/ContentView.h"
#include "Source/Views/ScrollView/Internal/ScrollPhysics.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/LiquidLens/LiquidLensView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Application/Window.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <unordered_set>

namespace morphglass {
namespace {
constexpr double badgeHeight = 55.0 / 3;
// Below the top of the item, and over the image's trailing edge.
constexpr double badgeTop = 2;
constexpr double badgeOverlap = 5;
// On an item with its own width the badge goes past its corner.
constexpr double badgeTrailingOutset = 3;
constexpr double platterHeight = 62;
// Between the platter and an item apart, whose circle is as high.
constexpr double apartSpacing = 8;
constexpr double itemsEdge = 4;
constexpr double titlesHeight = 44;
constexpr double pageButtonWidth = 26.5;
// The chevron is as much nearer to the items.
constexpr double pageButtonInset = 8;

// A touch may be a little out of it.
bool touches(const lightmorph::Rect &rect, const lightmorph::Point &point) {
    return point.x >= rect.origin.x - 8 && point.y >= rect.origin.y - 8 &&
           point.x <= rect.origin.x + rect.size.width + 8 && point.y <= rect.origin.y + rect.size.height + 8;
}

class SelectionDelegate : public GestureRecognizerDelegate {
    public:
    std::function<bool(const Touch &)> accepts_;
    bool simultaneous_ = false;

    bool shouldReceiveTouch(const GestureRecognizer &, const Touch &touch) override {
        return accepts_ && accepts_(touch);
    }

    bool shouldRecognizeSimultaneously(const GestureRecognizer &, const GestureRecognizer &) override {
        return simultaneous_;
    }
};
} // namespace

TabBar::TabBar() {
    layer()->setName("TabBar");
}

TabBar::~TabBar() {
    if (selectionGesture_) {
        if (auto owner = selectionGesture_->view()) {
            owner->removeGestureRecognizer(selectionGesture_);
        }
    }
}

void TabBar::ensureSubviews() {
    if (glassGroupView_) {
        return;
    }
    glassGroupView_ = std::make_shared<detail::glass::GlassGroupView>();
    glassGroupView_->layer()->setName("TabBarGlassGroup");
    // Configure tab bar glass smoothness.
    glassGroupView_->setSmoothness(6);
    addSubview(glassGroupView_);
    itemPlatterView_ = std::make_shared<View>();
    itemPlatterView_->layer()->setName("TabBarItemPlatterView");
    addSubview(itemPlatterView_);
    glassGroupView_->addTrackedElement(itemPlatterView_);
    contentView_ = std::make_shared<detail::tabBar::ContentView>();
    selectionLensView_ = std::make_shared<LiquidLensView>(LiquidLensStyle::Large);
    selectionLensView_->setHidden(true);
    selectionLensView_->setLiftedContent(contentView_->selectedContent());
    selectionLensView_->setContentCutoutContainer(contentView_->contentCutoutContainer());
    itemPlatterView_->addSubview(contentView_);
    itemPlatterView_->addSubview(selectionLensView_);
    flexInteraction_ = std::make_shared<FlexInteraction>();
    // Native automatic variant: 274 x 62 pt resolves liftScalePoints to 14.137931.
    flexInteraction_->setPreferredVariant(FlexVariant::Automatic);
    flexInteraction_->setPreferredActivationMode(FlexActivationMode::OnContact);
    itemPlatterView_->addInteraction(flexInteraction_);
    pinnedPlatterView_ = std::make_shared<View>();
    pinnedPlatterView_->layer()->setName("TabBarPinnedPlatterView");
    pinnedPlatterView_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    pinnedPlatterView_->setHidden(true);
    addSubview(pinnedPlatterView_);
    pinnedContentView_ = std::make_shared<detail::tabBar::ContentView>();
    pinnedPlatterView_->addSubview(pinnedContentView_);
    const auto pinnedFlex = std::make_shared<FlexInteraction>();
    pinnedFlex->setPreferredVariant(FlexVariant::Automatic);
    pinnedFlex->setPreferredActivationMode(FlexActivationMode::OnContact);
    pinnedPlatterView_->addInteraction(pinnedFlex);
    std::weak_ptr<TabBar> weak = std::static_pointer_cast<TabBar>(shared_from_this());
    selectionLensView_->setGeometryChanged([weak] {
        if (auto bar = weak.lock()) {
            bar->synchronizeLensContent();
        }
    });
    // Like the traits' changes, resolves the glass without a layout pass, which would set the platter's frame
    // under its Flex transform.
    glassTintSubscription_ =
        std::make_unique<detail::Subscription>(detail::GlobalState::shared().observeGlassTintAmount([weak] {
            if (auto bar = weak.lock()) {
                bar->updatePlatterGlass();
            }
        }));
}

std::optional<TabBarItem> TabBar::selectedItem() const {
    return selectedIndex_ ? std::optional(items_[*selectedIndex_]) : std::nullopt;
}

void TabBar::setItems(std::vector<TabBarItem> items) {
    const auto lifetime = shared_from_this();
    std::unordered_set<std::string> identifiers;
    for (const auto &item : items) {
        if (item.identifier.empty() || !identifiers.insert(item.identifier).second) {
            throw std::invalid_argument("Tab identifiers must be nonempty and unique");
        }
    }
    ensureSubviews();
    const auto previous = selectedItem();
    const auto remaining = remainingIndex_ ? items_[*remainingIndex_].identifier : std::string();
    cancelSelection(false);
    if (selectionGesture_) {
        if (auto owner = selectionGesture_->view()) {
            owner->removeGestureRecognizer(selectionGesture_);
        }
        selectionGesture_.reset();
    }
    items_ = std::move(items);
    ++itemsRevision_;
    pages_.clear();
    selectedIndex_.reset();
    remainingIndex_.reset();
    for (size_t i = 0; i < items_.size(); ++i) {
        if (!items_[i].pinned && (!remainingIndex_ || items_[i].identifier == remaining)) {
            remainingIndex_ = i;
        }
        if (items_[i].enabled &&
            (!selectedIndex_ || (previous && previous->identifier == items_[i].identifier))) {
            selectedIndex_ = i;
        }
    }
    contentView_->setItems(items_);
    buttons_ = contentView_->itemViews();
    const auto pinned = pinnedIndex();
    pinnedContentView_->setItems(pinned ? std::vector{items_[*pinned]} : std::vector<TabBarItem>{});
    for (const auto &badge : badges_) {
        if (badge) {
            badge->removeFromSuperview();
        }
    }
    badges_.assign(items_.size(), nullptr);
    for (size_t index = 0; index < items_.size(); ++index) {
        updateBadge(index);
    }
    configured_ = false;
    synchronizeSelection();
    setNeedsLayout();
    bindGesture();
}

void TabBar::setLeadingView(std::shared_ptr<View> view, double width) {
    ensureSubviews();
    const auto previous = std::exchange(leadingView_, std::move(view));
    leadingWidth_ = leadingView_ ? width : 0;
    if (previous && previous != leadingView_) {
        previous->removeFromSuperview();
    }
    if (leadingView_) {
        itemPlatterView_->addSubview(leadingView_);
    }
    configured_ = false;
    setNeedsLayout();
}

void TabBar::setBadgeValue(size_t index, std::optional<std::string> value) {
    items_.at(index).badgeValue = std::move(value);
    updateBadge(index);
}

void TabBar::setBadgeColor(size_t index, std::optional<Color> color) {
    items_.at(index).badgeColor = std::move(color);
    updateBadge(index);
}

void TabBar::updateBadge(size_t index) {
    const auto &item = items_[index];
    auto &badge = badges_[index];
    if (!item.badgeValue) {
        if (badge) {
            badge->removeFromSuperview();
            badge.reset();
        }
        return;
    }
    if (!badge) {
        // Keep the color above the lens. Its vibrant templates consume only alpha.
        badge = std::make_shared<Label>();
        badge->layer()->setName("TabBarBadge");
        badge->setAccessibilityElementsHidden(true);
        badge->setUserInteractionEnabled(false);
        badge->setFont(Font::systemFont(12, FontWeight::Medium));
        badge->setTextAlignment(TextAlignment::Center);
        badge->setTextColor(Color::white());
        badge->setAdjustsFontSizeToFitWidth(true);
        badge->setMinimumScaleFactor(0.7);
        badge->setClipsToBounds(true);
        itemPlatterView_->addSubview(badge);
    }
    badge->setText(*item.badgeValue);
    badge->setBackgroundColor(item.badgeColor.value_or(detail::badgeColor()));
    badge->setAlpha(item.enabled ? 1 : 0.35);
    setNeedsLayout();
}

void TabBar::setSelectedIndex(size_t index, bool animated) {
    if (index >= items_.size() || !items_[index].enabled) {
        throw std::invalid_argument("Selected tab must be an enabled item");
    }
    cancelSelection(animated);
    if (selectionGesture_) {
        if (auto owner = selectionGesture_->view()) {
            owner->removeGestureRecognizer(selectionGesture_);
        }
        selectionGesture_.reset();
        bindGesture();
    }
    selectedIndex_ = index;
    synchronizeSelection();
    position_.setTarget(lensPosition());
    if (!animated) {
        resetMotion();
    }
    if (isPaged()) {
        setCurrentPage(pageOfItem(index), window() != nullptr);
    }
    setNeedsAnimationUpdate();
    updateMaterial();
}

void TabBar::synchronizeSelection() {
    selectionLensView_->setHidden(!selectedIndex_);
    for (size_t i = 0; i < buttons_.size(); ++i) {
        buttons_[i]->setSelected(selectedIndex_ == i);
    }
    if (const auto pinned = pinnedIndex()) {
        pinnedContentView_->itemViews().front()->setSelected(selectedIndex_ == pinned);
    }
    if (selectedIndex_ && !items_[*selectedIndex_].pinned) {
        remainingIndex_ = selectedIndex_;
    }
    // The one that remains has another image.
    setNeedsLayout();
}

std::shared_ptr<View> TabBar::itemPlatterView() const {
    const_cast<TabBar *>(this)->ensureSubviews();
    return itemPlatterView_;
}

lightmorph::Rect TabBar::platterFrame() const {
    const auto platter = itemPlatterView();
    const auto origin = platter->outermostLayer()->layoutOrigin();
    return {origin.x, origin.y, platter->bounds().size.width, platter->bounds().size.height};
}

lightmorph::Rect TabBar::expandedPlatterFrame() const {
    auto frame = rowFrame();
    if (hasItemApart()) {
        const double taken = platterHeight + apartSpacing;
        frame.size.width = std::max(0.0, frame.size.width - taken);
        if (effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft) {
            frame.origin.x += taken;
        }
    }
    return frame;
}

double TabBar::rowWidth(double available) const {
    const double items = 16 + 86.0 * rowCount() + (hasItemApart() ? platterHeight + apartSpacing : 0);
    return fillsRow() ? available : std::min(available, items);
}

lightmorph::Rect TabBar::rowFrame() const {
    const auto barBounds = bounds();
    if (isPaged()) {
        const auto shown = turn();
        const double width = 2 * itemInset() + leadingWidth() + shown.width + pinnedWidth() +
                             pageButtonWidth * (shown.previous + shown.next);
        return {
            barBounds.origin.x + (barBounds.size.width - width) / 2,
            barBounds.origin.y,
            width,
            barBounds.size.height
        };
    }
    if (traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Phone || hasItemWidths()) {
        return barBounds;
    }
    // Default floating configuration has 21 pt outer margins.
    const double available = std::max(0.0, barBounds.size.width - 42);
    const double width = rowWidth(available);
    return {
        barBounds.origin.x + (barBounds.size.width - width) / 2, barBounds.origin.y, width, platterHeight
    };
}

lightmorph::Point TabBar::layoutLocation(lightmorph::Point platterLocation) const {
    const auto origin = platterFrame().origin;
    return {platterLocation.x + origin.x, platterLocation.y + origin.y};
}

lightmorph::Size TabBar::sizeThatFits(lightmorph::Size available) const {
    if (hasItemWidths()) {
        return {
            std::min(std::max(0.0, available.width), leadingWidth() + itemWidths() + 2 * itemInset()),
            titleRowHeight()
        };
    }
    if (traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone) {
        const double width = superview() ? superview()->bounds().size.width : available.width;
        const double bottom = superview() ? superview()->safeAreaInsets().bottom : safeAreaInsets().bottom;
        return {std::max(0.0, width), 49 + bottom};
    }
    return {rowWidth(std::max(0.0, available.width)), platterHeight};
}

void TabBar::safeAreaInsetsDidChange() {
    View::safeAreaInsetsDidChange();
    setNeedsLayout();
}

bool TabBar::pointInside(lightmorph::Point point) const {
    return !items_.empty() &&
           (touches(itemPlatterView_ ? platterFrame() : bounds(), point) || touchesPinnedItem(point));
}

bool TabBar::touchesPinnedItem(lightmorph::Point point) const {
    return showsPinnedPlatter() && touches(minimizedFrame(true), point);
}

std::optional<size_t> TabBar::pinnedIndex() const {
    const auto found = std::ranges::find_if(items_, &TabBarItem::pinned);
    return found == items_.end() ? std::nullopt : std::optional<size_t>(found - items_.begin());
}

bool TabBar::showsPinnedPlatter() const {
    if (hasItemApart()) {
        // What replaces it grows over it.
        return !pinnedItemReplaced_ || minimization_.value() < 0.99;
    }
    return minimization_.value() > 0 && pinnedIndex();
}

void TabBar::setPinnedItemReplaced(bool replaced) {
    if (replaced != pinnedItemReplaced_) {
        pinnedItemReplaced_ = replaced;
        setNeedsLayout();
    }
}

void TabBar::setFillsWidth(bool fills) {
    if (fills != fillsWidth_) {
        fillsWidth_ = fills;
        configured_ = false;
        setNeedsLayout();
    }
}

lightmorph::Rect TabBar::minimizedFrame(bool pinned) const {
    const auto whole = rowFrame();
    const double inset = (whole.size.height - minimizedHeight) / 2;
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    return {
        pinned != rtl ? whole.origin.x + whole.size.width - inset - minimizedHeight : whole.origin.x + inset,
        whole.origin.y + inset,
        minimizedHeight,
        minimizedHeight
    };
}

bool TabBar::hasItemWidths() const {
    return !items_.empty() && items_.front().width > 0;
}

double TabBar::itemWidths() const {
    double width = 0;
    for (const auto &item : items_) {
        width += item.width;
    }
    return width;
}

double TabBar::itemWidthAt(double position) const {
    if (!hasItemWidths() || items_.size() < 2) {
        return itemWidth(0);
    }
    // The items on both sides of it.
    std::pair<double, size_t> before{-std::numeric_limits<double>::infinity(), 0};
    std::pair<double, size_t> after{std::numeric_limits<double>::infinity(), 0};
    for (size_t index = 0; index < items_.size(); ++index) {
        if (itemPresence(index) <= 0) {
            continue;
        }
        const double center = itemCenter(index);
        if (center <= position && center > before.first) {
            before = {center, index};
        }
        if (center >= position && center < after.first) {
            after = {center, index};
        }
    }
    if (!std::isfinite(before.first) || before.first == after.first) {
        return itemWidth(after.second);
    }
    if (!std::isfinite(after.first)) {
        return itemWidth(before.second);
    }
    return std::lerp(
        itemWidth(before.second),
        itemWidth(after.second),
        (position - before.first) / (after.first - before.first)
    );
}

double TabBar::itemWidth(size_t index) const {
    if (items_.empty()) {
        return 0;
    }
    if (items_[index].apart) {
        return platterHeight;
    }
    if (isPaged()) {
        const double others = 2 * (itemInset() + pageButtonWidth) + leadingWidth() + pinnedWidth();
        return items_[index].pinned ? items_[index].width
                                    : std::min(items_[index].width, bounds().size.width - others);
    }
    const double width = expandedPlatterFrame().size.width;
    if (hasItemWidths()) {
        const double room = std::max(0.0, width - 2 * itemInset() - leadingWidth());
        return items_[index].width * std::min(1.0, room / itemWidths());
    }
    if (fillsRow()) {
        const double count = static_cast<double>(rowCount());
        const double inset = count > 4 ? 15 : 24;
        const double contentOutset = inset - 4;
        const double available = std::max(0.0, width - 2 * inset);
        const double contentWidth = std::max(
            std::min(54.0, std::max(0.0, available - 2 * (count - 1)) / count),
            available / count - contentOutset
        );
        return std::min(width, contentWidth + 2 * contentOutset);
    }
    return std::max(0.0, (width - 16) / static_cast<double>(rowCount())) + 8;
}

double TabBar::itemCenter(size_t index) const {
    // Items run in the effective layout direction; indices stay logical.
    const bool reverse = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    if (items_[index].apart) {
        const auto row = rowFrame();
        return row.origin.x + (reverse ? platterHeight / 2 : row.size.width - platterHeight / 2);
    }
    const double position =
        reverse ? static_cast<double>(rowCount() - 1 - index) : static_cast<double>(index);
    const auto platter = expandedPlatterFrame();
    if (hasItemWidths()) {
        const double before = itemsInset() + itemStart(index) + itemWidth(index) / 2;
        return platter.origin.x + (reverse ? platter.size.width - before : before);
    }
    if (rowCount() > 1 && traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone) {
        const double width = itemWidth(index);
        const double spacing = (platter.size.width - 8 - width) / static_cast<double>(rowCount() - 1);
        return platter.origin.x + 4 + width / 2 + spacing * position;
    }
    return platter.origin.x + 8 + (itemWidth(index) - 8) * (position + 0.5);
}

void TabBar::setSemanticContentAttribute(SemanticContentAttribute attribute) {
    const auto previous = effectiveUserInterfaceLayoutDirection();
    View::setSemanticContentAttribute(attribute);
    if (effectiveUserInterfaceLayoutDirection() != previous) {
        configured_ = false;
    }
}

void TabBar::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom) {
        configured_ = false;
        setNeedsLayout();
    }
    // The platter glass follows the color scheme and the display scale. It is resolved again here
    // rather than in a layout pass, which would set the platter's frame under its Flex transform.
    if (glassGroupView_ && (previous.hasDifferentColorAppearance(traitCollection()) ||
                            previous.displayScale != traitCollection().displayScale)) {
        updatePlatterGlass();
    }
    if (View::userInterfaceLayoutDirection(semanticContentAttribute(), previous.layoutDirection) !=
        effectiveUserInterfaceLayoutDirection()) {
        configured_ = false;
    }
}

std::optional<size_t> TabBar::itemAtPosition(double x) const {
    const auto contains = [&](size_t index) {
        if (items_[index].apart || itemPresence(index) <= 0) {
            return false;
        }
        const double halfWidth = itemWidth(index) / 2;
        return x >= itemCenter(index) - halfWidth && x < itemCenter(index) + halfWidth;
    };
    // Adjacent item frames overlap; the committed selection takes hit-test priority.
    if (selectedIndex_ && contains(*selectedIndex_)) {
        return selectedIndex_;
    }
    for (size_t i = 0; i < items_.size(); ++i) {
        if (contains(i)) {
            return i;
        }
    }
    return std::nullopt;
}

std::optional<size_t> TabBar::previewIndex() const {
    return tracking_ ? highlightedIndex_ : selectedIndex_;
}

double TabBar::pinnedWidth() const {
    double width = 0;
    for (const auto &item : items_) {
        width += item.pinned ? item.width : 0;
    }
    return width;
}

double TabBar::itemStart(size_t index) const {
    double start = 0;
    for (size_t other = 0; other < index; ++other) {
        // The pinned ones follow the page, not the row.
        start += isPaged() && items_[index].pinned && !items_[other].pinned ? 0 : itemWidth(other);
    }
    if (isPaged()) {
        start += items_[index].pinned ? turn().width : -pageOffset_.value();
    }
    return start;
}

double TabBar::itemInset() const {
    return detail::isTelevision(traitCollection())
               ? detail::television::barItemInset - detail::television::barItemSpacing / 2
               : itemsEdge;
}

double TabBar::titleRowHeight() const {
    return detail::isTelevision(traitCollection()) ? detail::television::barHeight : titlesHeight;
}

double TabBar::itemsInset() const {
    return itemInset() + leadingWidth() + (isPaged() ? pageButtonWidth * turn().previous : 0);
}

double TabBar::itemPresence(size_t index) const {
    if (!isPaged() || items_[index].pinned) {
        return 1;
    }
    const double start = itemStart(index);
    const double width = itemWidth(index);
    const double outside = std::max(0.0, -start) + std::max(0.0, start + width - turn().width);
    return width > 0 ? std::clamp(1 - 2 * outside / width, 0.0, 1.0) : 0;
}

void TabBar::updatePages() {
    const auto count = pages_.size();
    pages_.clear();
    const auto scrolling =
        static_cast<size_t>(std::ranges::find_if(items_, &TabBarItem::pinned) - items_.begin());
    const double room = bounds().size.width - 2 * itemInset() - leadingWidth() - pinnedWidth();
    // The first page and the last have one button, and those between them two.
    const double end = room - pageButtonWidth;
    const double middle = end - pageButtonWidth;
    if (hasItemWidths() && itemWidths() - pinnedWidth() > room + 0.001 && middle > titleRowHeight()) {
        const auto width = [&](size_t index) { return std::min(items_[index].width, middle); };
        double total = 0;
        for (size_t index = 0; index < scrolling; ++index) {
            total += width(index);
        }
        double start = 0;
        for (size_t index = 0; total - start > end || index == 0;) {
            const double limit = index == 0 ? end : middle;
            double page = width(index++);
            while (index < scrolling && page + width(index) <= limit) {
                page += width(index++);
            }
            pages_.push_back({start, page});
            start += page;
        }
        // The last page has as many as fit from the end.
        double last = 0;
        for (size_t index = scrolling; index > 0 && last + width(index - 1) <= end; --index) {
            last += width(index - 1);
        }
        pages_.push_back({total - last, last});
    }
    if (!isPaged()) {
        page_ = 0;
        return;
    }
    if (pages_.size() != count) {
        page_ = 0;
        pageOffset_.snap(0);
        page_ = selectedIndex_ ? pageOfItem(*selectedIndex_) : 0;
    }
    pageOffset_.snap(pages_[page_].start);
}

TabBar::Turn TabBar::turn() const {
    const auto at = [&](size_t page) {
        return Turn{pages_[page].width, page > 0 ? 1.0 : 0.0, page + 1 < pages_.size() ? 1.0 : 0.0};
    };
    const double offset = pageOffset_.value();
    size_t after = 0;
    while (after < pages_.size() && pages_[after].start < offset) {
        ++after;
    }
    if (after == 0 || after == pages_.size()) {
        return at(after == 0 ? 0 : after - 1);
    }
    const auto from = at(after - 1);
    const auto to = at(after);
    const double start = pages_[after - 1].start;
    const double progress = (offset - start) / (pages_[after].start - start);
    return {
        std::lerp(from.width, to.width, progress),
        std::lerp(from.previous, to.previous, progress),
        std::lerp(from.next, to.next, progress)
    };
}

size_t TabBar::pageOfItem(size_t index) const {
    if (items_[index].pinned) {
        return page_;
    }
    double start = 0;
    for (size_t other = 0; other < index; ++other) {
        start += itemWidth(other);
    }
    const double end = start + itemWidth(index);
    const auto shows = [&](const Page &page) {
        return start >= page.start - 0.001 && end <= page.start + page.width + 0.001;
    };
    // The last page may repeat some of the one before it.
    return shows(pages_[page_]) ? page_
                                : static_cast<size_t>(std::ranges::find_if(pages_, shows) - pages_.begin());
}

void TabBar::setCurrentPage(size_t page, bool animated) {
    if (page >= numberOfPages()) {
        throw std::out_of_range("The tab bar has no such page");
    }
    if (!isPaged() || (page == page_ && pageOffset_.target() == pages_[page].start)) {
        return;
    }
    turnToPage(page, Spring::fromResponse(0.25, 1));
    if (!animated) {
        pageOffset_.snap(pageOffset_.target());
        pagesDidMove();
    }
}

void TabBar::turnToPage(size_t page, const Spring &spring, std::optional<double> velocity) {
    page_ = page;
    pageOffset_.retarget(pages_[page].start, spring);
    if (velocity) {
        pageOffset_.setVelocity(*velocity);
    }
    setNeedsAnimationUpdate();
}

void TabBar::pagesDidMove() {
    // The selection goes along with its item.
    if (selectedIndex_ && !tracking_) {
        position_.shiftTarget(lensPosition());
    }
    setNeedsLayout();
}

void TabBar::handlePaging(PanGestureRecognizer &pan) {
    if (!isPaged()) {
        return;
    }
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto self = shared_from_this();
    const auto state = pan.state();
    if (state == GestureState::Began) {
        // The touch does not choose a tab any more.
        if (selectionGesture_) {
            selectionGesture_->setEnabled(false);
            selectionGesture_->setEnabled(true);
        }
        pagingOrigin_ = pageOffset_.value();
    }
    if (state == GestureState::Began || state == GestureState::Changed) {
        const double moved = pan.translationInView(self).value_or(lightmorph::Point{}).x;
        bool outside = false;
        pageOffset_.snap(
            detail::rubberBandOffsetWithoutDecorationForOffset(
                pagingOrigin_ + (rtl ? moved : -moved), pages_.back().start, 0, bounds().size.width, outside
            )
        );
        pagesDidMove();
        return;
    }
    // As a scroll view with pages.
    const double speed = pan.velocityInView(self).value_or(lightmorph::Point{}).x * (rtl ? 1 : -1);
    const double offset = pageOffset_.value();
    size_t page = 0;
    while (page + 1 < pages_.size() && pages_[page + 1].start <= offset) {
        ++page;
    }
    if (page + 1 < pages_.size()) {
        const double start = pages_[page].start;
        const bool forward = std::abs(speed) > detail::pagingVelocity
                                 ? speed > 0
                                 : offset - start > (pages_[page + 1].start - start) / 2;
        page += forward && offset > start ? 1 : 0;
    }
    turnToPage(page, Spring::fromResponse(detail::pagingSpringResponse, 1), speed);
}

void TabBar::layoutPageButtons() {
    if (!isPaged()) {
        for (auto &button : pageButtons_) {
            if (button) {
                std::exchange(button, nullptr)->removeFromSuperview();
            }
        }
        if (pagingGesture_) {
            removeGestureRecognizer(std::exchange(pagingGesture_, nullptr));
        }
        return;
    }
    const auto weak = std::weak_ptr(std::static_pointer_cast<TabBar>(shared_from_this()));
    if (!pagingGesture_) {
        const auto delegate = std::make_shared<SelectionDelegate>();
        delegate->simultaneous_ = true;
        delegate->accepts_ = [weak](const Touch &) {
            const auto bar = weak.lock();
            return bar && bar->isPaged();
        };
        pagingDelegate_ = delegate;
        pagingGesture_ = std::make_shared<PanGestureRecognizer>();
        pagingGesture_->setAllowedScrollTypesMask(ScrollTypeMask::All);
        pagingGesture_->setDelegate(delegate);
        pagingGesture_->addTarget(weak.lock(), &TabBar::handlePaging);
        addGestureRecognizer(pagingGesture_);
    }
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const auto size = itemPlatterView_->bounds().size;
    const auto shown = turn();
    for (const bool next : {false, true}) {
        const bool right = next != rtl;
        auto &button = pageButtons_[next];
        const bool made = !button;
        if (made) {
            button = std::make_shared<Button>(ButtonType::System);
            button->setAccessibilityLabel(
                next ? Localization::text("Next Tabs") : Localization::text("Previous Tabs")
            );
            button->setAction([weak, next](const auto &) {
                const auto bar = weak.lock();
                if (bar && (next ? bar->page_ + 1 < bar->pages_.size() : bar->page_ > 0)) {
                    bar->setCurrentPage(next ? bar->page_ + 1 : bar->page_ - 1, true);
                }
            });
            itemPlatterView_->addSubview(button);
        }
        if (made || !configured_) {
            ButtonConfiguration configuration;
            configuration.image = Image::systemNamed(
                right ? "chevron.forward" : "chevron.backward",
                ImageSymbolConfiguration::withPointSize(
                    17, ImageSymbolWeight::Medium, ImageSymbolScale::Medium
                )
            );
            configuration.foregroundColor = Color::label();
            configuration.contentInsets = {};
            (next ? configuration.contentInsets.right : configuration.contentInsets.left) = pageButtonInset;
            button->setConfiguration(std::move(configuration));
        }
        button->setSemanticContentAttribute(semanticContentAttribute());
        const double presence = next ? shown.next : shown.previous;
        // It leaves by its edge.
        const double outside = pageButtonWidth * (1 - presence);
        button->setFrame(
            {right ? size.width - pageButtonWidth + outside : -outside, 0, pageButtonWidth, size.height}
        );
        button->setAlpha(presence);
    }
}

void TabBar::layoutSubviews() {
    ensureSubviews();
    const auto barBounds = bounds();
    if (!configured_ || layoutBounds_ != barBounds) {
        updatePages();
    }
    const auto expanded = expandedPlatterFrame();
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double minimization = minimization_.value();
    const auto frame =
        minimization == 0 ? expanded : detail::interpolateRect(expanded, minimizedFrame(), minimization);
    itemPlatterView_->setFrame(frame);
    const auto rect = itemPlatterView_->bounds();
    itemPlatterView_->layer()->setCornerRadius(
        std::max(0.0, std::min(rect.size.width, rect.size.height)) / 2
    );
    itemPlatterView_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    glassGroupView_->setFrame(barBounds);
    glassGroupView_->setBounds(barBounds);
    updatePlatterGlass();
    contentView_->setFrame(rect);
    selectionLensView_->setFrame(rect);
    std::vector<lightmorph::Rect> frames;
    std::vector<double> presences;
    // The row shrinks at the leading edge of the platter as this closes.
    const double scale = rowScale();
    for (size_t i = 0; i < buttons_.size(); ++i) {
        presences.push_back(
            items_[i].apart || (items_[i].pinned && showsPinnedPlatter()) ? 0 : itemPresence(i)
        );
        const double width = itemWidth(i) * scale;
        const double itemHeight = std::max(0.0, expanded.size.height - 8) * scale;
        const lightmorph::Rect local{
            rowPosition(itemCenter(i)) - width / 2, (rect.size.height - itemHeight) / 2, width, itemHeight
        };
        frames.push_back(local);
        if (const auto &badge = badges_[i]) {
            const double height = badgeHeight;
            const double badgeWidth = std::clamp(
                std::ceil(badge->sizeThatFits({0, 0}).width) + 8, height, std::max(height, width * 0.62)
            );
            const double room = std::max(0.0, width / 2 - badgeWidth);
            const bool titleOnly = hasItemWidths();
            const double offset = (titleOnly ? width / 2 + badgeTrailingOutset - badgeWidth
                                             : std::min(room, items_[i].imageWidth / 2 - badgeOverlap)) +
                                  badgeWidth / 2;
            const double center = local.origin.x + width / 2 + (rtl ? -offset : offset);
            badge->layer()->setCornerRadius(height / 2);
            badge->setFrame(
                {center - badgeWidth / 2,
                 local.origin.y + (titleOnly ? -badgeTop : badgeTop),
                 badgeWidth,
                 height}
            );
            badge->setAlpha(
                (items_[i].enabled ? 1 : 0.35) * presences[i] * std::clamp(1 - 2 * minimization, 0.0, 1.0)
            );
        }
    }
    contentView_->layoutItems(frames, presences, minimization, scale, remainingIndex_, circleCenter());
    layoutPinnedPlatter();
    layoutPageButtons();
    if (leadingView_) {
        leadingView_->setFrame(
            {rtl ? rect.size.width - itemsInset() : itemsInset() - leadingWidth(),
             itemInset(),
             leadingWidth(),
             std::max(0.0, rect.size.height - 2 * itemInset())}
        );
    }
    if (!configured_ || layoutBounds_ != barBounds) {
        configured_ = true;
        layoutBounds_ = barBounds;
        cancelSelection(false);
        position_.setTarget(lensPosition());
        resetMotion();
    }
    updateMaterial();
}

void TabBar::layoutPinnedPlatter() {
    const bool shows = showsPinnedPlatter();
    pinnedPlatterView_->setHidden(!shows);
    if (!shows) {
        glassGroupView_->removeTrackedElement(pinnedPlatterView_);
        return;
    }
    // From its place in the row, or beside it.
    const size_t index = *pinnedIndex();
    const bool apart = items_[index].apart;
    const auto expanded = expandedPlatterFrame();
    const double inset = apart ? 0 : 4;
    const double width = itemWidth(index);
    const double height = std::max(0.0, expanded.size.height - 2 * inset);
    const lightmorph::Rect item{itemCenter(index) - width / 2, expanded.origin.y + inset, width, height};
    pinnedPlatterView_->setFrame(detail::interpolateRect(item, minimizedFrame(true), minimization_.value()));
    const auto rect = pinnedPlatterView_->bounds();
    pinnedPlatterView_->layer()->setCornerRadius(
        std::max(0.0, std::min(rect.size.width, rect.size.height)) / 2
    );
    pinnedContentView_->setFrame(rect);
    pinnedContentView_->layoutItems(
        {{(rect.size.width - width) / 2, (rect.size.height - height) / 2, width, height}},
        {1},
        // The image alone, which it has from the start in its own circle.
        apart ? 1 : minimization_.value(),
        height > 0 ? rect.size.height / height : 1,
        0,
        {rect.size.width / 2, rect.size.height / 2}
    );
    // Without a lens to choose between them.
    const bool selected = selectedIndex_ == index;
    pinnedContentView_->selectedContent()->setOpacity(selected ? 1 : 0);
    pinnedContentView_->contentCutoutContainer()->setOpacity(selected ? 0 : 1);
    pinnedContentView_->setAlpha(pinnedItemReplaced_ ? std::clamp(1 - minimization_.value(), 0.0, 1.0) : 1);
    glassGroupView_->addTrackedElement(pinnedPlatterView_);
}

lightmorph::Point TabBar::circleCenter() const {
    const auto size = platterFrame().size;
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    return {rtl ? size.width - minimizedHeight / 2 : minimizedHeight / 2, size.height / 2};
}

double TabBar::rowScale() const {
    const double height = expandedPlatterFrame().size.height;
    return minimization_.value() == 0 || height <= 0 ? 1 : platterFrame().size.height / height;
}

double TabBar::rowPosition(double position) const {
    const auto expanded = expandedPlatterFrame();
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double edge = expanded.origin.x + (rtl ? expanded.size.width : 0);
    return (rtl ? platterFrame().size.width : 0) + (position - edge) * rowScale();
}

void TabBar::updatePlatterGlass() {
    glassGroupView_->setResolvedGlass(
        detail::glass::GlassMaterialProvider::resolve(
            {detail::glass::GlassVariant::Regular,
             itemPlatterView_->bounds().size,
             traitCollection().userInterfaceStyle,
             std::nullopt,
             traitCollection().displayScale,
             std::nullopt,
             traitCollection().accessibilityReduceTransparency,
             traitCollection().accessibilityContrast == AccessibilityContrast::High}
        )
    );
}

void TabBar::resetMotion() {
    releaseLensWhenNearTarget_ = false;
    position_.snap(position_.target());
    if (selectionLensView_) {
        selectionLensView_->forceUnliftWithoutAnimations();
    }
    animationTime_.reset();
}

void TabBar::didMoveToWindow() {
    cancelSelection(false);
    if (selectionGesture_) {
        if (auto owner = selectionGesture_->view()) {
            owner->removeGestureRecognizer(selectionGesture_);
        }
        selectionGesture_.reset();
    }
    bindGesture();
}

void TabBar::bindGesture() {
    if (selectionGesture_ || !window() || items_.empty()) {
        return;
    }
    auto self = std::static_pointer_cast<TabBar>(shared_from_this());
    std::weak_ptr<TabBar> weak = self;
    auto gesture = std::make_shared<ContinuousSelectionGestureRecognizer>();
    gesture->setAllowableMovement({0, 0});
    gesture->setCancelsTouchesInView(false);
    auto delegate = std::make_shared<SelectionDelegate>();
    delegate->accepts_ = [weak](const Touch &touch) {
        auto bar = weak.lock();
        return bar && bar->acceptsTouch(touch);
    };
    gestureDelegate_ = delegate;
    gesture->setDelegate(delegate);
    gesture->addTarget(self, &TabBar::handleSelection);
    selectionGesture_ = gesture;
    addGestureRecognizer(gesture);
    addInteraction(std::make_shared<LargeContentViewerInteraction>(self));
}

bool TabBar::acceptsTouch(const Touch &touch) const {
    auto target = touch.view();
    const auto self = std::const_pointer_cast<View>(shared_from_this());
    if (!target || !target->isDescendantOfView(self) || touch.window() != window() || !selectedIndex_) {
        return false;
    }
    const auto local = touch.locationInView(itemPlatterView_);
    const auto point = local ? std::optional(layoutLocation(*local)) : std::nullopt;
    if (!point || !pointInside(*point)) {
        return false;
    }
    if (minimized_) {
        return true;
    }
    const auto index = touchesPinnedItem(*point) ? pinnedIndex() : itemAtPosition(point->x);
    return index && items_[*index].enabled;
}

std::optional<LargeContent> TabBar::largeContentAt(LargeContentViewerInteraction &, lightmorph::Point point) {
    const auto index = touchesPinnedItem(point)            ? pinnedIndex()
                       : pointInside(point) && !minimized_ ? itemAtPosition(point.x)
                                                           : std::nullopt;
    if (!index || !items_[*index].enabled) {
        return std::nullopt;
    }
    return LargeContent{items_[*index].title, items_[*index].largeContentImage};
}

void TabBar::requestLensRelease() {
    releaseLensWhenNearTarget_ = selectionLensView_ && selectionLensView_->isLifted();
    if (releaseLensWhenNearTarget_ && std::abs(position_.value() - position_.target()) < 8) {
        releaseLensWhenNearTarget_ = false;
        selectionLensView_->setLifted(false);
    }
}

void TabBar::cancelSelection(bool animated) {
    tracking_ = false;
    highlightedIndex_.reset();
    selectionAnchor_ = 0.5;
    shouldReselect_ = false;
    if (animated) {
        requestLensRelease();
    }
    position_.setTarget(lensPosition());
    if (!animated) {
        resetMotion();
    } else {
        setNeedsAnimationUpdate();
    }
    updateMaterial();
}

void TabBar::handleSelection(ContinuousSelectionGestureRecognizer &recognizer) {
    const auto gesture =
        std::static_pointer_cast<ContinuousSelectionGestureRecognizer>(recognizer.shared_from_this());
    if (gesture != selectionGesture_) {
        return;
    }
    const auto state = gesture->state();
    if (state == GestureState::Cancelled || state == GestureState::Failed) {
        cancelSelection(true);
        return;
    }
    const auto local = gesture->locationInView(itemPlatterView_);
    const auto point = local ? std::optional(layoutLocation(*local)) : std::nullopt;
    if (!point || !selectedIndex_) {
        cancelSelection(true);
        return;
    }
    if (minimized_ || (!tracking_ && touchesPinnedItem(*point))) {
        if (state != GestureState::Ended || !pointInside(*point)) {
            return;
        }
        if (touchesPinnedItem(*point)) {
            if (const auto pinned = *pinnedIndex(); items_[pinned].enabled) {
                chooseItem(pinned);
            }
        } else if (const auto delegate = delegate_.lock()) {
            delegate->didSelectMinimizedBar(*this);
        }
        return;
    }
    if (state == GestureState::Began) {
        highlightedIndex_ = itemAtPosition(point->x);
        if (!highlightedIndex_ || !items_[*highlightedIndex_].enabled) {
            return;
        }
        selectionInitialX_ = point->x;
        const double touched = itemWidth(*highlightedIndex_);
        selectionAnchor_ = touched > 0 ? (point->x - itemCenter(*highlightedIndex_)) / touched + 0.5 : 0.5;
        shouldReselect_ = true;
        tracking_ = true;
        releaseLensWhenNearTarget_ = false;
        if (!hasPendingAnimations()) {
            animationTime_.reset();
        }
        if (selectedIndex_ && itemPresence(*selectedIndex_) <= 0) {
            // It rises where the touch is, and does not come from another page.
            position_.snap(itemCenter(*highlightedIndex_));
        }
        selectionLensView_->setLifted(true);
    }
    if (!tracking_) {
        return;
    }
    if (const auto index = itemAtPosition(point->x)) {
        highlightedIndex_ = index;
    }
    if (state == GestureState::Changed && std::abs(point->x - selectionInitialX_) >= 4) {
        shouldReselect_ = false;
    }
    // Preserve the contact's relative position within the initially touched item.
    // Moving beyond the row retains the last highlighted item rather than choosing a neighbor.
    const double width = itemWidthAt(point->x);
    const auto platter = platterFrame();
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double leading = itemsInset() - itemInset();
    const double trailing = isPaged() ? pageButtonWidth * turn().next : 0;
    const double minimum = platter.origin.x + (rtl ? trailing : leading) + width / 2;
    const double maximum =
        std::max(minimum, platter.origin.x + platter.size.width - (rtl ? leading : trailing) - width / 2);
    position_.setTarget(std::clamp(point->x + (0.5 - selectionAnchor_) * width, minimum, maximum));
    setNeedsAnimationUpdate();
    if (state != GestureState::Ended) {
        return;
    }
    const auto index = highlightedIndex_;
    if (!index || !items_[*index].enabled || (index == selectedIndex_ && !shouldReselect_)) {
        cancelSelection(true);
        return;
    }
    const auto revision = itemsRevision_;
    const auto owner = window();
    auto delegate = delegate_.lock();
    const bool allowed = index && (!delegate || delegate->shouldSelectItem(*this, *index));
    if (revision != itemsRevision_ || gesture != selectionGesture_ || owner != window()) {
        return;
    }
    tracking_ = false;
    highlightedIndex_.reset();
    selectionAnchor_ = 0.5;
    shouldReselect_ = false;
    requestLensRelease();
    if (!allowed) {
        cancelSelection(true);
        return;
    }
    selectedIndex_ = index;
    position_.setTarget(itemCenter(*index));
    synchronizeSelection();
    const auto callback = selectionChanged_;
    if (delegate) {
        delegate->didSelectItem(*this, *index);
    }
    if (callback && revision == itemsRevision_ && selectedIndex_ == index) {
        callback(std::static_pointer_cast<TabBar>(shared_from_this()), *index);
    }
}

void TabBar::updateMaterial() {
    if (!configured_ || !selectedIndex_) {
        return;
    }
    const auto platter = platterFrame();
    const bool tv = detail::isTelevision(traitCollection());
    const double height =
        std::max(0.0, platter.size.height - 2 * (tv ? detail::television::barItemInset : itemsEdge));
    const double minimization = std::clamp(minimization_.value(), 0.0, 1.0);
    double width =
        std::max(0.0, itemWidthAt(position_.value()) - (tv ? detail::television::barItemSpacing : 0));
    selectionLensView_->setRestingBackgroundColor(
        tv ? std::optional(detail::television::fillColor()) : std::nullopt
    );
    double center = rowPosition(position_.value());
    if (lensIndex() == remainingIndex_) {
        width = std::lerp(width * rowScale(), minimizedHeight, minimization);
        center = std::lerp(center, circleCenter().x, minimization);
    } else if (showsPinnedPlatter()) {
        width = pinnedPlatterView_->bounds().size.width;
        center = pinnedPlatterView_->center().x - platter.origin.x;
    }
    selectionLensView_->setLensGeometry(
        {center, platter.size.height / 2},
        {width, std::lerp(height, platter.size.height, minimization)},
        {width + 16, height + 16}
    );
    // The minimized bar's image needs no mark of its selection.
    selectionLensView_->setRestingOpacity(1 - minimization);
    // Nor does the circle of an item that is not the selected one.
    selectionLensView_->setHidden(minimization >= 1 && lensIndex() != selectedIndex_);
    if (hasItemWidths()) {
        // It fades with its item, and where it passes an end of the page.
        double presence = tracking_ || !lensIndex() ? 1 : itemPresence(*lensIndex());
        if (presence < 1 && selectionLensView_->isLifted() && width > 0) {
            const double inset = itemsInset() - itemInset();
            const double outside = std::max(
                platter.origin.x + inset + width / 2 - position_.value(),
                position_.value() + width / 2 - platter.origin.x - platter.size.width + inset
            );
            presence = std::max(presence, std::clamp(1 - 2 * outside / width, 0.0, 1.0));
        }
        selectionLensView_->setAlpha(presence);
        selectionLensView_->setHidden(presence <= 0);
    }
}

void TabBar::setMinimized(bool minimized, bool animated) {
    if (minimized == minimized_) {
        return;
    }
    minimized_ = minimized;
    cancelSelection(animated);
    const double target = minimized ? 1 : 0;
    minimization_.setTarget(target);
    accessoryX_.setTarget(target);
    accessoryY_.retarget(
        target, minimized ? Spring::fromResponse(0.42, 0.76) : Spring::fromResponse(0.3, 0.72)
    );
    accessoryDelay_ = minimized ? 0.045 : 0.035;
    if (!animated || !window()) {
        for (auto *state : {&minimization_, &accessoryX_, &accessoryY_}) {
            state->snap(target);
        }
        setNeedsLayout();
        if (minimizationChanged_) {
            minimizationChanged_();
        }
        return;
    }
    minimizationTime_.reset();
    // The glow keeps the shape that the platter had when it was touched.
    flexInteraction_->setGlowEnabled(false);
    setNeedsAnimationUpdate();
}

void TabBar::synchronizeLensContent() {
    if (!configured_ || !selectedIndex_) {
        return;
    }
    contentView_->updateSelection(std::clamp(selectionLensView_->expansionProgress(), 0.0, 1.0));
    lensRect_ = selectionLensView_->projectedLensRect();
    lensRect_.origin.x += platterFrame().origin.x;
    lensRect_.origin.y += platterFrame().origin.y;
}

FlexUpdate TabBar::flexOutput() const {
    return selectionLensView_ ? selectionLensView_->flexOutput() : FlexUpdate{};
}

bool TabBar::advanceAnimations(double timestamp) {
    bool turning = false;
    if (isPaged() && pageOffset_.value() != pageOffset_.target()) {
        const double elapsed = pagingTime_ ? std::max(0.0, timestamp - *pagingTime_) : 0;
        turning = pageOffset_.advance(elapsed, SpringTolerance::pixel(traitCollection().displayScale));
        pagingTime_ = turning ? std::optional(timestamp) : std::nullopt;
        flexInteraction_->setGlowEnabled(!turning);
        pagesDidMove();
    }
    bool minimizing = false;
    if (minimizationTime_ || minimization_.value() != minimization_.target()) {
        const double elapsed = minimizationTime_ ? std::max(0.0, timestamp - *minimizationTime_) : 0;
        const double late = std::max(0.0, elapsed - accessoryDelay_);
        accessoryDelay_ = std::max(0.0, accessoryDelay_ - elapsed);
        constexpr SpringTolerance tolerance{0.001, 0.01};
        minimizing = minimization_.advance(elapsed, tolerance);
        minimizing |= accessoryX_.advance(minimized_ ? elapsed : late, tolerance);
        minimizing |= accessoryY_.advance(minimized_ ? late : elapsed, tolerance);
        minimizationTime_ = minimizing ? std::optional(timestamp) : std::nullopt;
        flexInteraction_->setGlowEnabled(!minimizing);
        setNeedsLayout();
        if (minimizationChanged_) {
            minimizationChanged_();
        }
    }
    if (!selectedIndex_ || !window()) {
        resetMotion();
        return minimizing || turning;
    }
    if (!animationTime_) {
        animationTime_ = timestamp;
    }
    const double dt = timestamp - *animationTime_;
    if (dt < 0) {
        return true;
    }
    animationTime_ = timestamp;
    const bool changed = selectionGesture_ && selectionGesture_->state() == GestureState::Changed;
    constexpr SpringTolerance tabTolerance{0.001, 0.001};
    const bool moving = position_.advance(dt, Spring::fromResponse(changed ? 0.2 : 0.4, 0.85), tabTolerance);
    if (releaseLensWhenNearTarget_) {
        requestLensRelease();
    }
    const bool settled = !tracking_ && !moving;
    if (settled) {
        animationTime_.reset();
    }
    updateMaterial();
    return minimizing || turning || !settled;
}

bool TabBar::handleKeyEvent(const KeyEvent &event) {
    const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const bool arrow = event.key == Key::Left || event.key == Key::Right;
    if (!arrow || !event.pressed || !selectedIndex_ || minimized_ || !isFocused()) {
        return View::handleKeyEvent(event);
    }
    const int step = (event.key == Key::Right) != rtl ? 1 : -1;
    const auto count = static_cast<int>(items_.size());
    int index = static_cast<int>(*selectedIndex_) + step;
    while (index >= 0 && index < count && !items_[static_cast<size_t>(index)].enabled) {
        index += step;
    }
    if (index >= 0 && index < count) {
        chooseItem(static_cast<size_t>(index));
        return true;
    }
    return detail::keepsArrowAtEnd(*this) || View::handleKeyEvent(event);
}

void TabBar::chooseItem(size_t index) {
    const auto lifetime = shared_from_this();
    const auto delegate = delegate_.lock();
    if (delegate && !delegate->shouldSelectItem(*this, index)) {
        return;
    }
    setSelectedIndex(index, true);
    const auto callback = selectionChanged_;
    if (delegate) {
        delegate->didSelectItem(*this, index);
    }
    if (callback) {
        callback(std::static_pointer_cast<TabBar>(shared_from_this()), index);
    }
}

std::optional<FocusEffect> TabBar::focusEffect() const {
    if (detail::isTelevision(traitCollection()) && configured_ && selectedIndex_) {
        return detail::capsuleFocusEffect(*this, selectionLensView_);
    }
    const auto rect = itemPlatterView_ ? platterFrame() : bounds();
    return FocusEffect{rect, rect.size.height / 2};
}

void TabBar::focusDidChange(bool focused) {
    View::focusDidChange(focused);
    if (contentView_) {
        contentView_->setOnPlate(focused && detail::isTelevision(traitCollection()));
    }
}

std::vector<AccessibilityElement> TabBar::accessibilityElements() const {
    const auto bar = std::static_pointer_cast<TabBar>(std::const_pointer_cast<View>(shared_from_this()));
    std::vector<AccessibilityElement> result;
    for (size_t index = 0; index < std::min(items_.size(), buttons_.size()); ++index) {
        const auto &item = items_[index];
        const auto &button = buttons_[index];
        AccessibilityElement element;
        element.label = item.title;
        element.value = item.badgeValue.value_or(std::string());
        element.traits = AccessibilityTraits::Button;
        if (index == selectedIndex_) {
            element.traits = element.traits | AccessibilityTraits::Selected;
        }
        if (!item.enabled) {
            element.traits = element.traits | AccessibilityTraits::NotEnabled;
        }
        const auto origin = button->convertPointToView({}, bar).value_or(lightmorph::Point{});
        element.frame = {origin.x, origin.y, button->bounds().size.width, button->bounds().size.height};
        element.focused = index == selectedIndex_ && isFocused();
        element.activate = [weak = std::weak_ptr(bar), index] {
            const auto bar = weak.lock();
            if (bar && index < bar->items_.size() && bar->items_[index].enabled) {
                bar->chooseItem(index);
            }
        };
        result.push_back(std::move(element));
    }
    return result;
}

} // namespace morphglass
