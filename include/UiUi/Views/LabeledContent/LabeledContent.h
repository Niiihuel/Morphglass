//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Views/View/View.h"
#include <memory>
#include <string>

namespace uiui {
class Label;

// A label at the leading edge and what it names at the trailing one, or below when both do not fit in a line.
class LabeledContent : public View {
    public:
    static std::shared_ptr<LabeledContent> create(std::string title, std::shared_ptr<View> content);

    // With text as the content.
    static std::shared_ptr<LabeledContent> create(std::string title, std::string value);

    const std::shared_ptr<Label> &titleLabel() const {
        return title_;
    }

    // Below the title, in the secondary color.
    const std::string &subtitle() const {
        return subtitleText_;
    }

    void setSubtitle(std::string subtitle);

    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    ipr::Size sizeThatFits(ipr::Size size) const override;

    protected:
    void layoutSubviews() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    private:
    struct Layout {
        ipr::Rect title;
        ipr::Rect subtitle;
        ipr::Rect content;
        ipr::Size size;
    };

    Layout layoutForSize(ipr::Size size) const;

    void install(std::string title, std::shared_ptr<View> content);

    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> subtitle_;
    std::shared_ptr<View> content_;
    std::string subtitleText_;
};
} // namespace uiui
