//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class GlassEffect;
class VisualEffectView;

namespace detail::contextMenu {
class ContextMenuView;
struct ContextMenuSource;
} // namespace detail::contextMenu

namespace detail::navigationBar {
class ItemButton;
} // namespace detail::navigationBar

// A row of bar button items on floating glass. Items next to each other share their glass; a space, a title
// and an item that does not share its background separate it.
class Toolbar : public View {
    public:
    Toolbar();

    ~Toolbar() override;

    const std::vector<std::shared_ptr<BarButtonItem>> &items() const {
        return items_;
    }

    void setItems(std::vector<std::shared_ptr<BarButtonItem>> items, bool animated = false);

    // The view that shows an item, such as for a popover's source; null before the first layout.
    std::shared_ptr<View> viewForItem(const std::shared_ptr<BarButtonItem> &item) const;

    lightmorph::Size sizeThatFits(lightmorph::Size availableSize) const override;

    // Only its items take touches.
    std::shared_ptr<View> hitTest(lightmorph::Point point) override;

    protected:
    void layoutSubviews() override;

    void tintColorDidChange() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    friend class NavigationController;
    friend class BarButtonItem;

    // Its glass comes and goes in its place.
    void setShown(bool shown, bool animated);

    // The items that share a glass capsule.
    struct Group {
        std::vector<std::shared_ptr<BarButtonItem>> items;
        std::shared_ptr<VisualEffectView> glass;
        // Where the group begins and how wide it is, set by the layout.
        double width = 0;
    };

    std::shared_ptr<GlassEffect> glassFor(const BarButtonItem &item) const;

    void rebuild();

    std::shared_ptr<View> itemView(const std::shared_ptr<BarButtonItem> &item, bool inCircle);

    // The glass that holds an item's view.
    std::optional<detail::contextMenu::ContextMenuSource>
    sourceOfView(const std::shared_ptr<View> &view) const;

    bool presentMenu(
        const std::shared_ptr<BarButtonItem> &item,
        const std::shared_ptr<detail::navigationBar::ItemButton> &button
    );

    std::vector<std::shared_ptr<BarButtonItem>> items_;
    // The groups and the widths of the spaces between them, in order; a negative one is flexible.
    std::vector<Group> groups_;
    bool shown_ = true;
    // Whether it is the one of a navigation controller, whose symbols are larger.
    bool belongsToController_ = false;
    std::vector<std::pair<size_t, double>> spaces_;
    std::vector<std::pair<std::shared_ptr<BarButtonItem>, std::shared_ptr<detail::navigationBar::ItemButton>>>
        buttons_;
    std::weak_ptr<detail::contextMenu::ContextMenuView> menuView_;
};
} // namespace morphglass
