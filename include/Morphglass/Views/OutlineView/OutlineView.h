//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/CollectionView/CollectionView.h"
#include "Morphglass/Text/Font/Font.h"
#include "Morphglass/Views/CollectionViewList/ListLayoutAttributes.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class CollectionViewListCell;

struct OutlineNode {
    std::string title;
    std::shared_ptr<const Image> image = nullptr;
    std::string detail = {};
    std::vector<OutlineNode> children = {};
    bool isExpanded = false;
    // The title's own, or that of every row.
    std::optional<Font> font = std::nullopt;
    // Marked at its end, without being the selected node.
    bool isChecked = false;
    // At the row's end, such as a count.
    std::string badge = {};
    // On the first level, begins a section with this title.
    std::string header = {};
    // On the first level, with children: the header of a section with them, which are not indented.
    bool isGroup = false;
};

// A list of nodes whose children show below them once expanded, by tapping them.
class OutlineView : public CollectionView {
    public:
    // The indexes of a node and of its parents, from the first level.
    using Path = std::vector<size_t>;

    static std::shared_ptr<OutlineView> create(
        std::vector<OutlineNode> nodes,
        CollectionLayoutListAppearance appearance = CollectionLayoutListAppearance::InsetGrouped,
        std::optional<Color> backgroundColor = std::nullopt
    );

    explicit OutlineView(std::shared_ptr<CollectionViewLayout> layout) : CollectionView(std::move(layout)) {}

    ~OutlineView() override;

    void setNodes(std::vector<OutlineNode> nodes);

    // Throws std::out_of_range without such a node.
    const OutlineNode &node(const Path &path) const;

    // Also of a node that is not shown, because a parent is collapsed.
    void setExpanded(const Path &path, bool expanded, bool animated = false);

    // Does not call the handler. Nothing deselects, and so does a node that a collapsed parent hides.
    void setSelectedNode(const std::optional<Path> &path);

    // Called when a node without children is selected.
    void setSelectionHandler(std::function<void(const Path &)> handler);

    // Called when the user expands or collapses a node.
    void setExpansionHandler(std::function<void(const Path &, bool expanded)> handler);

    // Does nothing for a node that a collapsed parent hides.
    void scrollToNode(const Path &path, CollectionViewScrollPosition position, bool animated);

    // The node shown there. Nothing after the last one.
    std::optional<Path> nodeAtIndexPath(const IndexPath &indexPath) const;

    // The cell of a node, while it is displayed.
    std::shared_ptr<CollectionViewListCell> cellForNode(const Path &path) const;

    protected:
    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    class Content;

    std::shared_ptr<Content> outline_;
};
} // namespace morphglass
