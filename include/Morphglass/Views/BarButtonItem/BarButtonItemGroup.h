//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include <memory>
#include <vector>

namespace morphglass {
// Items of a navigation bar that belong together: they share their glass, apart from that of other groups,
// and where they do not fit one item stands for all.
class BarButtonItemGroup {
    public:
    // Without an action or a menu, the representative item shows the others in a menu. By default it is an
    // ellipsis. Items with a custom view are not in that menu. A group of one item only gives way to a
    // representative item of its own.
    explicit BarButtonItemGroup(
        std::vector<std::shared_ptr<BarButtonItem>> items,
        std::shared_ptr<BarButtonItem> representativeItem = nullptr
    );

    const std::vector<std::shared_ptr<BarButtonItem>> &items() const {
        return items_;
    }

    const std::shared_ptr<BarButtonItem> &representativeItem() const {
        return representative_;
    }

    bool isDisplayingRepresentativeItem() const {
        return displaysRepresentative_;
    }

    private:
    friend class NavigationBarContentView;

    std::vector<std::shared_ptr<BarButtonItem>> items_;
    std::shared_ptr<BarButtonItem> representative_;
    bool hasOwnRepresentative_ = false;
    bool displaysRepresentative_ = false;
};
} // namespace morphglass
