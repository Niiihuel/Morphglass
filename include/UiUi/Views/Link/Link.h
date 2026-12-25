//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/Button/Button.h"
#include <memory>
#include <string>

namespace uiui {
// A plain button that opens an address where the platform opens them, such as the browser.
class Link : public Button {
    public:
    static std::shared_ptr<Link> create(std::string title, std::string destination);

    Link();

    const std::string &destination() const {
        return destination_;
    }

    void setDestination(std::string destination) {
        destination_ = std::move(destination);
    }

    private:
    std::string destination_;
};
} // namespace uiui
