//
//  Created by ktiays on 2026/12/5.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Menus/ContextMenuInteraction/ContextMenuInteraction.h"

namespace morphglass::detail::collectionView {
class CollectionViewContextMenuInteraction final : public ContextMenuInteraction {
    public:
    CollectionViewContextMenuInteraction();

    void cellWillBeReused(const std::shared_ptr<View> &cell);

    private:
    class Delegate;
    explicit CollectionViewContextMenuInteraction(std::shared_ptr<Delegate> delegate);

    std::shared_ptr<View> previewSourceAtLocation(lightmorph::Point location) const override;

    std::vector<std::shared_ptr<View>>
    secondaryPreviewSourcesAtLocation(lightmorph::Point location) const override;

    std::shared_ptr<Delegate> collectionDelegate_;
};
} // namespace morphglass::detail::collectionView
