//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/CollectionViewListCell/CellAccessory.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"

namespace morphglass::detail::list {
class AccessoryView final : public View {
    public:
    explicit AccessoryView(CellAccessory accessory) : accessory_(std::move(accessory)) {}

    const CellAccessory &accessory() const {
        return accessory_;
    }

    // Another one around the same view of the application's.
    void setAccessory(CellAccessory accessory) {
        accessory_ = std::move(accessory);
        setNeedsLayout();
    }

    // Builds the content; views cannot add subviews while they are constructed.
    void configure();

    // The width this accessory is centered in, which depends on the list.
    double slotWidth(bool sidebar, bool table) const;

    // A selection circle is filled while its cell is selected.
    void setSelected(bool selected);

    // White, on a strong color.
    void setEmphasized(bool emphasized);

    // The chevron of an outline turns down while its item is expanded.
    void setExpanded(bool expanded);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    bool accessibilityActivate() override {
        performAction();
        return bool(accessory_.action);
    }

    // One that does something is a button of its own: its press does not choose the row too.
    void touchesBegan(const Touches &touches, const Event &event) override {
        if (!accessory_.action) {
            View::touchesBegan(touches, event);
        }
    }

    protected:
    bool isAccessibilityElementByDefault() const override {
        return bool(accessory_.action);
    }

    std::string defaultAccessibilityLabel() const override;

    AccessibilityTraits defaultAccessibilityTraits() const override {
        return AccessibilityTraits::Button;
    }

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    // The accessory tap's action.
    void performAction();

    void updateImage();

    void updateLabel();

    Color color(const Color &standard) const;

    // Points the arrow of a row down while the row is open.
    void turnImage();

    CellAccessory accessory_;
    bool selected_ = false;
    bool expanded_ = false;
    bool emphasized_ = false;
    std::shared_ptr<ImageView> image_;
    std::shared_ptr<Label> label_;
};
} // namespace morphglass::detail::list
