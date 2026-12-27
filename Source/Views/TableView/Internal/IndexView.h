//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Control/Control.h"
#include <functional>
#include <string>
#include <vector>

namespace morphglass {
class Label;
class SelectionFeedbackGenerator;
} // namespace morphglass

namespace morphglass::detail::tableView {
// The column of letters along a table's trailing edge. Sliding over it chooses a section.
class IndexView final : public Control {
    public:
    void setTitles(std::vector<std::string> titles);

    const std::vector<std::string> &titles() const {
        return titles_;
    }

    void setColor(std::optional<Color> color);

    void setHandler(std::function<void(size_t)> handler) {
        handler_ = std::move(handler);
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    // The table does not scroll with a touch on the index.
    bool gestureRecognizerShouldBegin(const GestureRecognizer &gestureRecognizer) override;

    protected:
    // Its sections are in the table, one after the other.
    bool isAccessibilityElementByDefault() const override {
        return false;
    }

    void layoutSubviews() override;

    bool beginTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    bool continueTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    void endTracking(const std::shared_ptr<Touch> &touch, const Event &event) override;

    private:
    void choose(const std::shared_ptr<Touch> &touch);

    std::vector<std::string> titles_;
    std::vector<std::shared_ptr<Label>> labels_;
    std::shared_ptr<SelectionFeedbackGenerator> feedback_;
    std::optional<size_t> chosen_;
    std::optional<Color> color_;
    std::function<void(size_t)> handler_;
};
} // namespace morphglass::detail::tableView
