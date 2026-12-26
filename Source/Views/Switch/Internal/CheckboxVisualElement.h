//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"

namespace morphglass::detail {
// A box with a mark, and what is said of it beside.
class CheckboxVisualElement final : public View {
    public:
    enum class Mark { None, Check, Dash };

    static std::shared_ptr<CheckboxVisualElement> create();

    void setMark(Mark mark, bool animated);

    void setTitle(const std::string &title);

    // The color of the box with a mark; the tint color without one.
    void setOnTintColor(std::optional<Color> color);

    void setPressed(bool pressed);

    lightmorph::Rect boxFrame() const;

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    protected:
    void layoutSubviews() override;

    private:
    double side() const;

    void updateColors();

    std::shared_ptr<ShapeView> box_;
    std::shared_ptr<ShapeView> mark_;
    std::shared_ptr<ShapeView> press_;
    std::shared_ptr<Label> title_;
    std::optional<Color> onTintColor_;
    Mark shown_ = Mark::None;
};
} // namespace morphglass::detail
