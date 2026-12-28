//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Views/CollectionViewListCell/Internal/AccessoryView.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Source/Application/Internal/TelevisionMeasures.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include <algorithm>
#include <numbers>

namespace morphglass::detail::list {
namespace {
using Kind = CellAccessory::Kind;

struct Symbol {
    const char *name;
    ImageSymbolWeight weight;
    ImageSymbolScale scale;
    Color color;
};

// Default symbols and colors for standard list accessories.
std::optional<Symbol> symbol(Kind kind) {
    switch (kind) {
        case Kind::DisclosureIndicator:
            return Symbol{
                "chevron.forward",
                ImageSymbolWeight::Semibold,
                ImageSymbolScale::Small,
                Color::tertiaryLabel()
            };
        case Kind::Checkmark:
            return Symbol{
                "checkmark", ImageSymbolWeight::Semibold, ImageSymbolScale::Medium, Color::tintColor()
            };
        case Kind::Detail:
            return Symbol{
                "info.circle", ImageSymbolWeight::Regular, ImageSymbolScale::Large, Color::tintColor()
            };
        case Kind::Delete:
            return Symbol{
                "minus.circle.fill", ImageSymbolWeight::Regular, ImageSymbolScale::Large, Color::systemRed()
            };
        case Kind::Insert:
            return Symbol{
                "plus.circle.fill", ImageSymbolWeight::Regular, ImageSymbolScale::Large, Color::systemGreen()
            };
        case Kind::Reorder:
            return Symbol{
                "line.3.horizontal",
                ImageSymbolWeight::Regular,
                ImageSymbolScale::Large,
                Color::tertiaryLabel()
            };
        case Kind::Multiselect:
            return Symbol{
                "circle", ImageSymbolWeight::Regular, ImageSymbolScale::Large, Color::tertiaryLabel()
            };
        case Kind::OutlineDisclosure:
            return Symbol{
                "chevron.forward",
                ImageSymbolWeight::Semibold,
                ImageSymbolScale::Small,
                Color::secondaryLabel()
            };
        case Kind::PopUpMenu:
            return Symbol{
                "chevron.up.chevron.down",
                ImageSymbolWeight::Semibold,
                ImageSymbolScale::Small,
                Color::secondaryLabel()
            };
        case Kind::Label:
        case Kind::CustomView:
            return std::nullopt;
    }
    return std::nullopt;
}
} // namespace

void AccessoryView::configure() {
    // A custom view, such as a switch, handles its own touches.
    setUserInteractionEnabled(bool(accessory_.action) || accessory_.kind() == Kind::CustomView);
    if (accessory_.kind() == Kind::CustomView) {
        if (accessory_.view) {
            addSubview(accessory_.view);
        }
    } else if (accessory_.kind() == Kind::Label) {
        label_ = std::make_shared<Label>();
        label_->setAdjustsFontForContentSizeCategory(true);
        updateLabel();
        label_->setText(accessory_.text);
        addSubview(label_);
    } else {
        image_ = std::make_shared<ImageView>();
        addSubview(image_);
        updateImage();
    }
    if (accessory_.action) {
        auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(
            std::static_pointer_cast<AccessoryView>(shared_from_this()), &AccessoryView::performAction
        );
        addGestureRecognizer(tap);
    }
}

void AccessoryView::performAction() {
    const auto action = accessory_.action;
    if (action) {
        action();
    }
}

std::string AccessoryView::defaultAccessibilityLabel() const {
    if (accessory_.kind() == Kind::OutlineDisclosure) {
        return expanded_ ? Localization::text("Collapse") : Localization::text("Expand");
    }
    const auto image = image_ ? image_->image() : nullptr;
    return image ? image->accessibilityLabel() : View::defaultAccessibilityLabel();
}

void AccessoryView::setSelected(bool selected) {
    if (std::exchange(selected_, selected) != selected && accessory_.kind() == Kind::Multiselect) {
        updateImage();
    }
}

void AccessoryView::setEmphasized(bool emphasized) {
    if (std::exchange(emphasized_, emphasized) == emphasized) {
        return;
    }
    updateLabel();
    updateImage();
}

void AccessoryView::updateLabel() {
    if (!label_) {
        return;
    }
    const bool tv = isTelevision(traitCollection());
    label_->setFont(
        tv ? Font::preferredFont(FontTextStyle::Headline).withWeight(FontWeight::Regular)
           : Font::preferredFont(FontTextStyle::Body)
    );
    label_->setTextColor(color(tv ? Color::tertiaryLabel() : Color::secondaryLabel()));
}

Color AccessoryView::color(const Color &standard) const {
    return emphasized_ ? Color::white() : accessory_.tintColor.value_or(standard);
}

void AccessoryView::setExpanded(bool expanded) {
    expanded_ = expanded;
    turnImage();
}

void AccessoryView::turnImage() {
    if (accessory_.kind() == Kind::OutlineDisclosure) {
        const bool reversed =
            effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
        const double angle = expanded_ ? (reversed ? -1 : 1) * std::numbers::pi / 2 : 0;
        image_->setTransform(lightmorph::Transform3D::rotation(angle, 0, 0, 1));
    }
}

void AccessoryView::updateImage() {
    auto system = symbol(accessory_.kind());
    if (!image_ || !system) {
        return;
    }
    if (selected_ && accessory_.kind() == Kind::Multiselect) {
        system->name = "checkmark.circle.fill";
        system->color = Color::tintColor();
    }
    const bool tv = isTelevision(traitCollection());
    const double size =
        Font::preferredFont(tv ? FontTextStyle::Headline : FontTextStyle::Body, traitCollection())
            .pointSize();
    if (tv) {
        // As heavy as the text beside it, and as faint as what is not the text.
        system->weight = ImageSymbolWeight::Medium;
        system->scale = ImageSymbolScale::Medium;
        if (system->color == Color::tintColor() && !selected_) {
            system->color = Color::tertiaryLabel();
        }
    }
    // A forward chevron is directional: right-to-left layouts select the backward chevron glyph.
    std::string name = system->name;
    if (name == "chevron.forward" &&
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft) {
        name = "chevron.backward";
    }
    image_->setImage(
        Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, system->weight, system->scale))
    );
    image_->setTintColor(color(system->color));
    // The other direction's chevron turns the other way.
    turnImage();
    setNeedsLayout();
}

double AccessoryView::slotWidth(bool sidebar, bool table) const {
    // Resolve accessory slot width from reserved width, disclosure glyph size, intrinsic item width,
    // or the scaled standard slot width of 24 pt (28 pt in sidebars).
    const double item = sizeThatFits({0, 0}).width;
    if (accessory_.reservedLayoutWidth) {
        return *accessory_.reservedLayoutWidth;
    }
    switch (accessory_.kind()) {
        case Kind::DisclosureIndicator:
        case Kind::OutlineDisclosure:
        case Kind::PopUpMenu: {
            const auto size = sizeThatFits({0, 0});
            return table ? size.width : std::max(size.width, size.height);
        }
        case Kind::Label:
        case Kind::CustomView:
            return item;
        default: {
            const double standard =
                FontMetrics::defaultMetrics().scaledValue(sidebar ? 28 : 24, traitCollection());
            // Larger images reach out of it on both sides, but for a table's reorder control.
            return table && accessory_.kind() == Kind::Reorder ? std::max(item, standard) : standard;
        }
    }
}

lightmorph::Size AccessoryView::sizeThatFits(lightmorph::Size size) const {
    if (label_) {
        return label_->sizeThatFits({0, 0});
    }
    if (image_ && image_->image()) {
        return image_->image()->size();
    }
    if (accessory_.view) {
        return accessory_.view->sizeThatFits(size);
    }
    return {};
}

void AccessoryView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    // A view of the app's has no other size than its own: none on the way of an animation is given to it.
    const auto settled = detail::ViewAnimationState::finalBounds(*this).size;
    for (const std::shared_ptr<View> &view :
         {std::shared_ptr<View>(image_), std::shared_ptr<View>(label_), accessory_.view}) {
        if (view) {
            // It may be turned.
            view->setBounds({0, 0, settled.width, settled.height});
            view->setCenter({size.width / 2, size.height / 2});
        }
    }
}

void AccessoryView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.preferredContentSizeCategory != traitCollection().preferredContentSizeCategory ||
        previous.layoutDirection != traitCollection().layoutDirection ||
        previous.userInterfaceIdiom != traitCollection().userInterfaceIdiom) {
        updateLabel();
        updateImage();
    }
}
} // namespace morphglass::detail::list
