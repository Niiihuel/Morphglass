//
//  Created by ktiays on 2026/9/23.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Scene/PortalLayer.h"

namespace morphglass::detail::navigationBar {
class HostedView final : public View {
    public:
    explicit HostedView(std::shared_ptr<View> source) : source_(std::move(source)) {
        portal_ = std::make_shared<lightmorph::PortalLayer>();
        portal_->setSourceLayer(source_->layer());
        layer()->addSublayer(portal_);
        setUserInteractionEnabled(false);
    }

    std::shared_ptr<View> source() const {
        return source_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override {
        return source_->sizeThatFits(available);
    }

    protected:
    void layoutSubviews() override {
        portal_->setFrame(bounds());
    }

    private:
    std::shared_ptr<View> source_;
    std::shared_ptr<lightmorph::PortalLayer> portal_;
};
} // namespace morphglass::detail::navigationBar
