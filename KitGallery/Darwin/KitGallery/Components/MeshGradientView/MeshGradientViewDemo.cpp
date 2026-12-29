//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/MeshGradientView/MeshGradientViewDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Views/MeshGradientView/MeshGradientView.h"
#include <cmath>
#include <optional>

using namespace morphglass;

namespace {
// Moves the middle of a mesh without rest.
class Flow final : public View {
    public:
    void create() {
        mesh_ = MeshGradientView::create(
            3,
            3,
            points(0),
            {Color(0.36f, 0.12f, 0.75f),
             Color(0.12f, 0.3f, 0.95f),
             Color(0.1f, 0.65f, 0.95f),
             Color(0.95f, 0.25f, 0.6f),
             Color(1, 0.75f, 0.65f),
             Color(0.25f, 0.55f, 1),
             Color(1, 0.5f, 0.2f),
             Color(1, 0.35f, 0.35f),
             Color(0.6f, 0.3f, 0.95f)}
        );
        addSubview(mesh_);
        setNeedsAnimationUpdate();
    }

    protected:
    void layoutSubviews() override {
        mesh_->setFrame(bounds());
    }

    bool advanceAnimations(double timestamp) override {
        time_ += timestamp_ ? timestamp - *timestamp_ : 0;
        timestamp_ = timestamp;
        mesh_->setPoints(points(time_));
        return true;
    }

    void didMoveToWindow() override {
        View::didMoveToWindow();
        timestamp_.reset();
        setNeedsAnimationUpdate();
    }

    private:
    static std::vector<lightmorph::Point> points(double time) {
        const auto wave = [time](double speed, double phase) {
            return 0.5 + 0.28 * std::sin(time * speed + phase);
        };
        return {
            {0, 0},
            {wave(0.7, 1), 0},
            {1, 0},
            {0, wave(0.6, 2)},
            {wave(0.9, 0), wave(0.8, 4)},
            {1, wave(0.5, 5)},
            {0, 1},
            {wave(0.65, 3), 1},
            {1, 1}
        };
    }

    std::shared_ptr<MeshGradientView> mesh_;
    std::optional<double> timestamp_;
    double time_ = 0;
};
} // namespace

std::shared_ptr<ViewController> makeMeshGradientViewDemo() {
    const auto flow = std::make_shared<Flow>();
    flow->create();
    return makeGalleryStage({{.content = flow}});
}
