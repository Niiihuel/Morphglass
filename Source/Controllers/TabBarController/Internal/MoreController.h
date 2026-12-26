//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include <functional>
#include <memory>
#include <vector>

namespace morphglass {
class Tab;
} // namespace morphglass

namespace morphglass::detail {
// The tabs without room in the bar, in a list that opens them. The pages of a tab's navigation controller
// are in this one's stack meanwhile, and it has them back afterwards.
class MoreController final : public NavigationController, public NavigationControllerDelegate {
    public:
    // Tells which row was tapped, and that the list shows again.
    static std::shared_ptr<MoreController>
    create(std::function<void(const std::shared_ptr<Tab> &)> chosen, std::function<void()> returned);

    void setTabs(std::vector<std::shared_ptr<Tab>> tabs);

    const std::shared_ptr<Tab> &openTab() const {
        return open_;
    }

    void open(const std::shared_ptr<Tab> &tab, bool animated);

    // Back to the list, at once.
    void close();

    // MARK: NavigationControllerDelegate

    void didShow(
        NavigationController &navigation, const std::shared_ptr<ViewController> &controller, bool animated
    ) override;

    private:
    class List;

    void giveBack(Tab &tab, std::vector<std::shared_ptr<ViewController>> pages);

    std::shared_ptr<List> list_;
    std::shared_ptr<Tab> open_;
    // The first of its pages.
    std::shared_ptr<ViewController> root_;
    std::function<void()> returned_;
};
} // namespace morphglass::detail
