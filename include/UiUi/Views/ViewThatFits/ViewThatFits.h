//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/View/View.h"
#include <memory>
#include <vector>

namespace uiui {
// Shows the first of its views that fits in the room there is, and the last one if none does.
class ViewThatFits : public View {
    public:
    enum class Axes { Horizontal = 1, Vertical = 2, Both = 3 };

    // From the one that takes most room to the one that takes least.
    static std::shared_ptr<ViewThatFits>
    create(std::vector<std::shared_ptr<View>> views, Axes axes = Axes::Both);

    const std::vector<std::shared_ptr<View>> &views() const {
        return views_;
    }

    // Null before the first layout.
    const std::shared_ptr<View> &visibleView() const {
        return visible_;
    }

    ipr::Size sizeThatFits(ipr::Size size) const override;

    protected:
    void layoutSubviews() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    private:
    std::shared_ptr<View> viewForSize(ipr::Size size) const;

    std::vector<std::shared_ptr<View>> views_;
    std::shared_ptr<View> visible_;
    Axes axes_ = Axes::Both;
};
} // namespace uiui
