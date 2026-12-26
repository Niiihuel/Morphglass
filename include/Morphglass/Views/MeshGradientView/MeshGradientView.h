//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Views/View/View.h"
#include <memory>
#include <optional>
#include <vector>

namespace morphglass {
// A grid of colored points with smooth colors between them. Moving the points bends the colors with them.
class MeshGradientView : public View {
    public:
    // The points go row after row, with their coordinates from 0 to 1 across the view, and so do the colors.
    static std::shared_ptr<MeshGradientView>
    create(size_t width, size_t height, std::vector<lightmorph::Point> points, std::vector<Color> colors);

    ~MeshGradientView() override;

    size_t meshWidth() const {
        return width_;
    }

    size_t meshHeight() const {
        return height_;
    }

    const std::vector<lightmorph::Point> &points() const {
        return points_;
    }

    const std::vector<Color> &colors() const {
        return colors_;
    }

    // As many as there were, or it throws.
    void setPoints(std::vector<lightmorph::Point> points, bool animated = false);

    void setColors(std::vector<Color> colors, bool animated = false);

    // How long an animated change takes, in seconds.
    void setAnimationDuration(double duration);

    // What shows where the mesh does not reach.
    void setMeshBackgroundColor(Color color);

    // Whether the colors blend smoothly across the points, and not in straight lines between them.
    void setSmoothsColors(bool smooths);

    protected:
    bool advanceAnimations(double timestamp) override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    private:
    void change(bool animated);

    void draw();

    size_t width_ = 0;
    size_t height_ = 0;
    std::vector<lightmorph::Point> points_;
    std::vector<Color> colors_;
    Color background_ = Color::clear();
    bool smooths_ = true;
    double duration_ = 0.5;
    // What shows during an animated change goes from one mesh to the next.
    std::vector<lightmorph::Point> shownPoints_;
    std::vector<lightmorph::Color> shownColors_;
    std::vector<lightmorph::Point> startPoints_;
    std::vector<lightmorph::Color> startColors_;
    double progress_ = 1;
    std::optional<double> timestamp_;
};
} // namespace morphglass
