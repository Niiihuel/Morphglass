//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Gradient.h"
#include "Morphglass/Views/View/View.h"

namespace lightmorph {
class GradientLayer;
}

namespace morphglass {
// Fills its bounds with a gradient. A new gradient of the same kind and with as many stops animates inside
// View::animate, and one of another kind replaces it at once.
class GradientView : public View {
    public:
    static std::shared_ptr<GradientView> create(Gradient gradient);

    ~GradientView() override;

    const Gradient &gradient() const {
        return gradient_;
    }

    void setGradient(Gradient gradient);

    protected:
    explicit GradientView(Gradient gradient);

    void layoutSubviews() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void animatableDataDidChange() override;

    private:
    void updateData();

    Gradient gradient_;
    std::shared_ptr<lightmorph::GradientLayer> drawing_;
};
} // namespace morphglass
