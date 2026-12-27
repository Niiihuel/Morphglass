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

    // Before the title, as large as it says: a symbol, or somebody's picture.
    const std::shared_ptr<View> &iconView() const {
        return icon_;
    }

    void setIconView(std::shared_ptr<View> icon);

    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    private:
    struct Layout {
        lightmorph::Rect icon;
        lightmorph::Rect title;
        lightmorph::Rect subtitle;
        lightmorph::Rect content;
        lightmorph::Size size;
    };

    Layout layoutForSize(lightmorph::Size size) const;

    Layout layoutBesideIcon(lightmorph::Size size) const;

    void install(std::string title, std::shared_ptr<View> content);

    std::shared_ptr<View> icon_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> subtitle_;
    std::shared_ptr<View> content_;
    std::string subtitleText_;
};
} // namespace morphglass
