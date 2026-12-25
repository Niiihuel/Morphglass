//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "UiUi/Colors/Gradient.h"
#include "UiUi/Views/View/View.h"

namespace ipr {
class GradientLayer;
}

namespace uiui {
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
    std::shared_ptr<ipr::GradientLayer> drawing_;
};
} // namespace uiui
