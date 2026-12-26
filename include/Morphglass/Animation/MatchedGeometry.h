//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Animation/Animation.h"
#include "Scene/Layer.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
class View;

// Views that are the same thing in different places, such as a card in a list and the same card open. One is
// seen at a time: another takes over from where that one is, both change their frame together, and one fades
// into the other. The views stay in their own superviews, where something else places them.
class MatchedGeometry : public std::enable_shared_from_this<MatchedGeometry> {
    public:
    // Hides all but one. Throws std::invalid_argument without views, or with a null one.
    static std::shared_ptr<MatchedGeometry>
    create(std::vector<std::shared_ptr<View>> views, size_t shown = 0);

    size_t shownIndex() const {
        return shown_;
    }

    // Whether the views change size on their way (true by default). Text keeps its own better.
    bool matchesSize() const {
        return matchesSize_;
    }

    void setMatchesSize(bool matches) {
        matchesSize_ = matches;
    }

    // The changes happen in the same animation, such as what else comes and goes, and may place the views
    // anew. It may be called while another one runs, and goes on from there.
    void show(
        size_t index,
        const Animation &animation = {},
        const std::function<void()> &changes = {},
        std::function<void(bool finished)> completion = {}
    );

    private:
    explicit MatchedGeometry(std::vector<std::shared_ptr<View>> views, size_t shown);

    struct Rest {
        lightmorph::Point center;
        lightmorph::Size size;
    };

    std::vector<std::weak_ptr<View>> views_;
    // Where the views that are on their way out belong.
    std::vector<std::optional<Rest>> rests_;
    size_t shown_ = 0;
    bool matchesSize_ = true;
    // The animations that began for each view: only the last one puts it away.
    std::vector<uint64_t> turns_;
};
} // namespace morphglass
