//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/View/View.h"
#include <algorithm>
#include <cmath>

namespace morphglass {
namespace {
constexpr double unlimited = 1e9;

// The view belongs to whoever made the configuration, so a reused cell hands it to the next one that shows
// it.
class HostingView final : public View, public ContentView {
    public:
    HostingView() {
        setPreservesSuperviewLayoutMargins(true);
    }

    std::shared_ptr<const ContentConfiguration> configuration() const override {
        return configuration_;
    }

    bool supportsConfiguration(const ContentConfiguration &configuration) const override {
        return dynamic_cast<const HostingConfiguration *>(&configuration) != nullptr;
    }

    void setConfiguration(std::shared_ptr<const ContentConfiguration> configuration) override {
        auto next = std::dynamic_pointer_cast<const HostingConfiguration>(configuration);
        if (!next) {
            return;
        }
        const auto previous = configuration_ ? configuration_->view() : nullptr;
        if (previous && previous != next->view() && previous->superview().get() == this) {
            previous->removeFromSuperview();
        }
        configuration_ = std::move(next);
        if (const auto &view = configuration_->view(); view && view->superview().get() != this) {
            addSubview(view);
        }
        invalidateIntrinsicContentSize();
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        const double width = std::isfinite(size.width) && size.width > 0 ? size.width : bounds().size.width;
        if (!configuration_ || !configuration_->view()) {
            return {width, 0};
        }
        const auto frame = frameForSize({width, 0});
        const double height =
            std::ceil(configuration_->view()->sizeThatFits({frame.size.width, unlimited}).height);
        return {width, std::max(configuration_->minimumHeight, height + 2 * frame.origin.y)};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto view = configuration_ ? configuration_->view() : nullptr;
        if (!view || view->superview().get() != this) {
            return;
        }
        // The view lays itself out during its own animations, so it goes by where they end.
        auto frame = frameForSize(detail::ViewAnimationState::finalBounds(*this).size);
        // In the middle of a row that is taller than it needs.
        const double wanted = std::ceil(view->sizeThatFits({frame.size.width, unlimited}).height);
        if (!configuration_->ignoresMargins && wanted < frame.size.height) {
            frame.origin.y += (frame.size.height - wanted) / 2;
            frame.size.height = wanted;
        }
        frame.origin.y = std::ceil(frame.origin.y);
        view->setFrame(frame);
    }

    void subviewIntrinsicContentSizeDidChange(View &) override {
        invalidateIntrinsicContentSize();
        setNeedsLayout();
    }

    private:
    lightmorph::Rect frameForSize(lightmorph::Size size) const {
        if (configuration_->ignoresMargins) {
            return {0, 0, size.width, size.height};
        }
        auto margins = layoutMargins();
        const auto cell = std::dynamic_pointer_cast<CollectionViewListCell>(superview());
        if (cell && cell->indentationLevel() > 0) {
            // An indented view keeps the margin of the cell besides.
            const bool reversed =
                effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
            const auto side = reversed ? &EdgeInsets::right : &EdgeInsets::left;
            margins.*side = std::max(margins.*side, cell->layoutMargins().*side);
        }
        const double vertical = configuration_->verticalMargin;
        return {
            margins.left,
            vertical,
            std::max(0.0, size.width - margins.left - margins.right),
            std::max(0.0, size.height - 2 * vertical)
        };
    }

    std::shared_ptr<const HostingConfiguration> configuration_;
};
} // namespace

std::shared_ptr<View> HostingConfiguration::makeContentView() const {
    auto view = std::make_shared<HostingView>();
    view->setConfiguration(std::make_shared<HostingConfiguration>(*this));
    return view;
}
} // namespace morphglass
