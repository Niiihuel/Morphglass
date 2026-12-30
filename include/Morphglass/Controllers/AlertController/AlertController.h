//
//  Created by ktiays on 2026/11/11.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
class AlertController;
class TextField;

namespace detail::alert {
class AlertView;
class AlertPresentationController;
class AlertTransitioningDelegate;
} // namespace detail::alert

// A button action of an alert, paired with its handler.
class AlertAction {
    public:
    // Visual and semantic role of an alert action.
    enum class Style { Default, Cancel, Destructive };

    using Handler = std::function<void(AlertAction &)>;

    static std::shared_ptr<AlertAction> create(std::string title, Style style, Handler handler = {});

    const std::string &title() const {
        return title_;
    }

    Style style() const {
        return style_;
    }

    bool isEnabled() const {
        return enabled_;
    }

    void setEnabled(bool enabled);

    private:
    friend class AlertController;
    friend class detail::alert::AlertView;

    AlertAction(std::string title, Style style, Handler handler)
        : title_(std::move(title)), style_(style), handler_(std::move(handler)) {}

    std::string title_;
    Style style_;
    Handler handler_;
    bool enabled_ = true;
    std::weak_ptr<AlertController> controller_;
};

// A dialog in the middle, or an action sheet: a popover without its cancel action when its
// `popoverPresentationController` has a source view, and otherwise a dialog too. An action's handler runs
// once, after dismissal.
class AlertController final : public ViewController {
    friend class AlertAction;

    public:
    // Presentation style of an alert controller.
    enum class Style { ActionSheet, Alert };

    static std::shared_ptr<AlertController>
    create(std::string title, std::string message, Style style = Style::Alert);

    ~AlertController() override;

    Style preferredStyle() const {
        return style_;
    }

    const std::string &message() const {
        return message_;
    }

    void setMessage(std::string message);

    // An alert can have several fields. Return advances to the next field or chooses the
    // preferred action. An action sheet cannot host a text field.
    std::shared_ptr<TextField>
    addTextField(std::function<void(const std::shared_ptr<TextField> &)> configure = {});

    const std::vector<std::shared_ptr<TextField>> &textFields() const {
        return textFields_;
    }

    // Adds an action to the alert; at most one cancel action is allowed.
    void addAction(const std::shared_ptr<AlertAction> &action);

    const std::vector<std::shared_ptr<AlertAction>> &actions() const {
        return actions_;
    }

    // Marks one of the actions as preferred, drawn filled with the tint colour.
    void setPreferredAction(const std::shared_ptr<AlertAction> &action);

    std::shared_ptr<AlertAction> preferredAction() const {
        return preferredAction_;
    }

    bool canBecomeFirstResponder() const override {
        return true;
    }

    bool handleKeyEvent(const KeyEvent &event) override;

    // The preferred action, or the first one that destroys nothing. The first field, if it has one.
    std::shared_ptr<View> preferredFocusedView() override;

    protected:
    void loadView() override;

    void viewWillAppear(bool animated) override;

    void viewDidAppear(bool animated) override;

    void viewWillDisappear(bool animated) override;

    private:
    friend class detail::alert::AlertView;
    friend class detail::alert::AlertPresentationController;
    friend class PopoverPresentationController;
    friend class SearchController;
    friend class TextView;

    AlertController(std::string title, std::string message, Style style);

    // The presenting controller dismisses the alert, and the action's handler runs in the dismissal's
    // completion.
    void dismissAnimated(bool animated, const std::shared_ptr<AlertAction> &triggeringAction);

    void contentChanged();

    // Whether it comes out of a source view.
    bool isAnchored() const;

    void cancel();

    void submit();

    std::string message_;
    Style style_;
    std::vector<std::shared_ptr<AlertAction>> actions_;
    std::vector<std::shared_ptr<TextField>> textFields_;
    std::shared_ptr<AlertAction> preferredAction_;
    std::shared_ptr<detail::alert::AlertView> alertView_;
    // Leaves the keyboard to who had it.
    std::function<void()> returnsFocus_;
    std::shared_ptr<detail::alert::AlertTransitioningDelegate> transitioningDelegate_;
    bool dismissing_ = false;
};
} // namespace morphglass
