//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Controllers/TabBarController/TabBarController.h"
#include "Source/Controllers/TabBarController/Internal/TabItemContent.h"
#include "UiUi/Controllers/NavigationController/NavigationController.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include "UiUi/Views/VisualEffectView/VisualEffectView.h"
#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace uiui {
namespace {
// The margin of the floating bar, at its sides and below it.
constexpr double barMargin = 21;
constexpr double barHeight = 62;
constexpr double accessoryHeight = 48;
constexpr double accessorySpacing = 8;
} // namespace

TabBarController::TabBarController(std::vector<std::shared_ptr<Tab>> tabs) {
    // A tab finds its controller once it is owned, in loadView.
    std::unordered_set<std::string> identifiers;
    for (const auto &tab : tabs) {
        if (!tab || !identifiers.insert(tab->identifier()).second) {
            throw std::invalid_argument("Tab identifiers are unique");
        }
    }
    tabs_ = std::move(tabs);
    const auto visible = visibleTabs();
    const auto first = std::ranges::find_if(visible, &Tab::isEnabled);
    selected_ = first == visible.end() ? nullptr : *first;
}

TabBarController::~TabBarController() = default;

std::vector<std::shared_ptr<Tab>> TabBarController::visibleTabs() const {
    std::vector<std::shared_ptr<Tab>> result;
    std::ranges::remove_copy_if(tabs_, std::back_inserter(result), &Tab::isHidden);
    return result;
}

std::shared_ptr<Tab> TabBarController::tab(std::string_view identifier) const {
    const auto found = std::ranges::find(tabs_, identifier, &Tab::identifier);
    return found == tabs_.end() ? nullptr : *found;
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
    view->setBackgroundColor(Color::systemBackground());
    setView(view);
}

void TabBarController::viewDidLoad() {
    ViewController::viewDidLoad();
    pageView_ = std::make_shared<View>();
    view()->addSubview(pageView_);
    bar_ = std::make_shared<TabBar>();
    bar_->setDelegate(std::shared_ptr<TabBarDelegate>(shared_from_this(), this));
    view()->addSubview(bar_);
    if (const auto accessory = std::exchange(accessory_, nullptr)) {
        setBottomAccessory(accessory);
    }
    tabsChanged();
}

void TabBarController::setTabs(std::vector<std::shared_ptr<Tab>> tabs) {
    std::unordered_set<std::string> identifiers;
    for (const auto &tab : tabs) {
        if (!tab || !identifiers.insert(tab->identifier()).second) {
            throw std::invalid_argument("Tab identifiers are unique");
        }
    }
    const auto previous = std::exchange(tabs_, std::move(tabs));
    for (const auto &tab : previous) {
        if (std::ranges::find(tabs_, tab) == tabs_.end()) {
            tab->owner_.reset();
        }
    }
    tabsChanged();
}

void TabBarController::tabsChanged() {
    const auto owner = std::static_pointer_cast<TabBarController>(shared_from_this());
    for (const auto &tab : tabs_) {
        tab->owner_ = owner;
    }
    const auto visible = visibleTabs();
    auto selected = selected_;
    if (!selected || !selected->isEnabled() || std::ranges::find(visible, selected) == visible.end()) {
        const auto first = std::ranges::find_if(visible, &Tab::isEnabled);
        selected = first == visible.end() ? nullptr : *first;
    }
    select(selected);
    updateItems();
    if (isViewLoaded()) {
        view()->setNeedsLayout();
    }
}

void TabBarController::updateItems() {
    if (!bar_) {
        return;
    }
    const double scale = traitCollection().displayScale;
    const auto visible = visibleTabs();
    std::vector<TabBarItem> items;
    for (const auto &tab : visible) {
        TabBarItem item;
        item.identifier = tab->identifier();
        item.title = tab->title();
        item.content = detail::tabItemContent(tab->image(), tab->title(), false, scale);
        item.selectedContent = detail::tabItemContent(tab->image(), tab->title(), true, scale);
        item.enabled = tab->isEnabled();
        items.push_back(std::move(item));
    }
    bar_->setItems(std::move(items));
    const auto index = std::ranges::find(visible, selected_) - visible.begin();
    if (selected_ && index < static_cast<std::ptrdiff_t>(visible.size())) {
        bar_->setSelectedIndex(static_cast<size_t>(index));
    }
}

void TabBarController::traitCollectionDidChange(const TraitCollection &previous) {
    ViewController::traitCollectionDidChange(previous);
    if (previous.displayScale != traitCollection().displayScale) {
        updateItems();
    }
}

void TabBarController::setSelectedTab(const std::shared_ptr<Tab> &tab) {
    const auto visible = visibleTabs();
    const auto found = std::ranges::find(visible, tab);
    if (found == visible.end() || !tab->isEnabled()) {
        throw std::invalid_argument("The selected tab is enabled and in the bar");
    }
    select(tab);
    if (bar_) {
        bar_->setSelectedIndex(static_cast<size_t>(found - visible.begin()));
    }
}

void TabBarController::select(const std::shared_ptr<Tab> &tab) {
    selected_ = tab;
    if (!isViewLoaded()) {
        return;
    }
    const auto next = tab ? tab->viewController() : nullptr;
    if (next == shown_) {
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
        const bool kept =
            std::ranges::any_of(tabs_, [&](const auto &tab) { return tab->viewController_ == previous; });
        if (!kept) {
            previous->willMoveToParent(nullptr);
            previous->removeFromParent();
        }
    }
    if (visible && next) {
        next->endAppearanceTransition();
    }
    setNeedsStatusBarAppearanceUpdate();
}

std::vector<std::shared_ptr<ViewController>> TabBarController::childrenForAppearanceForwarding() const {
    return shown_ ? std::vector{shown_} : std::vector<std::shared_ptr<ViewController>>{};
}

bool TabBarController::shouldSelectItem(TabBar &, size_t index) {
    const auto delegate = delegate_.lock();
    return !delegate || delegate->shouldSelectTab(*this, visibleTabs().at(index));
}

void TabBarController::didSelectItem(TabBar &, size_t index) {
    const auto lifetime = shared_from_this();
    const auto previous = selected_;
    const auto tab = visibleTabs().at(index);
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
        animateBars([this] { layoutBars(); });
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
    layoutBars();
}

void TabBarController::layoutBars() {
    const auto size = view()->bounds().size;
    const auto safe = view()->safeAreaInsets();
    const ipr::Rect bounds{0, 0, size.width, size.height};
    const bool phone = traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Phone;
    const double safeWidth = std::max(0.0, size.width - safe.left - safe.right);
    const auto fitted = bar_->sizeThatFits({phone ? size.width : safeWidth - 2 * barMargin, size.height});
    // A phone's bar includes the safe area below it, and draws its platter from its top.
    const double platterTop =
        barHidden_ ? size.height
                   : size.height - (phone ? fitted.height : barHeight + std::max(barMargin, safe.bottom));
    bar_->setFrame(
        {phone ? 0 : safe.left + (safeWidth - fitted.width) / 2, platterTop, fitted.width, fitted.height}
    );
    double top = platterTop;
    if (accessoryView_) {
        // Without a bar the accessory takes its place.
        top = barHidden_ ? size.height - std::max(barMargin, safe.bottom) - accessoryHeight
                         : platterTop - accessorySpacing - accessoryHeight;
        const double width = phone ? size.width - 2 * barMargin
                                   : std::max(fitted.width, std::min(420.0, safeWidth - 2 * barMargin));
        accessoryView_->setFrame({safe.left + (safeWidth - width) / 2, top, width, accessoryHeight});
        accessoryView_->contentView()->setFrame({0, 0, width, accessoryHeight});
        accessory_->contentView()->setFrame({0, 0, width, accessoryHeight});
    }
    pageView_->setFrame(bounds);
    if (shown_) {
        shown_->view()->setFrame(bounds);
        shown_->setContentOverlayInsets(
            {safe.top, safe.left, std::max(safe.bottom, size.height - top), safe.right}
        );
    }
}
} // namespace uiui
