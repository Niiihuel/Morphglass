//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <string>

namespace morphglass {
class Control;
class ImageView;
class Label;

// A label that shows or hides its content when touched. In a stack view, the views below follow its size.
class DisclosureGroup : public View {
    public:
    static std::shared_ptr<DisclosureGroup> create(std::string title, std::shared_ptr<View> content);

    static std::shared_ptr<DisclosureGroup>
    create(std::shared_ptr<View> label, std::shared_ptr<View> content);

    const std::shared_ptr<View> &labelView() const {
        return label_;
    }

    const std::shared_ptr<View> &contentView() const {
        return content_;
    }

    bool isExpanded() const {
        return expanded_;
    }

    // Does not call the handler.
    void setExpanded(bool expanded, bool animated = false);

    // Called after the person opens or closes the group.
    void setExpansionHandler(std::function<void(bool expanded)> handler) {
        handler_ = std::move(handler);
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void tintColorDidChange() override;

    void didMoveToWindow() override;

    void subviewIntrinsicContentSizeDidChange(View &view) override;

    private:
    void install(std::shared_ptr<View> label, std::shared_ptr<View> content);

    void updateColors();

    double headerHeight(double width) const;

    std::shared_ptr<View> label_;
    // The label, where the group made it.
    std::shared_ptr<Label> title_;
    std::shared_ptr<View> content_;
    std::shared_ptr<Control> header_;
    std::shared_ptr<ImageView> chevron_;
    // Hides what does not fit while the group opens and closes.
    std::shared_ptr<View> clip_;
    bool expanded_ = false;
    std::function<void(bool)> handler_;
};
} // namespace morphglass
