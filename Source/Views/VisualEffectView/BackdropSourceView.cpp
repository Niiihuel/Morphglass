//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Scene/BackdropLayer.h"

namespace morphglass {

std::shared_ptr<BackdropSourceView> BackdropSourceView::create(const std::string &groupName) {
    std::shared_ptr<BackdropSourceView> view(new BackdropSourceView());
    view->setUserInteractionEnabled(false);
    // The eraser has to reach what the window draws into.
    view->layer()->setAllowsGroupBlending(false);
    view->addSubview(view->contentView_);
    // A group is of one scale: these are all that glass and the system materials choose. One that nothing
    // else joins is not captured.
    for (const double scale : {0.125, 0.25, 1.0 / 3.0, 0.5, 1.0}) {
        const auto capture = std::make_shared<lightmorph::BackdropLayer>();
        capture->setGroupName(groupName);
        capture->setCaptureOnly(true);
        capture->setScale(scale);
        view->captures_->layer()->addSublayer(capture);
    }
    view->addSubview(view->captures_);
    view->eraser_->setBackgroundColor(Color::black());
    view->eraser_->layer()->setCompositingMode(lightmorph::CompositingMode::DestinationOut);
    view->addSubview(view->eraser_);
    return view;
}

void BackdropSourceView::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    for (const auto &view : subviews()) {
        view->setFrame({0, 0, size.width, size.height});
    }
    for (const auto &capture : captures_->layer()->sublayers()) {
        capture->setFrame({0, 0, size.width, size.height});
    }
}

} // namespace morphglass
