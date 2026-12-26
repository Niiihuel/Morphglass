//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Traits/TraitCollection.h"

namespace morphglass {

enum class CellDragState { None, Lifting, Dragging };

enum class CellDropState { None, NotTargeted, Targeted };

struct CellConfigurationState {
    TraitCollection traitCollection;
    bool isDisabled = false;
    bool isHighlighted = false;
    bool isSelected = false;
    bool isFocused = false;
    bool isEditing = false;
    bool isExpanded = false;
    bool isSwiped = false;
    bool isReordering = false;
    // Whether the cell is in a sidebar's list.
    bool isInSidebar = false;
    CellDragState cellDragState = CellDragState::None;
    CellDropState cellDropState = CellDropState::None;

    // The desktop fills the item that would take a drop with a strong color, with white on it.
    bool isDesktopDropTarget() const {
        return cellDropState == CellDropState::Targeted &&
               traitCollection.userInterfaceIdiom == UserInterfaceIdiom::Mac;
    }

    // An iPad's sidebar fills the row that is selected with the tint color, with white on it.
    bool isSelectedInTabletSidebar() const {
        return isSelected && isInSidebar && traitCollection.userInterfaceIdiom == UserInterfaceIdiom::Pad;
    }

    bool operator==(const CellConfigurationState &) const = default;
};

} // namespace morphglass
