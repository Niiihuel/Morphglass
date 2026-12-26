//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/View/View.h"
#include <memory>
#include <vector>

namespace uiui {
class Button;

// Related buttons joined in one capsule, in equal parts. The group draws their background, so they keep a
// plain style.
class ControlGroup : public View {
    public:
    static std::shared_ptr<ControlGroup> create(std::vector<std::shared_ptr<Button>> buttons);

    const std::vector<std::shared_ptr<Button>> &buttons() const {
        return buttons_;
    }

    // Between buttons that draw their own background, in place of a line over the group's: it lets see what
    // is behind.
    double spacing() const {
        return spacing_;
    }

    void setSpacing(double spacing);

    ipr::Size sizeThatFits(ipr::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    void install(std::vector<std::shared_ptr<Button>> buttons);

    std::vector<std::shared_ptr<Button>> buttons_;
    std::vector<std::shared_ptr<View>> separators_;
    double spacing_ = 0;
};
} // namespace uiui
