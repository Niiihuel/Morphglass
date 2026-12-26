//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Controllers/TabBarController/TabBarController.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "UiUi/Interactions/ScrollEdgeElementContainerInteraction/ScrollEdgeElementContainerInteraction.h"
#include "Source/Controllers/TabBarController/Internal/MoreController.h"
#include "Source/Controllers/TabBarController/Internal/SidebarMorph.h"
#include "Source/Views/VisualEffectView/SidebarMaterial.h"
#include "Source/Controllers/TabBarController/Internal/TabItemContent.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "UiUi/Controllers/SearchController/SearchController.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/NavigationBar/NavigationBar.h"
#include "UiUi/Views/NavigationItem/NavigationItem.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include "UiUi/Views/SearchBar/SearchBar.h"
#include "UiUi/Views/OutlineView/OutlineView.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace uiui {
namespace {
// The margin of the floating bar, at its sides and below it.
constexpr double barMargin = 21;
constexpr double barHeight = 62;
constexpr double accessoryHeight = 48;
constexpr double spacing = 8;
constexpr double searchImageSize = 20;
// What a search field takes of a row with more room.
constexpr double searchRowWidth = 420;
constexpr double sidebarWidth = 270;
constexpr double sidebarMargin = 10;
constexpr double sidebarRadius = 28;
constexpr double tabletSidebarWidth = 280;
// Its rows are this much farther from the edge of the window than from the page.
constexpr double tabletSidebarOutset = 4;
// Between the bar of the sidebar and its first row.
constexpr double sidebarBarSpacing = 9;
// Its bar ends before the panel does.
constexpr double sidebarBarTrailing = 6;
constexpr double sidebarDimming = 0.2;
constexpr double sidebarDimmingResponse = 0.25;
constexpr double sidebarButtonWidth = 56;
constexpr double topBarHeight = 44;
// A navigation bar's, which has the bar in its middle.
constexpr double topRowHeight = 54;
// How far up the bar goes as it hides.
constexpr double topBarTravel = 50;
constexpr double topBarSearchTravel = 64;
// What a tablet's leaves at each side, and the widest it gets.
constexpr double topBarMargin = 154;
constexpr double topBarMaximumWidth = 600;
constexpr double topAccessoryMargin = 20;
// Of an accessory at the bottom of a tablet whose view has no width of its own.
constexpr double topAccessoryWidth = 360;
// How far a scroll goes before the bar follows it.
constexpr double scrollSlop = 8;
// Where the width is compact.
constexpr size_t maximumTabs = 5;

ipr::Rect mix(const ipr::Rect &from, const ipr::Rect &to, double fraction) {
    return {
        std::lerp(from.origin.x, to.origin.x, fraction),
        std::lerp(from.origin.y, to.origin.y, fraction),
        std::max(0.0, std::lerp(from.size.width, to.size.width, fraction)),
        std::max(0.0, std::lerp(from.size.height, to.size.height, fraction))
    };
}
} // namespace

// A panel with the tabs, those of a group below its title.
class TabBarController::Sidebar final : public View {
    public:
    void install(const std::shared_ptr<TabBarController> &owner) {
        content_ = std::make_shared<View>();
        content_->setClipsToBounds(true);
        content_->layer()->setCornerCurve(ipr::CornerCurve::Continuous);
        TraitCollection traits;
        detail::setSidebarMaterialTraits(traits);
        content_->setTraitOverrides(traits);
        addSubview(content_);
        outline_ = OutlineView::create({}, CollectionLayoutListAppearance::Sidebar, Color::clear());
        outline_->setBackgroundColor(Color::clear());
        outline_->setContentInset({topRowHeight + sidebarBarSpacing, 0, sidebarBarSpacing, 0});
        outline_->setSelectionHandler([this, weak = std::weak_ptr(owner)](const OutlineView::Path &path) {
            if (const auto controller = weak.lock()) {
                controller->chooseFromSidebar(tabAt(path));
            }
        });
        outline_->setExpansionHandler([this](const OutlineView::Path &path, bool expanded) {
            const auto &identifier = tabAt(path)->identifier();
            if (expanded) {
                collapsed_.erase(identifier);
            } else {
                collapsed_.insert(identifier);
            }
            select(selected_);
        });
        content_->addSubview(outline_);
        bar_ = std::make_shared<NavigationBar>();
        const auto item = std::make_shared<NavigationItem>();
        bar_->setItems({item});
        content_->addSubview(bar_);
        close_ = std::make_shared<BarButtonItem>("", [weak = std::weak_ptr(owner)] {
            if (const auto controller = weak.lock()) {
                controller->toggleSidebar();
            }
        });
        item->setRightBarButtonItem(close_);
        updateIdiom();
    }

    double cornerRadius() const {
        return content_->layer()->cornerRadius();
    }

    void setCornerRadius(double radius) {
        background_->setContinuousCornerRadius(radius);
        content_->layer()->setCornerRadius(radius);
    }

    const std::shared_ptr<View> &content() const {
        return content_;
    }

    // Whether it has the material of a sidebar at the edge, and not that of a panel over the page.
    bool isFlat() const {
        return flat_;
    }

    void setTabs(const std::vector<std::shared_ptr<Tab>> &tabs) {
        tabs_.clear();
        std::vector<OutlineNode> nodes;
        for (const auto &tab : tabs) {
            if (tab->isHidden()) {
                continue;
            }
            const auto nodeOf = [](const Tab &shown) {
                return OutlineNode{
                    .title = shown.title(), .image = shown.image(), .badge = shown.badgeValue().value_or("")
                };
            };
            auto node = nodeOf(*tab);
            Entry entry{tab, {}};
            if (const auto group = std::dynamic_pointer_cast<TabGroup>(tab)) {
                for (const auto &child : group->children()) {
                    if (!child->isHidden()) {
                        node.children.push_back(nodeOf(*child));
                        entry.children.push_back(child);
                    }
                }
                // The title of a group is a header.
                node.image = nullptr;
                node.isGroup = true;
                node.isExpanded = !collapsed_.contains(tab->identifier());
            }
            // The search is with the tabs above the groups.
            const auto place = std::dynamic_pointer_cast<SearchTab>(tab)
                                   ? std::ranges::find(nodes, true, &OutlineNode::isGroup) - nodes.begin()
                                   : static_cast<std::ptrdiff_t>(nodes.size());
            nodes.insert(nodes.begin() + place, std::move(node));
            tabs_.insert(tabs_.begin() + place, std::move(entry));
        }
        outline_->setNodes(std::move(nodes));
        select(selected_);
    }

    void select(const std::shared_ptr<Tab> &tab) {
        selected_ = tab;
        std::optional<OutlineView::Path> path;
        for (size_t index = 0; index < tabs_.size(); ++index) {
            const auto &[top, children] = tabs_[index];
            const auto child = std::ranges::find(children, tab);
            if (top == tab) {
                path = OutlineView::Path{index};
            } else if (child != children.end()) {
                path = OutlineView::Path{index, static_cast<size_t>(child - children.begin())};
            }
        }
        outline_->setSelectedNode(path);
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const ipr::Rect frame{0, 0, bounds().size.width, bounds().size.height};
        background_->setFrame(frame);
        content_->setFrame(frame);
        const bool rtl = effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const double leading = flat_ ? tabletSidebarOutset : 0;
        outline_->setFrame({rtl ? 0 : leading, 0, frame.size.width - leading, frame.size.height});
        bar_->setFrame(
            {rtl ? sidebarBarTrailing : 0,
             safeAreaInsets().top,
             std::max(0.0, frame.size.width - sidebarBarTrailing),
             topRowHeight}
        );
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        if (close_ && previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom) {
            updateIdiom();
        }
    }

    private:
    void updateIdiom() {
        const bool pad = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Pad;
        if (pad) {
            outline_->setDirectionalLayoutMargins({0, 16, 0, 16});
        }
        if (!background_ || pad != flat_) {
            flat_ = pad;
            if (const auto previous = std::exchange(background_, nullptr)) {
                previous->removeFromSuperview();
            }
            background_ = pad ? detail::makeSidebarMaterial()
                              : std::make_shared<VisualEffectView>(
                                    GlassEffect::effectWithStyle(GlassEffectStyle::Regular)
                                );
            background_->setContinuousCornerRadius(cornerRadius());
            insertSubview(background_, 0);
            setNeedsLayout();
        }
        close_->setImage(Image::systemNamed(pad ? "rectangle.line.horizontal.inset.top" : "sidebar.left"));
    }

    struct Entry {
        std::shared_ptr<Tab> tab;
        std::vector<std::shared_ptr<Tab>> children;
    };

    const std::shared_ptr<Tab> &tabAt(const OutlineView::Path &path) const {
        const auto &entry = tabs_.at(path.front());
        return path.size() > 1 ? entry.children.at(path[1]) : entry.tab;
    }

    std::vector<Entry> tabs_;
    std::unordered_set<std::string> collapsed_;
    std::shared_ptr<Tab> selected_;
    std::shared_ptr<VisualEffectView> background_;
    bool flat_ = false;
    std::shared_ptr<View> content_;
    std::shared_ptr<OutlineView> outline_;
    std::shared_ptr<NavigationBar> bar_;
    std::shared_ptr<BarButtonItem> close_;
};

namespace {
std::shared_ptr<Tab> leafOf(const std::shared_ptr<Tab> &tab) {
    const auto group = std::dynamic_pointer_cast<TabGroup>(tab);
    return group ? leafOf(group->selectedChild()) : tab;
}

// Every tab, with those of the groups.
std::vector<std::shared_ptr<Tab>> allTabs(const std::vector<std::shared_ptr<Tab>> &tabs) {
    std::vector<std::shared_ptr<Tab>> result;
    for (const auto &tab : tabs) {
        result.push_back(tab);
        if (const auto group = std::dynamic_pointer_cast<TabGroup>(tab)) {
            std::ranges::move(allTabs(group->children()), std::back_inserter(result));
        }
    }
    return result;
}

void requireUniqueIdentifiers(const std::vector<std::shared_ptr<Tab>> &tabs) {
    std::unordered_set<std::string> identifiers;
    for (const auto &tab : allTabs(tabs)) {
        if (!tab || !identifiers.insert(tab->identifier()).second) {
            throw std::invalid_argument("Tab identifiers are unique");
        }
    }
}

// The first one that can be shown.
std::shared_ptr<Tab> firstLeaf(const std::vector<std::shared_ptr<Tab>> &tabs) {
    for (const auto &tab : tabs) {
        if (const auto leaf = tab->isEnabled() ? leafOf(tab) : nullptr) {
            return leaf;
        }
    }
    return nullptr;
}
} // namespace

class TabBarController::ScrollObserver final : public ScrollViewDelegate {
    public:
    explicit ScrollObserver(std::weak_ptr<TabBarController> owner) : owner_(std::move(owner)) {}

    void scrollViewDidScroll(ScrollView &scrollView) override {
        if (const auto owner = owner_.lock()) {
            owner->pageDidScroll(scrollView);
        }
    }

    private:
    std::weak_ptr<TabBarController> owner_;
};

TabBarController::TabBarController(std::vector<std::shared_ptr<Tab>> tabs) {
    // A tab finds its controller once it is owned, in loadView.
    requireUniqueIdentifiers(tabs);
    tabs_ = std::move(tabs);
    selected_ = firstLeaf(visibleTabs());
}

std::shared_ptr<SearchTab> TabBarController::searchTab() const {
    // In the bar at the top it is a tab like the others.
    if (showsBarAtTop()) {
        return nullptr;
    }
    for (const auto &tab : tabs_) {
        if (auto search = std::dynamic_pointer_cast<SearchTab>(tab); search && !search->isHidden()) {
            return search;
        }
    }
    return nullptr;
}

TabBarController::~TabBarController() = default;

std::vector<std::shared_ptr<Tab>> TabBarController::visibleTabs() const {
    std::vector<std::shared_ptr<Tab>> result;
    const auto search = searchTab();
    std::ranges::copy_if(tabs_, std::back_inserter(result), [&](const auto &tab) {
        return !tab->isHidden() && tab != search;
    });
    return result;
}

bool TabBarController::overflows() const {
    return !showsBarAtTop() && traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Compact &&
           visibleTabs().size() > maximumTabs;
}

std::vector<std::shared_ptr<Tab>> TabBarController::barTabs() const {
    auto result = visibleTabs();
    if (moreTab_) {
        result.resize(maximumTabs - 1);
        result.push_back(moreTab_);
    }
    return result;
}

std::shared_ptr<Tab> TabBarController::barTab(const std::shared_ptr<Tab> &tab) const {
    const auto top = topLevelTab(tab);
    const auto shown = barTabs();
    return !moreTab_ || std::ranges::find(shown, top) != shown.end() ? top : moreTab_;
}

void TabBarController::updateMore() {
    if (!overflows()) {
        if (const auto more = std::exchange(more_, nullptr)) {
            more->close();
        }
        moreTab_.reset();
        return;
    }
    if (!more_) {
        const auto self = std::weak_ptr(std::static_pointer_cast<TabBarController>(shared_from_this()));
        more_ = detail::MoreController::create(
            [self](const std::shared_ptr<Tab> &tab) {
                const auto controller = self.lock();
                const auto delegate = controller ? controller->delegate() : nullptr;
                if (controller && (!delegate || delegate->shouldSelectTab(*controller, tab))) {
                    controller->choose(leafOf(tab));
                }
            },
            [self] {
                if (const auto controller = self.lock()) {
                    controller->select(controller->moreTab_);
                }
            }
        );
        moreTab_ = std::make_shared<Tab>(
            "More", Image::systemNamed("ellipsis"), "more", [more = std::weak_ptr(more_)](Tab &) {
                return more.lock();
            }
        );
        moreTab_->owner_ = self;
    }
    const auto visible = visibleTabs();
    std::vector rest(visible.begin() + (maximumTabs - 1), visible.end());
    if (const auto open = more_->openTab();
        open && std::ranges::find(rest, topLevelTab(open)) == rest.end()) {
        more_->close();
    }
    more_->setTabs(std::move(rest));
}

std::shared_ptr<Tab> TabBarController::tab(std::string_view identifier) const {
    const auto tabs = allTabs(tabs_);
    const auto found = std::ranges::find(tabs, identifier, &Tab::identifier);
    return found == tabs.end() ? nullptr : *found;
}

std::shared_ptr<ViewController> TabBarController::selectedViewController() const {
    return selected_ ? selected_->viewController() : nullptr;
}

std::shared_ptr<TabBar> TabBarController::tabBar() {
    view();
    return bar_;
}

void TabBarController::loadView() {
    auto view = std::make_shared<View>();
    view->setBackgroundColor(detail::surfaceColor());
    setView(view);
}

void TabBarController::viewDidLoad() {
    ViewController::viewDidLoad();
    pageView_ = std::make_shared<View>();
    view()->addSubview(pageView_);
    bar_ = std::make_shared<TabBar>();
    bar_->setDelegate(std::shared_ptr<TabBarDelegate>(shared_from_this(), this));
    bar_->setMinimizationChanged([this] { layoutBars(); });
    view()->addSubview(bar_);
    if (const auto accessory = std::exchange(accessory_, nullptr)) {
        setBottomAccessory(accessory);
    }
    tabsChanged();
}

void TabBarController::setTabs(std::vector<std::shared_ptr<Tab>> tabs) {
    requireUniqueIdentifiers(tabs);
    const auto previous = std::exchange(tabs_, std::move(tabs));
    const auto current = allTabs(tabs_);
    for (const auto &tab : allTabs(previous)) {
        if (std::ranges::find(current, tab) == current.end()) {
            tab->owner_.reset();
        }
    }
    tabsChanged();
}

void TabBarController::tabsChanged() {
    const auto owner = std::static_pointer_cast<TabBarController>(shared_from_this());
    for (const auto &tab : allTabs(tabs_)) {
        tab->owner_ = owner;
    }
    const auto visible = visibleTabs();
    auto selected = selected_;
    const bool lists = selected && selected == moreTab_ && overflows();
    if (!selected || !selected->isEnabled() || selected->isHidden() ||
        (!lists && std::ranges::find(visible, topLevelTab(selected)) == visible.end() &&
         selected != searchTab())) {
        selected = firstLeaf(visible);
    }
    updateMore();
    updateSearchButton();
    select(selected);
    updateItems();
    updateSidebar();
    if (isViewLoaded()) {
        view()->setNeedsLayout();
    }
}

void TabBarController::updateItems() {
    if (!bar_) {
        return;
    }
    const double scale = traitCollection().displayScale;
    // At the top the bar has only the titles.
    const bool top = showsBarAtTop();
    titlesAlone_ = top;
    std::vector<TabBarItem> items;
    const auto shown = barTabs();
    for (const auto &tab : shown) {
        TabBarItem item;
        item.identifier = tab->identifier();
        item.title = tab->title();
        const auto alone = std::dynamic_pointer_cast<SearchTab>(tab) ? tab->image() : nullptr;
        const auto draw = [&](bool selected) {
            return top ? detail::topTabItemContent(alone, tab->title(), selected, scale)
                       : detail::tabItemContent(tab->image(), tab->title(), selected, scale);
        };
        item.content = draw(false);
        item.selectedContent = draw(true);
        item.enabled = tab->isEnabled();
        item.badgeValue = shownBadge(*tab);
        item.width = top ? detail::topTabItemWidth(alone, tab->title(), scale) : 0;
        item.pinned = top && tab == shown.back() && std::dynamic_pointer_cast<SearchTab>(tab);
        if (tab->image()) {
            item.minimizedContent = detail::tabItemContent(tab->image(), {}, true, scale);
            item.largeContentImage = tab->image();
            item.imageWidth = detail::tabItemImageWidth(tab->image(), scale);
        }
        items.push_back(std::move(item));
    }
    bar_->setItems(std::move(items));
    updateBarSelection();
}

std::optional<std::string> TabBarController::shownBadge(const Tab &tab) const {
    // The titles at the top have no discs without a text.
    const auto &value = tab.badgeValue();
    return titlesAlone_ && value && value->empty() ? std::nullopt : value;
}

void TabBarController::badgeChanged(const Tab &tab) {
    const auto visible = barTabs();
    const auto found = std::ranges::find_if(visible, [&](const auto &other) { return other.get() == &tab; });
    if (bar_ && found != visible.end()) {
        bar_->setBadgeValue(static_cast<size_t>(found - visible.begin()), shownBadge(tab));
    }
    updateSidebar();
}

void TabBarController::updateBarSelection() {
    const auto visible = barTabs();
    // The bar keeps the tab that a search came from.
    const auto shown = barTab(selected_ == searchTab() ? tabBeforeSearch_.lock() : selected_);
    const auto index = std::ranges::find(visible, shown) - visible.begin();
    if (shown && index < static_cast<std::ptrdiff_t>(visible.size())) {
        bar_->setSelectedIndex(static_cast<size_t>(index));
    }
}

void TabBarController::traitCollectionDidChange(const TraitCollection &previous) {
    ViewController::traitCollectionDidChange(previous);
    // The view gets its traits before it has its parts.
    if (!bar_) {
        return;
    }
    if (showsBarAtTop() != titlesAlone_ || overflows() != static_cast<bool>(moreTab_)) {
        tabsChanged();
    } else if (previous.displayScale != traitCollection().displayScale) {
        updateItems();
    }
}

// MARK: Sidebar

bool TabBarController::adaptsToSidebar() const {
    return mode_ == TabBarControllerMode::TabSidebar &&
           traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Regular;
}

bool TabBarController::showsBarAtTop() const {
    const auto &traits = traitCollection();
    return adaptsToSidebar() || (traits.userInterfaceIdiom == UserInterfaceIdiom::Pad &&
                                 traits.horizontalSizeClass == UserInterfaceSizeClass::Regular);
}

void TabBarController::setMode(TabBarControllerMode mode) {
    if (mode != mode_) {
        mode_ = mode;
        tabsChanged();
    }
}

bool TabBarController::sidebarOverlaps() const {
    // By the page's, which has the size of the view.
    const auto size = pageView_ ? pageView_->bounds().size : ipr::Size{};
    return traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Pad && size.width < size.height;
}

bool TabBarController::isSidebarHidden() const {
    return sidebarHidden_.value_or(sidebarOverlaps());
}

void TabBarController::toggleSidebar() {
    setSidebarHidden(!isSidebarHidden(), true);
    if (const auto delegate = delegate_.lock()) {
        delegate->sidebarVisibilityDidChange(*this);
    }
}

void TabBarController::setSidebarHidden(bool hidden, bool animated) {
    const bool animates = animated && sidebar_ && isViewLoaded() && view()->window();
    if (animates) {
        // As it is, before what follows changes it within an animation.
        view()->layoutIfNeeded();
        sidebar_->layoutIfNeeded();
        bar_->layoutIfNeeded();
    }
    const bool changes = hidden != isSidebarHidden();
    sidebarHidden_ = hidden;
    if (!changes || !isViewLoaded()) {
        return;
    }
    if (!animates) {
        view()->setNeedsLayout();
        return;
    }
    if (!sidebarMorph_) {
        sidebarMorph_ = std::make_shared<detail::SidebarMorph>();
        view()->addSubview(sidebarMorph_);
    }
    const auto place = [](const View &shown) {
        const auto size = shown.bounds().size;
        return ipr::Rect{
            shown.center().x - size.width / 2, shown.center().y - size.height / 2, size.width, size.height
        };
    };
    const auto weak = std::weak_ptr(std::static_pointer_cast<TabBarController>(shared_from_this()));
    auto platter = place(*bar_->itemPlatterView());
    platter.origin.x += place(*bar_).origin.x;
    platter.origin.y += place(*bar_).origin.y;
    sidebarMorph_->setFrame(view()->bounds());
    sidebarMorph_->start(
        {platter, topBarHeight / 2, bar_->itemPlatterView()},
        {place(*sidebar_), sidebar_->cornerRadius(), sidebar_->content(), sidebar_->isFlat()},
        !hidden,
        [weak] {
            if (const auto controller = weak.lock(); controller && controller->sidebarMorph_) {
                std::exchange(controller->sidebarMorph_, nullptr)->removeFromSuperview();
                controller->layoutBars();
            }
        }
    );
    View::animateSpring(sidebarDimmingResponse, 0, 0, 0, {}, [this] {
        sidebarDimming_->setAlpha(dimsForSidebar() ? 1 : 0);
    });
    animateBars([this] { layoutBars(); });
}

bool TabBarController::dimsForSidebar() const {
    return sidebar_ && sidebarOverlaps() && !isSidebarHidden();
}

void TabBarController::updateSidebar() {
    if (!isViewLoaded()) {
        return;
    }
    if (!adaptsToSidebar()) {
        if (const auto previous = std::exchange(sidebar_, nullptr)) {
            previous->removeFromSuperview();
            std::exchange(sidebarDimming_, nullptr)->removeFromSuperview();
            bar_->setLeadingView(nullptr);
        }
        if (const auto previous = std::exchange(sidebarMorph_, nullptr)) {
            previous->removeFromSuperview();
        }
        return;
    }
    const auto self = std::static_pointer_cast<TabBarController>(shared_from_this());
    if (!sidebar_) {
        sidebarDimming_ = std::make_shared<View>();
        sidebarDimming_->setBackgroundColor(Color::black().withAlphaComponent(sidebarDimming));
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(self, &TabBarController::toggleSidebar);
        sidebarDimming_->addGestureRecognizer(tap);
        view()->addSubview(sidebarDimming_);
        sidebar_ = std::make_shared<Sidebar>();
        sidebar_->install(self);
        view()->addSubview(sidebar_);
        const auto open = std::make_shared<Button>(ButtonType::System);
        ButtonConfiguration configuration;
        configuration.image = Image::systemNamed(
            "sidebar.left",
            ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium, ImageSymbolScale::Medium)
        );
        configuration.foregroundColor = Color::label();
        configuration.contentInsets = {};
        open->setConfiguration(std::move(configuration));
        open->setAction([weak = std::weak_ptr(self)](const auto &) {
            if (const auto controller = weak.lock()) {
                controller->toggleSidebar();
            }
        });
        bar_->setLeadingView(open, sidebarButtonWidth);
    }
    sidebar_->select(selected_);
    sidebar_->setTabs(tabs_);
}

std::shared_ptr<Tab> TabBarController::topLevelTab(const std::shared_ptr<Tab> &tab) const {
    for (const auto &top : tabs_) {
        const auto inside = allTabs({top});
        if (std::ranges::find(inside, tab) != inside.end()) {
            return top;
        }
    }
    return nullptr;
}

void TabBarController::chooseFromSidebar(const std::shared_ptr<Tab> &tab) {
    const auto delegate = delegate_.lock();
    if (tab->isEnabled() && (!delegate || delegate->shouldSelectTab(*this, tab))) {
        choose(tab);
        updateBarSelection();
        if (dimsForSidebar()) {
            toggleSidebar();
        }
    }
    // Back to the one that shows, if it was refused.
    if (sidebar_) {
        sidebar_->select(selected_);
    }
}

void TabBarController::setSelectedTab(const std::shared_ptr<Tab> &tab) {
    const auto visible = barTabs();
    const auto leaf = tab ? leafOf(tab) : nullptr;
    const auto found = leaf ? std::ranges::find(visible, barTab(leaf)) : visible.end();
    if (!leaf || !tab->isEnabled() || !leaf->isEnabled() || (found == visible.end() && leaf != searchTab())) {
        throw std::invalid_argument("The selected tab is enabled and in the bar");
    }
    select(leaf);
    if (bar_ && found != visible.end()) {
        bar_->setSelectedIndex(static_cast<size_t>(found - visible.begin()), bar_->window() != nullptr);
    }
}

void TabBarController::select(const std::shared_ptr<Tab> &tab) {
    if (tab != selected_ && std::dynamic_pointer_cast<SearchTab>(tab)) {
        tabBeforeSearch_ = selected_;
    }
    selected_ = tab;
    if (const auto group = std::dynamic_pointer_cast<TabGroup>(topLevelTab(tab))) {
        group->selectedChild_ = tab;
    }
    if (sidebar_) {
        sidebar_->select(tab);
    }
    if (!isViewLoaded()) {
        return;
    }
    const bool inMore = tab && moreTab_ && tab != searchTab() && barTab(tab) == moreTab_;
    const auto next = inMore ? moreTab_->viewController() : tab ? tab->viewController() : nullptr;
    if (next == shown_) {
        if (inMore && tab != moreTab_) {
            more_->open(tab, appearanceState() == AppearanceState::Appeared);
        } else if (inMore) {
            more_->close();
        }
        return;
    }
    const auto self = std::static_pointer_cast<ViewController>(shared_from_this());
    const auto previous = std::exchange(shown_, next);
    if (next && next->parentViewController() != self) {
        addChild(next);
        next->didMoveToParent(self);
    }
    const bool visible = appearanceState() == AppearanceState::Appeared;
    if (visible && previous) {
        previous->beginAppearanceTransition(false, false);
    }
    if (visible && next) {
        next->beginAppearanceTransition(true, false);
    }
    if (next) {
        pageView_->addSubview(next->view());
        layoutBars();
    }
    if (previous) {
        previous->view()->removeFromSuperview();
        if (visible) {
            previous->endAppearanceTransition();
        }
        const bool kept = previous == more_ || std::ranges::any_of(allTabs(tabs_), [&](const auto &tab) {
                              return tab->viewController_ == previous;
                          });
        if (!kept) {
            previous->willMoveToParent(nullptr);
            previous->removeFromParent();
        }
    }
    if (visible && next) {
        next->endAppearanceTransition();
    }
    if (inMore && tab != moreTab_) {
        more_->open(tab, false);
    }
    updateSearchButton();
    updateSearch();
    updateScrollObserver();
    updateMinimized();
    if (const auto search = std::dynamic_pointer_cast<SearchTab>(tab);
        search && search->automaticallyActivatesSearch() && search_) {
        search_->setActive(true, visible);
    }
    setNeedsStatusBarAppearanceUpdate();
}

void TabBarController::updateSearchButton() {
    if (!isViewLoaded()) {
        return;
    }
    const auto tab = searchTab();
    if (!tab) {
        if (const auto previous = std::exchange(searchButton_, nullptr)) {
            previous->removeFromSuperview();
        }
        return;
    }
    if (!searchButton_) {
        searchButton_ = std::make_shared<Button>();
        searchButton_->addAction(
            [this](const std::shared_ptr<Control> &) {
                const auto tab = searchTab();
                const auto delegate = delegate_.lock();
                if (tab && (!delegate || delegate->shouldSelectTab(*this, tab))) {
                    choose(tab);
                }
            },
            ControlEvent::TouchUpInside
        );
        view()->addSubview(searchButton_);
    }
    auto configuration = ButtonConfiguration::glass();
    if (tab->image()) {
        configuration.image = tab->image()->withConfiguration(
            ImageSymbolConfiguration::withPointSize(searchImageSize, ImageSymbolWeight::Medium)
        );
    }
    configuration.contentInsets = {};
    configuration.foregroundColor = tab == selected_ ? view()->tintColor() : Color::label();
    searchButton_->setConfiguration(std::move(configuration));
    searchButton_->setEnabled(tab->isEnabled());
}

bool TabBarController::hostsSearch(const ViewController &controller) const {
    const auto tab = searchTab();
    const auto &root = tab ? tab->viewController_ : nullptr;
    if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(root)) {
        const auto controllers = navigation->viewControllers();
        return !controllers.empty() && controllers.front().get() == &controller;
    }
    return root.get() == &controller;
}

void TabBarController::updateSearch() {
    if (!bar_) {
        return;
    }
    auto page = shown_;
    if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(page)) {
        page = navigation->topViewController();
    }
    const bool hosts = page && selected_ == searchTab() && hostsSearch(*page);
    const auto next = hosts ? page->navigationItem()->searchController() : nullptr;
    if (hosts) {
        page->navigationItem()->observe(view());
    }
    if (next == search_) {
        return;
    }
    if (const auto previous = std::exchange(search_, nullptr)) {
        previous->layout_ = nullptr;
        previous->setActive(false, false);
        previous->view()->removeFromSuperview();
        previous->removeFromParent();
        // The field closes into the button it came out of.
        const std::shared_ptr<View> field = previous->searchBar();
        const auto close = [this, field] {
            if (searchButton_) {
                field->setCenter(searchButton_->center());
                field->setBounds({0, 0, TabBar::minimizedHeight, TabBar::minimizedHeight});
                field->layoutIfNeeded();
                searchButton_->setAlpha(1);
            }
            field->setAlpha(0);
        };
        const auto weak = std::weak_ptr(std::static_pointer_cast<TabBarController>(shared_from_this()));
        animateBars(close, [weak, field](bool) {
            const auto self = weak.lock();
            if (!self || !self->search_ || self->search_->searchBar() != field) {
                field->removeFromSuperview();
            }
        });
    }
    search_ = next;
    if (!search_) {
        view()->setNeedsLayout();
        return;
    }
    page->addChild(search_);
    search_->didMoveToParent(page);
    const auto weak = std::weak_ptr(std::static_pointer_cast<TabBarController>(shared_from_this()));
    search_->layout_ = [weak] {
        if (const auto self = weak.lock()) {
            self->layoutBars();
        }
    };
    const auto &field = search_->searchBar();
    View::performWithoutAnimation([&] {
        view()->addSubview(field);
        field->setBounds({0, 0, TabBar::minimizedHeight, TabBar::minimizedHeight});
        field->setCenter(searchButton_->center());
        field->setAlpha(0);
        field->layoutIfNeeded();
    });
    animateBars([this] { layoutBars(); });
}

void TabBarController::updateScrollObserver() {
    updateEdgeElements();
    auto page = shown_;
    if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(page)) {
        page = navigation->topViewController();
    }
    const bool follows = minimizeBehavior_ == TabBarMinimizeBehavior::OnScrollDown ||
                         minimizeBehavior_ == TabBarMinimizeBehavior::OnScrollUp;
    const auto next = follows && page ? page->contentOrObservableScrollView(ScreenEdge::Bottom) : nullptr;
    const auto previous = observedScrollView_.lock();
    if (next == previous) {
        return;
    }
    if (previous) {
        previous->removeScrollObserver(scrollObserver_);
    }
    observedScrollView_ = next;
    // Every page starts with the whole bar.
    scrollsDown_ = minimizeBehavior_ == TabBarMinimizeBehavior::OnScrollUp;
    if (next) {
        if (!scrollObserver_) {
            scrollObserver_ = std::make_shared<ScrollObserver>(
                std::static_pointer_cast<TabBarController>(shared_from_this())
            );
        }
        next->addScrollObserver(scrollObserver_);
        scrollTurn_ = next->contentOffset().y;
    }
    updateMinimized();
}

void TabBarController::pageDidScroll(ScrollView &scrollView) {
    const auto inset = scrollView.adjustedContentInset();
    const double start = -inset.top_;
    const double end =
        std::max(start, scrollView.contentSize().height + inset.bottom_ - scrollView.bounds().size.height);
    // Bouncing at an end is no turn.
    const double offset = std::clamp(scrollView.contentOffset().y, start, end);
    if (offset <= start || offset >= end) {
        const bool atStart = offset <= start;
        scrollTurn_ = offset;
        // The whole bar waits at the end that the content starts from.
        if (atStart && minimizeBehavior_ == TabBarMinimizeBehavior::OnScrollDown) {
            scrollsDown_ = false;
        } else if (!atStart && minimizeBehavior_ == TabBarMinimizeBehavior::OnScrollUp) {
            scrollsDown_ = true;
        }
    } else if (scrollsDown_ ? offset > scrollTurn_ : offset < scrollTurn_) {
        scrollTurn_ = offset;
    } else if (std::abs(offset - scrollTurn_) > scrollSlop) {
        scrollsDown_ = !scrollsDown_;
        scrollTurn_ = offset;
    }
    updateMinimized();
}

void TabBarController::updateMinimized() {
    if (!bar_) {
        return;
    }
    const bool searches = selected_ && selected_ == searchTab();
    const bool scrolled =
        !showsBarAtTop() && observedScrollView_.lock() &&
        (minimizeBehavior_ == TabBarMinimizeBehavior::OnScrollDown ? scrollsDown_ : !scrollsDown_);
    const bool minimized = searches || scrolled;
    if (searches != searching_) {
        searching_ = searches;
        if (searches && accessoryInline_) {
            // The accessory goes back above the bar, which has the search beside it.
            accessoryInline_ = false;
            animateBars([this] { layoutBars(); });
        }
    }
    if (scrolled && !searches && !bar_->isMinimized()) {
        accessoryInline_ = true;
    }
    if (minimized != bar_->isMinimized()) {
        bar_->setMinimized(minimized, view()->window() != nullptr);
        updateAccessoryEnvironment();
    }
}

void TabBarController::updateAccessoryEnvironment() {
    if (accessory_) {
        TraitCollection traits;
        traits.tabAccessoryEnvironment = accessoryInline_ && bar_->isMinimized()
                                             ? TabAccessoryEnvironment::Inline
                                             : TabAccessoryEnvironment::Regular;
        accessory_->contentView()->setTraitOverrides(traits);
    }
}

void TabBarController::setTabBarMinimizeBehavior(TabBarMinimizeBehavior behavior) {
    if (behavior == minimizeBehavior_) {
        return;
    }
    minimizeBehavior_ = behavior;
    if (isViewLoaded()) {
        if (const auto previous = observedScrollView_.lock()) {
            previous->removeScrollObserver(scrollObserver_);
        }
        observedScrollView_.reset();
        updateScrollObserver();
        updateMinimized();
    }
}

void TabBarController::didSelectMinimizedBar(TabBar &) {
    if (selected_ && selected_ == searchTab()) {
        const auto visible = visibleTabs();
        auto tab = tabBeforeSearch_.lock();
        if (!tab || !tab->isEnabled() || std::ranges::find(visible, topLevelTab(tab)) == visible.end()) {
            tab = firstLeaf(visible);
        }
        const auto delegate = delegate_.lock();
        if (tab && (!delegate || delegate->shouldSelectTab(*this, tab))) {
            choose(tab);
        }
        return;
    }
    // Until the page scrolls again.
    scrollsDown_ = minimizeBehavior_ == TabBarMinimizeBehavior::OnScrollUp;
    if (const auto scrollView = observedScrollView_.lock()) {
        scrollTurn_ = scrollView->contentOffset().y;
    }
    updateMinimized();
}

std::vector<std::shared_ptr<ViewController>> TabBarController::childrenForAppearanceForwarding() const {
    return shown_ ? std::vector{shown_} : std::vector<std::shared_ptr<ViewController>>{};
}

bool TabBarController::shouldSelectItem(TabBar &, size_t index) {
    const auto delegate = delegate_.lock();
    const auto tab = tabOfItem(index);
    return tab && (!delegate || delegate->shouldSelectTab(*this, tab));
}

void TabBarController::didSelectItem(TabBar &, size_t index) {
    choose(tabOfItem(index));
}

std::shared_ptr<Tab> TabBarController::tabOfItem(size_t index) const {
    const auto tab = leafOf(barTabs().at(index));
    return tab == moreTab_ && moreTab_ && more_->openTab() ? more_->openTab() : tab;
}

void TabBarController::choose(const std::shared_ptr<Tab> &tab) {
    const auto lifetime = shared_from_this();
    const auto previous = selected_;
    if (tab == previous) {
        returnToStart();
    } else {
        select(tab);
    }
    if (const auto delegate = delegate_.lock()) {
        delegate->didSelectTab(*this, tab, previous);
    }
}

void TabBarController::returnToStart() {
    auto page = shown_;
    if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(page)) {
        if (navigation->viewControllers().size() > 1) {
            navigation->popToRootViewController(true);
            return;
        }
        page = navigation->topViewController();
    }
    if (const auto scrollView = page ? page->contentOrObservableScrollView(ScreenEdge::Top) : nullptr) {
        scrollView->scrollToTopIfPossible(true);
    }
}

void TabBarController::setTabBarHidden(bool hidden, bool animated) {
    if (hidden == barHidden_) {
        return;
    }
    barHidden_ = hidden;
    if (!isViewLoaded()) {
        return;
    }
    if (animated) {
        View::animateSpring(0.3, 0, 0, 0, {}, [this] { layoutBars(); });
    } else {
        view()->setNeedsLayout();
    }
}

void TabBarController::setBottomAccessory(std::shared_ptr<TabAccessory> accessory, bool animated) {
    accessory_ = std::move(accessory);
    if (!isViewLoaded()) {
        return;
    }
    const auto previous = std::exchange(accessoryView_, nullptr);
    if (accessory_) {
        auto glass = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
        glass->setInteractive(true);
        accessoryView_ = std::make_shared<VisualEffectView>(glass);
        accessoryView_->setContinuousCornerRadius(accessoryHeight / 2);
        accessoryView_->contentView()->setClipsToBounds(true);
        accessoryView_->contentView()->layer()->setCornerRadius(accessoryHeight / 2);
        accessoryView_->contentView()->addSubview(accessory_->contentView());
        updateAccessoryEnvironment();
        // Above the page, below the bar.
        view()->insertSubview(accessoryView_, 1);
    }
    if (!animated) {
        if (previous) {
            previous->removeFromSuperview();
        }
        view()->setNeedsLayout();
        return;
    }
    if (accessoryView_) {
        layoutBars();
        accessoryView_->setAlpha(0);
    }
    animateBars(
        [this, previous] {
            layoutBars();
            if (accessoryView_) {
                accessoryView_->setAlpha(1);
            }
            if (previous) {
                previous->setAlpha(0);
            }
        },
        [previous](bool) {
            if (previous) {
                previous->removeFromSuperview();
            }
        }
    );
}

void TabBarController::animateBars(const std::function<void()> &changes, Completion completion) {
    View::animateSpring(0.5, 0, 0, 0, {}, changes, std::move(completion));
}

void TabBarController::viewWillLayoutSubviews() {
    ViewController::viewWillLayoutSubviews();
    updateSearch();
    updateScrollObserver();
    layoutBars();
}

void TabBarController::layoutBars() {
    const auto size = view()->bounds().size;
    const auto safe = view()->safeAreaInsets();
    const ipr::Rect bounds{0, 0, size.width, size.height};
    pageView_->setFrame(bounds);
    const bool phone = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone;
    const bool rtl =
        view()->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    const double minimization = bar_->minimizationProgress();
    const double safeWidth = std::max(0.0, size.width - safe.left - safe.right);
    const double room = std::max(0.0, (phone ? size.width : safeWidth) - 2 * barMargin);
    const double searchWidth = searchButton_ ? barHeight + spacing : 0;
    const auto fitted = bar_->sizeThatFits({phone ? size.width : room - searchWidth, size.height});
    // A phone's bar of more than three tabs fills it.
    const double platterWidth = !phone ? fitted.width
                                : bar_->items().size() > 3
                                    ? room - searchWidth
                                    : std::min(room - searchWidth, 16 + 86.0 * bar_->items().size());
    // The bar and its search are together, and its accessory is as wide as both. The row grows for the search
    // field while the bar closes, and is itself again once the bar is open.
    if (search_) {
        growsForSearch_ = true;
    } else if (minimization <= 0) {
        growsForSearch_ = false;
    }
    const double contents = platterWidth + searchWidth;
    const double grown = std::max(contents, phone ? room : std::min(searchRowWidth, room));
    const auto rowWidth = [&](double fraction) {
        return growsForSearch_ ? std::lerp(contents, grown, fraction) : contents;
    };
    double width = rowWidth(minimization);
    const auto leftOf = [&](double row) {
        return (phone ? 0 : safe.left) + ((phone ? size.width : safeWidth) - row) / 2;
    };
    double left = leftOf(width);
    // From the leading edge.
    const auto place = [&](double x, double y, double itemWidth, double height) {
        itemWidth = std::max(0.0, itemWidth);
        return ipr::Rect{left + (rtl ? width - x - itemWidth : x), y, itemWidth, height};
    };

    // A phone's bar includes the safe area below it, and draws its platter from its top.
    const bool atTop = showsBarAtTop();
    const bool hidden = barHidden_ || atTop;
    // It fades in its place.
    const double presence = hidden ? 0 : 1;
    // Without a home indicator a phone's bar has the same margin below it.
    const double height =
        phone ? std::max(fitted.height, barHeight + barMargin) : barHeight + std::max(barMargin, safe.bottom);
    const double top = size.height - height;
    auto platter = place(0, top, platterWidth, phone ? height : barHeight);
    if (phone) {
        // It keeps the margins within the bar.
        platter.origin.x -= barMargin;
        platter.size.width += 2 * barMargin;
    }
    if (!atTop) {
        bar_->setFrame(platter);
    }

    constexpr double circle = TabBar::minimizedHeight;
    const double row = top + barHeight - circle;
    if (searchButton_) {
        searchButton_->setFrame(
            mix(place(width - barHeight, top, barHeight, barHeight),
                place(width - circle, row, circle, circle),
                minimization)
        );
        searchButton_->setAlpha(search_ ? 0 : presence);
        searchButton_->setUserInteractionEnabled(!hidden);
    }
    const bool searches = search_ && search_->isActive();
    bar_->setAlpha(searches ? 0 : presence);
    if (search_) {
        // At once in the row it is going to.
        const double current = std::exchange(width, rowWidth(1));
        left = leftOf(width);
        const double start = searches ? 0 : circle + spacing;
        const auto field = place(start, row, width - start, circle);
        width = current;
        left = leftOf(width);
        search_->searchBar()->setBounds({0, 0, field.size.width, field.size.height});
        search_->searchBar()->setCenter(
            {field.origin.x + field.size.width / 2, field.origin.y + field.size.height / 2}
        );
        search_->searchBar()->setAlpha(presence);
        // Along with the changes around it, if they are animated.
        search_->searchBar()->layoutIfNeeded();
    }

    double contentLeft = safe.left;
    double contentTop = safe.top;
    if (atTop) {
        const bool pad = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Pad;
        const bool sidebarShown = sidebar_ && !isSidebarHidden();
        const bool overlaps = sidebarOverlaps();
        const double row = safe.top + (pad ? 0 : (topRowHeight - topBarHeight) / 2);
        const auto fromLeading = [&](ipr::Rect frame) {
            if (rtl) {
                frame.origin.x = size.width - frame.origin.x - frame.size.width;
            }
            return frame;
        };
        // On a tablet it leaves room beside it for the page's own items.
        const double barWidth =
            pad ? std::min({fitted.width, topBarMaximumWidth, std::max(0.0, size.width - 2 * topBarMargin)})
                : std::min(fitted.width, safeWidth - 2 * barMargin);
        const double barLeft = safe.left + (safeWidth - barWidth) / 2;
        const auto navigation = std::dynamic_pointer_cast<NavigationController>(shown_);
        // An active search in its row takes its place.
        const bool away = barHidden_ || (navigation && navigation->searchTakesTopBar());
        const bool showsBar = !sidebarShown && !away;
        const double travel = barHidden_ ? topBarTravel : away ? topBarSearchTravel : 0;
        bar_->setFrame(fromLeading({barLeft, row - travel, barWidth, topBarHeight}));
        bar_->setAlpha(away ? 0 : 1);
        bar_->setUserInteractionEnabled(showsBar);
        // Its glass becomes the sidebar's.
        bar_->setHidden(sidebarShown || sidebarMorph_);
        if (sidebar_) {
            const double margin = pad ? 0 : sidebarMargin;
            const ipr::Rect panel{
                (pad ? 0 : safe.left) + margin,
                margin,
                pad ? safe.left + tabletSidebarWidth : sidebarWidth,
                std::max(0.0, size.height - 2 * margin)
            };
            sidebar_->setFrame(fromLeading(panel));
            sidebar_->setCornerRadius(pad ? 0 : sidebarRadius);
            sidebar_->setHidden(!sidebarShown || sidebarMorph_);
            sidebarDimming_->setFrame(bounds);
            sidebarDimming_->setAlpha(dimsForSidebar() ? 1 : 0);
            sidebarDimming_->setUserInteractionEnabled(dimsForSidebar());
            if (sidebarShown && !overlaps) {
                contentLeft = panel.origin.x + panel.size.width;
            }
        }
        const bool sharesRow = navigation && !navigation->isNavigationBarHidden();
        if (navigation) {
            // The title does not take the bar's place only to be covered again.
            navigation->setInlineTitleCovered(!barHidden_ && (!sidebarShown || overlaps), barWidth);
        }
        contentTop = !sidebarShown && !barHidden_ && !sharesRow ? safe.top + topRowHeight : safe.top;
    } else {
        bar_->setUserInteractionEnabled(!hidden);
        bar_->setHidden(false);
        if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(shown_)) {
            navigation->setInlineTitleCovered(false);
        }
    }

    double coverage = hidden ? size.height : top;
    if (accessoryView_) {
        // Without a bar the accessory takes its place.
        const double margin = std::max(atTop ? topAccessoryMargin : barMargin, safe.bottom);
        const double above =
            hidden ? size.height - margin - accessoryHeight : top - spacing - accessoryHeight;
        if (atTop) {
            // As wide as what it has.
            const double own = accessory_->contentView()->sizeThatFits({room, accessoryHeight}).width;
            width = std::clamp(own > 0 ? own : topAccessoryWidth, std::min(accessoryHeight, room), room);
            left = leftOf(width);
        }
        const double beside = searchButton_ ? 2 * (circle + spacing) : circle + spacing;
        const auto frame =
            mix(place(0, above, width, accessoryHeight),
                place(circle + spacing, row, width - beside, circle),
                accessoryInline_ && !hidden ? minimization : 0);
        const ipr::Rect content{0, 0, frame.size.width, frame.size.height};
        accessoryView_->setFrame(frame);
        accessoryView_->setContinuousCornerRadius(frame.size.height / 2);
        accessoryView_->contentView()->setFrame(content);
        accessoryView_->contentView()->layer()->setCornerRadius(frame.size.height / 2);
        accessory_->contentView()->setFrame(content);
        coverage = above;
    }
    if (shown_) {
        shown_->view()->setFrame(bounds);
        // The page keeps its insets while the bar is minimized, or it would move under the finger.
        shown_->setContentOverlayInsets(
            {contentTop,
             rtl ? safe.left : contentLeft,
             std::max(safe.bottom, size.height - coverage),
             rtl ? safe.right + contentLeft - safe.left : safe.right}
        );
    }
    layoutSearchResults();
    updateEdgeElements();
}

void TabBarController::updateEdgeElements() {
    std::vector<std::shared_ptr<View>> views{accessoryView_};
    if (!showsBarAtTop()) {
        views.insert(views.end(), {bar_, searchButton_});
        if (search_) {
            views.push_back(search_->searchBar());
        }
    }
    std::erase(views, nullptr);
    std::erase_if(edgeElements_, [&](const auto &elements) {
        const auto view = elements->view();
        if (view && std::ranges::find(views, view) != views.end()) {
            return false;
        }
        if (view) {
            view->removeInteraction(elements);
        }
        return true;
    });
    auto page = shown_;
    if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(page)) {
        page = navigation->topViewController();
    }
    const auto scrollView = page ? page->contentOrObservableScrollView(ScreenEdge::Bottom) : nullptr;
    for (const auto &view : views) {
        auto found = std::ranges::find_if(edgeElements_, [&](const auto &elements) {
            return elements->view() == view;
        });
        if (found == edgeElements_.end()) {
            edgeElements_.push_back(std::make_shared<ScrollEdgeElementContainerInteraction>());
            view->addInteraction(edgeElements_.back());
            found = edgeElements_.end() - 1;
        }
        (*found)->setScrollView(scrollView);
    }
}

void TabBarController::layoutSearchResults() {
    const auto page = search_ ? search_->parentViewController() : nullptr;
    // Over the page and below the navigation bar.
    const auto container = page && page->isViewLoaded() ? page->view()->superview() : nullptr;
    if (!container) {
        return;
    }
    if (search_->view()->superview() != container) {
        container->addSubview(search_->view());
    }
    search_->view()->setFrame(container->bounds());
    search_->setContentOverlayInsets(page->view()->safeAreaInsets());
}
} // namespace uiui
