//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/ContentConfiguration/ContentConfiguration.h"
#include <memory>

namespace morphglass {
// Shows any view in a list cell, between its layout margins. The cell is as tall as the view asks to be.
class HostingConfiguration final : public ContentConfiguration {
    public:
    explicit HostingConfiguration(std::shared_ptr<View> view) : view_(std::move(view)) {}

    const std::shared_ptr<View> &view() const {
        return view_;
    }

    // The room above and below the view.
    double verticalMargin = 12;
    // As tall as a row of text.
    double minimumHeight = 52;
    // Whether the view goes to the edges of the cell.
    bool ignoresMargins = false;

    std::shared_ptr<View> makeContentView() const override;

    std::shared_ptr<const ContentConfiguration> updated(const CellConfigurationState &) const override {
        return std::make_shared<HostingConfiguration>(*this);
    }

    private:
    std::shared_ptr<View> view_;
};
} // namespace morphglass
