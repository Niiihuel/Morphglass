//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/ViewController.h"
#include <functional>
#include <memory>

namespace morphglass {
// Shows the details of its content in a column beside it, or in a sheet where the width is compact.
class InspectorController final : public ViewController {
    public:
    InspectorController(std::shared_ptr<ViewController> content, std::shared_ptr<ViewController> inspector);

    const std::shared_ptr<ViewController> &contentViewController() const {
        return content_;
    }

    const std::shared_ptr<ViewController> &inspectorViewController() const {
        return inspector_;
    }

    bool isInspectorPresented() const {
        return presented_;
    }

    void setInspectorPresented(bool presented, bool animated = true);

    // Also called when the user closes the sheet.
    void setInspectorPresentedChanged(std::function<void(bool)> handler) {
        changed_ = std::move(handler);
    }

    double inspectorColumnWidth() const {
        return columnWidth_;
    }

    void setInspectorColumnWidth(double width);

    protected:
    void loadView() override;

    void viewWillLayoutSubviews() override;

    void viewDidAppear(bool animated) override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    class Sheet;

    // Puts the inspector where it belongs in the current width.
    void updatePlacement(bool animated);

    // Takes the inspector out of where it is, and into a container unless it is null.
    void moveInspector(const std::shared_ptr<ViewController> &parent, const std::shared_ptr<View> &container);

    void hideColumn(bool animated);

    void layoutColumns();

    std::shared_ptr<ViewController> content_;
    std::shared_ptr<ViewController> inspector_;
    std::shared_ptr<Sheet> sheet_;
    std::shared_ptr<View> column_;
    std::shared_ptr<View> separator_;
    std::function<void(bool)> changed_;
    double columnWidth_ = 270;
    bool presented_ = false;
    bool columnShown_ = false;
    bool closingSheet_ = false;
};
} // namespace morphglass
