//
//  Created by ktiays on 2026/11/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/PickerView/PickerView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Feedback/SelectionFeedbackGenerator/SelectionFeedbackGenerator.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/Label/Label.h"
#include "Scene/GradientLayer.h"
#include <array>
#include <map>

namespace morphglass::detail {
// A row's view that grows inside the selection band, as the rows with a title do.
class PickerRowView : public View {
    public:
    virtual void setMagnified(bool magnified) = 0;
};

class PickerWheel final : public ScrollView, private ScrollViewDelegate {
    public:
    static std::shared_ptr<PickerWheel> create(const std::shared_ptr<PickerView> &picker, int component);

    void reload(int rows, std::optional<double> width, std::optional<double> height);

    std::optional<double> requestedWidth() const {
        return width_;
    }

    double columnWidth(double defaultWidth) const;

    double requestedHeight(double defaultHeight) const;

    void layoutWheel(lightmorph::Rect frame, double height, double bandHeight, double pickerWidth);

    int numberOfRows() const {
        return count_;
    }

    int selectedRow() const;

    void select(int row, bool animated);

    std::shared_ptr<View> customView(int row) const;

    std::optional<AccessibilityRange> accessibilityRange() const override;

    void adjustAccessibilityValue(double value) override;

    protected:
    bool isAccessibilityElementByDefault() const override {
        return true;
    }

    // Of its rows only the selected one says something, and it is the value.
    std::string defaultAccessibilityLabel() const override {
        return {};
    }

    std::string defaultAccessibilityValue() const override;

    AccessibilityTraits defaultAccessibilityTraits() const override {
        return AccessibilityTraits::Adjustable;
    }

    private:
    struct Row {
        std::shared_ptr<View> holder_;
        std::shared_ptr<View> custom_;
        std::shared_ptr<Label> label_;
        bool fillsRow_ = false;
    };

    struct Region {
        std::shared_ptr<View> clip_;
        std::shared_ptr<lightmorph::GradientLayer> mask_;
        std::map<int, Row> rows_;
        std::vector<Row> reusable_;
    };

    std::weak_ptr<PickerView> picker_;
    int component_ = 0;
    int count_ = 0;
    int selection_ = 0;
    int lastTick_ = -1;
    // The row that a mouse wheel turns to.
    std::optional<int> notchTarget_;
    bool userScrolling_ = false;
    bool configuring_ = false;
    std::optional<double> width_;
    std::optional<double> height_;
    double rowHeight_ = 0;
    double bandHeight_ = 0;
    double pickerWidth_ = 0;
    std::array<Region, 3> regions_;
    std::shared_ptr<SelectionFeedbackGenerator> feedback_;

    void updateRows();
    void placeRows();

    void configureRow(Row &row, int index, bool center);

    void tapped(TapGestureRecognizer &tap);

    void notched(PanGestureRecognizer &pan);

    // Turns the wheel to the nearest row and selects it.
    void settle();

    int nearestRow(double offset) const;

    void finishSelection();

    void sendSelection();

    void scrollViewDidScroll(ScrollView &) override;

    void scrollViewWillBeginDragging(ScrollView &) override;

    void scrollViewWillEndDragging(ScrollView &, lightmorph::Point, lightmorph::Point &target) override;

    void scrollViewDidEndDragging(ScrollView &, bool decelerates) override;

    void scrollViewDidEndDecelerating(ScrollView &) override;

    void scrollViewDidEndScrollingAnimation(ScrollView &) override;
};
} // namespace morphglass::detail
