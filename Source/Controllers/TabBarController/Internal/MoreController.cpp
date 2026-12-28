//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Controllers/TabBarController/Internal/MoreController.h"
#include "Morphglass/Controllers/TabBarController/Tab.h"
#include "Morphglass/Controllers/TableViewController/TableViewController.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/ListContent/ListContentConfiguration.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include <algorithm>
#include <utility>

namespace morphglass::detail {
namespace {
constexpr double rowHeight = 52;
// The images are in a column, a little lighter than the tint.
constexpr double imageMargin = 15;
constexpr double imageWidth = 23;
constexpr double imageSize = 17;
constexpr double imageAlpha = 0.8;
} // namespace

class MoreController::List final : public TableViewController {
    public:
    explicit List(std::function<void(const std::shared_ptr<Tab> &)> chosen) : chosen_(std::move(chosen)) {
        setTitle(Localization::text("More"));
    }

    void setTabs(std::vector<std::shared_ptr<Tab>> tabs) {
        tabs_ = std::move(tabs);
        if (isViewLoaded()) {
            tableView()->reloadData();
        }
    }

    size_t numberOfRowsInSection(TableView &, size_t) override {
        return tabs_.size();
    }

    std::shared_ptr<TableViewCell>
    cellForRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override {
        const auto &tab = tabs_.at(indexPath.item);
        const auto cell = tableView.dequeueReusableCell("tab", indexPath);
        auto content = cell->defaultContentConfiguration();
        content.text = tab->title();
        content.image = tab->image();
        content.directionalLayoutMargins.leading = imageMargin;
        content.axesPreservingSuperviewLayoutMargins = Axis::Neither;
        content.imageToTextPadding = imageMargin;
        content.imageProperties.reservedLayoutSize.width = imageWidth;
        content.imageProperties.preferredSymbolConfiguration = ImageSymbolConfiguration::withPointSize(
            imageSize, ImageSymbolWeight::Regular, ImageSymbolScale::Medium
        );
        content.imageProperties.tintColor = tableView.tintColor().withAlphaComponent(imageAlpha);
        if (!tab->isEnabled()) {
            content.textProperties.color = Color::tertiaryLabel();
            content.imageProperties.tintColor = Color::tertiaryLabel();
        }
        cell->setContentConfiguration(std::make_shared<ListContentConfiguration>(std::move(content)));
        cell->setAccessoryType(TableViewCellAccessoryType::DisclosureIndicator);
        return cell;
    }

    std::optional<double> heightForRowAtIndexPath(TableView &, const IndexPath &) override {
        return rowHeight;
    }

    bool shouldHighlightRowAtIndexPath(TableView &, const IndexPath &indexPath) override {
        return tabs_.at(indexPath.item)->isEnabled();
    }

    void didSelectRowAtIndexPath(TableView &tableView, const IndexPath &indexPath) override {
        const auto tab = tabs_.at(indexPath.item);
        chosen_(tab);
        if (navigationController() && navigationController()->topViewController().get() == this) {
            // It was refused.
            tableView.deselectRowAtIndexPath(indexPath, true);
        }
    }

    protected:
    void viewDidLoad() override {
        TableViewController::viewDidLoad();
        tableView()->registerCell("tab", [] { return std::make_shared<TableViewCell>(); });
    }

    private:
    std::vector<std::shared_ptr<Tab>> tabs_;
    std::function<void(const std::shared_ptr<Tab> &)> chosen_;
};

std::shared_ptr<MoreController> MoreController::create(
    std::function<void(const std::shared_ptr<Tab> &)> chosen, std::function<void()> returned
) {
    auto controller = std::make_shared<MoreController>();
    controller->list_ = std::make_shared<List>(std::move(chosen));
    controller->returned_ = std::move(returned);
    controller->setDelegate(std::shared_ptr<NavigationControllerDelegate>(controller, controller.get()));
    controller->setViewControllers({controller->list_}, false);
    return controller;
}

void MoreController::setTabs(std::vector<std::shared_ptr<Tab>> tabs) {
    list_->setTabs(std::move(tabs));
}

void MoreController::open(const std::shared_ptr<Tab> &tab, bool animated) {
    if (tab == open_ || isTransitioning()) {
        return;
    }
    close();
    std::vector<std::shared_ptr<ViewController>> pages{tab->viewController()};
    if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(pages.front())) {
        pages = navigation->viewControllers();
        navigation->setViewControllers({}, false);
    } else if (pages.front()->parentViewController()) {
        // It was shown without the list before, with more room.
        if (pages.front()->isViewLoaded()) {
            pages.front()->view()->removeFromSuperview();
        }
        pages.front()->willMoveToParent(nullptr);
        pages.front()->removeFromParent();
    }
    if (pages.empty()) {
        return;
    }
    open_ = tab;
    root_ = pages.front();
    pages.insert(pages.begin(), list_);
    setViewControllers(std::move(pages), animated);
}

void MoreController::close() {
    const auto tab = std::exchange(open_, nullptr);
    if (!tab) {
        return;
    }
    auto pages = std::vector(viewControllers().begin() + 1, viewControllers().end());
    setViewControllers({list_}, false);
    giveBack(*tab, std::move(pages));
}

void MoreController::giveBack(Tab &tab, std::vector<std::shared_ptr<ViewController>> pages) {
    if (const auto navigation = std::dynamic_pointer_cast<NavigationController>(tab.viewController())) {
        navigation->setViewControllers(std::move(pages), false);
    }
}

void MoreController::didShow(
    NavigationController &, const std::shared_ptr<ViewController> &controller, bool
) {
    if (controller == list_ && open_) {
        giveBack(*std::exchange(open_, nullptr), {root_});
        returned_();
    }
}
} // namespace morphglass::detail
