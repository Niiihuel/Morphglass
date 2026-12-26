//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/MeshGradientView/MeshGradientViewDemo.h"
#include "Morphglass/Views/MeshGradientView/MeshGradientView.h"
#include "Morphglass/Views/Switch/Switch.h"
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

    void setMoving(bool moving) {
        moving_ = moving;
        timestamp_.reset();
        setNeedsAnimationUpdate();
    }

    protected:
    void layoutSubviews() override {
        mesh_->setFrame(bounds());
    }

    bool advanceAnimations(double timestamp) override {
        if (!moving_) {
            return false;
        }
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
    bool moving_ = true;
};
} // namespace

std::vector<GallerySection> meshGradientViewDemoSections() {
    const auto flow = std::make_shared<Flow>();
    flow->create();
    auto moves = std::make_shared<Switch>();
    moves->setOn(true);
    moves->addAction(
        [flow](const std::shared_ptr<Control> &sender) {
            flow->setMoving(std::static_pointer_cast<Switch>(sender)->isOn());
        },
        ControlEvent::ValueChanged
    );
    auto square = MeshGradientView::create(
        2,
        2,
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {Color::systemBlue(), Color::systemPurple(), Color::systemGreen(), Color::systemYellow()}
    );
    return {
        {"Three by Three",
         {GalleryRow::card(flow, 320), GalleryRow::value("Moves", moves)},
         "Nine colored points. The ones on the edges move along them, and the one in the middle is free."},
        {"Two by Two", {GalleryRow::card(square, 160)}, "System colors, which follow the appearance."}
    };
}
