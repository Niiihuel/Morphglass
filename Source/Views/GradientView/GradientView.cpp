//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/GradientView/GradientView.h"
#include "Source/Colors/Internal/GradientDrawing.h"

namespace morphglass {
GradientView::GradientView(Gradient gradient)
    : gradient_(std::move(gradient)), drawing_(std::make_shared<lightmorph::GradientLayer>()) {
    setClipsToBounds(true);
    layer()->addSublayer(drawing_);
}

GradientView::~GradientView() = default;

std::shared_ptr<GradientView> GradientView::create(Gradient gradient) {
    const std::shared_ptr<GradientView> view(new GradientView(std::move(gradient)));
    view->updateData();
    return view;
}

void GradientView::setGradient(Gradient gradient) {
    const bool replaces = gradient.kind() != gradient_.kind();
    gradient_ = std::move(gradient);
    if (replaces) {
        performWithoutAnimation([&] { updateData(); });
    } else {
        updateData();
    }
}

void GradientView::updateData() {
    std::vector<double> data;
    detail::appendGradientData(data, gradient_, traitCollection());
    setAnimatableData(std::move(data));
}

void GradientView::animatableDataDidChange() {
    const auto size = bounds().size;
    const lightmorph::Rect rect{0, 0, size.width, size.height};
    detail::drawGradient(*drawing_, gradient_.kind(), animatableData(), rect, rect);
}

void GradientView::layoutSubviews() {
    View::layoutSubviews();
    animatableDataDidChange();
}

void GradientView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    if (previous.hasDifferentColorAppearance(traitCollection())) {
        performWithoutAnimation([&] { updateData(); });
    }
}
} // namespace morphglass
