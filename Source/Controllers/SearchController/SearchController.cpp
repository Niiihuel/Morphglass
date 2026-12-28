//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Source/Menus/ContextMenu/Internal/ContextMenuView.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"

namespace morphglass {
namespace {
// Lets touches through to the content where it shows nothing of its own.
class ContainerView final : public View {
    public:
    std::shared_ptr<View> hitTest(lightmorph::Point point) override {
        const auto hit = View::hitTest(point);
        return hit.get() == this ? nullptr : hit;
    }
};
} // namespace

std::shared_ptr<SearchController>
SearchController::create(std::shared_ptr<ViewController> searchResultsController) {
    auto controller = std::make_shared<SearchController>();
    controller->install(std::move(searchResultsController));
    return controller;
}

SearchController::~SearchController() = default;

void SearchController::install(std::shared_ptr<ViewController> results) {
    results_ = std::move(results);
    if (results_) {
        addChild(results_);
        results_->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));
    }
    bar_ = std::make_shared<SearchBar>();
    bar_->embed();
    const auto weak = std::weak_ptr(std::static_pointer_cast<SearchController>(shared_from_this()));
    bar_->field_->addAction(
        [weak](const auto &) {
            if (const auto search = weak.lock()) {
                search->setActive(true);
            }
        },
        ControlEvent::EditingDidBegin
    );
    bar_->field_->addAction(
        [weak](const auto &) {
            const auto search = weak.lock();
            if (!search || !search->joinsBar_ || search->hasQuery()) {
                return;
            }
            // A menu or an alert only borrows the keyboard. If the search ended, the items that it comes out
            // of would move.
            const auto window = search->bar_->window();
            const auto responder = window ? window->firstResponder() : nullptr;
            const auto comeBack = [weak] {
                if (const auto search = weak.lock(); search && search->active_) {
                    search->bar_->field_->becomeFirstResponder();
                }
            };
            if (const auto menu =
                    std::dynamic_pointer_cast<detail::contextMenu::ContextMenuView>(responder)) {
                menu->setReturnsFocus(comeBack);
            } else if (const auto alert = std::dynamic_pointer_cast<AlertController>(responder)) {
                alert->returnsFocus_ = comeBack;
            } else {
                search->setActive(false);
            }
        },
        ControlEvent::EditingDidEnd
    );
    const auto update = [weak](const auto &) {
        const auto search = weak.lock();
        if (!search || search->changing_) {
            return;
        }
        if (detail::isTelevision(search->bar_->traitCollection()) && search->active_ != search->hasQuery()) {
            // Its letters write in the field without editing it.
            search->setActive(!search->active_);
        } else if (search->active_) {
            search->contentDidChange(true);
        }
    };
    bar_->field_->addAction(update, ControlEvent::EditingChanged);
    bar_->scope_->addAction(update, ControlEvent::ValueChanged);
    bar_->cancel_->addAction(
        [weak](const auto &) {
            if (const auto search = weak.lock()) {
                search->setActive(false);
            }
        },
        ControlEvent::TouchUpInside
    );
}

void SearchController::loadView() {
    setView(std::make_shared<ContainerView>());
    dimming_ = std::make_shared<Control>();
    dimming_->setBackgroundColor(Color(0, 0, 0, 0.2f));
    dimming_->setAlpha(0);
    dimming_->setHidden(true);
    // The bar has a button that does the same.
    dimming_->setAccessibilityElementsHidden(true);
    dimming_->addAction(
        [weak = std::weak_ptr(std::static_pointer_cast<SearchController>(shared_from_this()))](const auto &) {
            if (const auto search = weak.lock()) {
                search->setActive(false);
            }
        },
        ControlEvent::TouchUpInside
    );
    view()->addSubview(dimming_);
    if (results_) {
        results_->view()->setHidden(true);
        view()->addSubview(results_->view());
    }
}

void SearchController::viewWillLayoutSubviews() {
    ViewController::viewWillLayoutSubviews();
    const auto bounds = view()->bounds();
    dimming_->setFrame(bounds);
    if (results_) {
        results_->view()->setFrame(bounds);
    }
}

void SearchController::setObscuresBackgroundDuringPresentation(bool obscures) {
    obscuresBackground_ = obscures;
    updateContent();
}

void SearchController::setShowsSearchResultsController(bool shows) {
    showsResults_ = shows;
    updateContent();
}

bool SearchController::hasQuery() const {
    return !bar_->text().empty() || !bar_->field_->tokens().empty();
}

void SearchController::setScopeActivation(SearchScopeActivation activation) {
    scopeActivation_ = activation;
    updateScopes(false);
}

void SearchController::updateScopes(bool animated) {
    const auto activation = scopeActivation_;
    if (activation == SearchScopeActivation::Manual || bar_->scopeButtonTitles().empty()) {
        return;
    }
    const bool begins = activation == SearchScopeActivation::OnSearchActivation ||
                        (activation == SearchScopeActivation::Automatic &&
                         bar_->traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac);
    // Those that came with the text stay without it.
    const bool shows = active_ && (begins || hasQuery() || bar_->showsScopeBar());
    if (shows == bar_->showsScopeBar()) {
        return;
    }
    bar_->displayScopes(shows, animated);
    // A search that begins or ends moves everything at once.
    if (animated && layout_ && !changing_) {
        View::animate(0.383, 0, {}, layout_);
    }
}

void SearchController::updateContent() {
    if (!isViewLoaded()) {
        return;
    }
    const bool shows = active_ && results_ && (showsResults_ || hasQuery());
    if (results_) {
        results_->view()->setHidden(!shows);
    }
    const bool dims =
        active_ && obscuresBackground_ && !shows && !detail::isTelevision(bar_->traitCollection());
    dimming_->setHidden(false);
    dimming_->setUserInteractionEnabled(dims);
    dimming_->setAlpha(dims ? 1 : 0);
}

void SearchController::contentDidChange(bool animated) {
    updateContent();
    if (const auto updater = updater_.lock()) {
        updater->updateSearchResults(*this);
    }
    // After the app, which can lay its content out: that one is not animated.
    updateScopes(animated);
}

void SearchController::setActive(bool active, bool animated) {
    if (active_ == active || changing_) {
        return;
    }
    const auto lifetime = std::static_pointer_cast<SearchController>(shared_from_this());
    const auto tell = [this](auto method) {
        if (const auto delegate = delegate_.lock()) {
            (delegate.get()->*method)(*this);
        }
    };
    changing_ = true;
    tell(
        active ? &SearchControllerDelegate::willPresentSearchController
               : &SearchControllerDelegate::willDismissSearchController
    );
    active_ = active;
    if (active) {
        if (!detail::isTelevision(bar_->traitCollection())) {
            bar_->field_->becomeFirstResponder();
        }
    } else {
        bar_->field_->resignFirstResponder();
        bar_->field_->setTokens({});
        bar_->setText({});
    }
    contentDidChange(animated);
    if (const auto window = bar_->window()) {
        const auto leave = [weak = std::weak_ptr(lifetime)] {
            if (const auto search = weak.lock()) {
                search->setActive(false);
            }
        };
        window->setKeyCommand(
            this,
            active && joinsBar_ ? KeyCommand{.key = Key::Escape, .modifiers = 0, .handler = leave}
                                : KeyCommand{}
        );
    }
    const auto change = [this] {
        updateContent();
        // The bar has its new height before it makes room in it for the way out.
        if (layout_) {
            layout_();
        }
        bar_->setShowsCancelButton(active_ && !joinsBar_, true);
    };
    const auto finish = [weak = std::weak_ptr(lifetime), active](bool) {
        const auto search = weak.lock();
        const auto delegate = search ? search->delegate_.lock() : nullptr;
        // A search that turned around on the way tells of its new end instead.
        if (delegate && search->active_ == active) {
            active ? delegate->didPresentSearchController(*search)
                   : delegate->didDismissSearchController(*search);
        }
    };
    changing_ = false;
    if (animated && bar_->window()) {
        // In the row of a navigation bar it does not go past its place.
        View::animateSpring(joinsBar_ ? 0.35 : 0.34, joinsBar_ ? 0.05 : 0.2, 0, 0, {}, change, finish);
    } else {
        View::performWithoutAnimation(change);
        finish(true);
    }
}
} // namespace morphglass
