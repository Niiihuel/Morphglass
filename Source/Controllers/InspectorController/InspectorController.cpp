//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/InspectorController/InspectorController.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <stdexcept>

namespace morphglass {
// Holds the inspector while it is in a sheet, to know when the user closes the sheet.
class InspectorController::Sheet final : public ViewController {
    public:
    explicit Sheet(InspectorController &owner) : owner_(owner) {}

    protected:
    void viewWillLayoutSubviews() override {
        ViewController::viewWillLayoutSubviews();
        const auto size = view()->bounds().size;
        for (const auto &child : children()) {
            child->view()->setFrame({0, 0, size.width, size.height});
        }
    }

    void viewDidDisappear(bool animated) override {
        ViewController::viewDidDisappear(animated);
        if (owner_.presented_ && !owner_.closingSheet_) {
            owner_.presented_ = false;
            if (owner_.changed_) {
                owner_.changed_(false);
            }
        }
    }

    private:
    InspectorController &owner_;
};

InspectorController::InspectorController(
    std::shared_ptr<ViewController> content, std::shared_ptr<ViewController> inspector
)
    : content_(std::move(content)), inspector_(std::move(inspector)) {
    if (!content_ || !inspector_) {
        throw std::invalid_argument("An inspector controller needs its content and its inspector");
    }
}

void InspectorController::loadView() {
    const auto self = std::static_pointer_cast<ViewController>(shared_from_this());
    auto view = std::make_shared<View>();
    view->setBackgroundColor(detail::surfaceColor());
    setView(view);
    addChild(content_);
    view->addSubview(content_->view());
    content_->didMoveToParent(self);
    column_ = std::make_shared<View>();
    column_->setBackgroundColor(detail::surfaceColor());
    column_->setHidden(true);
    separator_ = std::make_shared<View>();
    separator_->setBackgroundColor(Color::separator());
    column_->addSubview(separator_);
    view->addSubview(column_);
    TraitCollection compact;
    compact.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    inspector_->setTraitOverrides(compact);
}

void InspectorController::setInspectorPresented(bool presented, bool animated) {
    if (presented == presented_) {
        return;
    }
    presented_ = presented;
    updatePlacement(animated);
    if (changed_) {
        changed_(presented);
    }
}

void InspectorController::setInspectorColumnWidth(double width) {
    columnWidth_ = std::max(0.0, width);
    if (isViewLoaded()) {
        view()->setNeedsLayout();
    }
}

void InspectorController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    // A sheet needs a window.
    updatePlacement(false);
}

void InspectorController::traitCollectionDidChange(const TraitCollection &previous) {
    ViewController::traitCollectionDidChange(previous);
    if (previous.horizontalSizeClass != traitCollection().horizontalSizeClass) {
        updatePlacement(false);
    }
}

void InspectorController::updatePlacement(bool animated) {
    if (!isViewLoaded() || !view()->window()) {
        return;
    }
    const bool compact = traitCollection().horizontalSizeClass == UserInterfaceSizeClass::Compact;
    if (columnShown_ && (compact || !presented_)) {
        hideColumn(animated && !compact);
    }
    const bool hasSheet = sheet_ && presentedViewController() == sheet_;
    if (hasSheet && (!compact || !presented_)) {
        closingSheet_ = true;
        dismiss(animated && compact, [weak = weak_from_this()](bool) {
            if (const auto self = std::static_pointer_cast<InspectorController>(weak.lock())) {
                self->closingSheet_ = false;
                self->updatePlacement(false);
            }
        });
        return;
    }
    if (presented_ && compact && !hasSheet) {
        if (!sheet_) {
            sheet_ = std::make_shared<Sheet>(*this);
            sheet_->sheetPresentationController()->setDetents(
                {SheetPresentationController::Detent::medium(), SheetPresentationController::Detent::large()}
            );
        }
        moveInspector(sheet_, sheet_->view());
        present(sheet_, animated);
    } else if (presented_ && !compact && !columnShown_) {
        moveInspector(std::static_pointer_cast<ViewController>(shared_from_this()), column_);
        column_->setHidden(false);
        // From beyond the edge.
        View::performWithoutAnimation([this] { layoutColumns(); });
        columnShown_ = true;
        if (animated) {
            View::animateSpring(0.4, 0, 0, 0, {}, [this] { layoutColumns(); });
        } else {
            layoutColumns();
        }
    }
}

void InspectorController::moveInspector(
    const std::shared_ptr<ViewController> &parent, const std::shared_ptr<View> &container
) {
    if (inspector_->parentViewController() == parent) {
        return;
    }
    if (inspector_->parentViewController()) {
        inspector_->willMoveToParent(nullptr);
        inspector_->view()->removeFromSuperview();
        inspector_->removeFromParent();
    }
    if (parent) {
        parent->addChild(inspector_);
        container->insertSubview(inspector_->view(), 0);
        inspector_->didMoveToParent(parent);
    }
}

void InspectorController::hideColumn(bool animated) {
    columnShown_ = false;
    const auto finish = [weak = weak_from_this()](bool) {
        const auto self = std::static_pointer_cast<InspectorController>(weak.lock());
        if (self && !self->columnShown_ && self->inspector_->parentViewController() == self) {
            self->moveInspector(nullptr, nullptr);
            self->column_->setHidden(true);
        }
    };
    if (animated) {
        View::animateSpring(0.4, 0, 0, 0, {}, [this] { layoutColumns(); }, finish);
    } else {
        layoutColumns();
        finish(true);
    }
}

void InspectorController::viewWillLayoutSubviews() {
    ViewController::viewWillLayoutSubviews();
    layoutColumns();
}

void InspectorController::layoutColumns() {
    // The columns go by where their own animation ends.
    const auto size = detail::ViewAnimationState::finalBounds(*view()).size;
    const double width = std::min(columnWidth_, size.width);
    const double shown = columnShown_ ? width : 0;
    const bool reversed =
        view()->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    content_->view()->setFrame({reversed ? shown : 0, 0, size.width - shown, size.height});
    if (!column_->isHidden()) {
        const double hairline = 1 / std::max(1.0, traitCollection().displayScale);
        // Outside it is moved by a transform: a view beyond the edge would have a safe area there, and
        // shrink.
        column_->setBounds({0, 0, width, size.height});
        column_->setCenter({reversed ? width / 2 : size.width - width / 2, size.height / 2});
        const double hidden = reversed ? shown - width : width - shown;
        column_->setTransform(lightmorph::Transform3D::translation(hidden, 0));
        separator_->setFrame({reversed ? width - hairline : 0, 0, hairline, size.height});
        if (inspector_->parentViewController().get() == this) {
            inspector_->view()->setFrame({reversed ? 0 : hairline, 0, width - hairline, size.height});
        }
        column_->layoutIfNeeded();
    }
    // What is inside moves with them.
    content_->view()->layoutIfNeeded();
}
} // namespace morphglass
