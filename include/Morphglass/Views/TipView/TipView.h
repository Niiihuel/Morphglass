//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Tips/Tip.h"
#include "Morphglass/Views/View/View.h"

namespace morphglass {
class Button;
class ImageView;
class Label;
class ShapeView;

// A tip among the content it is about. While the tip is not available it takes no room.
class TipView : public View {
    public:
    static std::shared_ptr<TipView> create(std::shared_ptr<Tip> tip);

    ~TipView() override;

    const std::shared_ptr<Tip> &tip() const {
        return tip_;
    }

    // Whether it lies on a rounded box of its own (true by default).
    void setShowsBackground(bool shows);

    // The edge of that box with an arrow, which points at what the tip is about. None by default.
    void setArrowEdge(ScreenEdge edge);

    ScreenEdge arrowEdge() const {
        return arrowEdge_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    void tintColorDidChange() override;

    private:
    struct Row {
        std::shared_ptr<View> line;
        std::shared_ptr<Button> button;
    };

    void install(std::shared_ptr<Tip> tip);

    void updateImage();

    void updateBackground();

    // The room that the arrow takes.
    EdgeInsets arrowInsets() const;

    void statusDidChange();

    bool isShown() const;

    // Places the parts when `places`, and returns the height they take.
    double arrange(double width, bool places) const;

    std::shared_ptr<Tip> tip_;
    uint64_t handler_ = 0;
    bool displayed_ = false;
    bool showsBackground_ = true;
    ScreenEdge arrowEdge_ = ScreenEdge::None;
    // The box and its arrow.
    std::shared_ptr<ShapeView> balloon_;
    std::shared_ptr<ImageView> image_;
    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> message_;
    std::shared_ptr<Button> close_;
    std::vector<Row> rows_;
};
} // namespace morphglass
