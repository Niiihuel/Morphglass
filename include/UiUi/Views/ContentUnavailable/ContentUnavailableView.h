//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/ContentUnavailable/ContentUnavailableConfiguration.h"
#include "UiUi/Views/StackView/StackView.h"

namespace uiui {
// Shows a content unavailable configuration in the middle of its safe area.
class ContentUnavailableView final : public View, public ContentView {
    public:
    explicit ContentUnavailableView(ContentUnavailableConfiguration configuration);

    std::shared_ptr<const ContentConfiguration> configuration() const override;

    void setConfiguration(std::shared_ptr<const ContentConfiguration> configuration) override;

    bool supportsConfiguration(const ContentConfiguration &configuration) const override;

    ipr::Size sizeThatFits(ipr::Size size) const override;

    protected:
    void layoutSubviews() override;

    void safeAreaInsetsDidChange() override;

    private:
    void rebuild();

    // The room for the content, inside the safe area and the margins.
    ipr::Rect contentArea() const;

    ContentUnavailableConfiguration configuration_;
    std::shared_ptr<StackView> stack_;
};
} // namespace uiui
