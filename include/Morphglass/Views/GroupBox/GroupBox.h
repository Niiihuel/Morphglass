//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <memory>
#include <string>

namespace morphglass {
class Label;

// A rounded box around related content, with an optional title.
class GroupBox : public View {
    public:
    static std::shared_ptr<GroupBox> create(std::string title, std::shared_ptr<View> content);

    const std::string &title() const {
        return title_;
    }

    void setTitle(std::string title);

    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    private:
    void install(std::shared_ptr<View> content);

    // The title's height and the room below it.
    double titleHeight(double width) const;

    std::string title_;
    std::shared_ptr<Label> label_;
    std::shared_ptr<View> content_;
};
} // namespace morphglass
