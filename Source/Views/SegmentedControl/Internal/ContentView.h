//
//  Created by ktiays on 2026/9/22.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"

namespace morphglass::detail::segmentedControl {
class SegmentView;

// The system font at 13 points, medium when selected, or a larger one over the glass of a bar.
enum class TitleStyle { Plain, OverGlass, Mac, MacOverGlass, Television };

Font titleFont(bool selected, TitleStyle titleStyle);

// The title in the wider of its two fonts.
lightmorph::Size titleSize(const std::string &title, TitleStyle titleStyle);

class ContentView : public View {
    public:
    ContentView();

    ~ContentView() override;

    void setSegments(const std::vector<Segment> &segments, TitleStyle titleStyle);

    void layoutSegments(const std::vector<lightmorph::Rect> &frames);

    // Over the white plate of a television's focus the selected title is black.
    void setOnPlate(bool onPlate);

    // The segment views in logical order.
    const std::vector<std::shared_ptr<SegmentView>> &segmentViews() const;

    std::shared_ptr<lightmorph::Layer> contentSource() const;

    protected:
    void layoutSubviews() override;

    void didMoveToWindow() override;

    private:
    void ensureRow();

    void resetCapture();

    struct Storage;
    std::unique_ptr<Storage> storage_;
};
} // namespace morphglass::detail::segmentedControl
