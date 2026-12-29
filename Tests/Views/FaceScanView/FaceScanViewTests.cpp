//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/FaceEnrollmentView/FaceEnrollmentView.h"
#include "Morphglass/Views/FaceScanView/FaceScanView.h"
#include "Scene/ShapeLayer.h"
#include <iostream>
#include <vector>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

struct Fixture : ComponentScene {
    std::shared_ptr<FaceScanView> view = FaceScanView::create();
    std::vector<bool> ends;
    std::vector<std::string> said;

    Fixture() {
        view->setFrame({100, 100, 100, 100});
        root->view()->addSubview(view);
        scene->setAccessibilityAnnouncementHandler([this](const std::string &text) { said.push_back(text); });
        advance();
    }

    void change(FaceScanState state) {
        view->setState(state, true, [this](bool finished) { ends.push_back(finished); });
    }

    const lightmorph::Layer &glyph() const {
        return *view->layer()->sublayers().front();
    }

    // The engine draws nothing of a line that it cannot prepare.
    void requireLines() const {
        for (const auto &line : glyph().sublayers()) {
            const auto topology = static_cast<const lightmorph::ShapeLayer &>(*line).topology(2);
            require(!topology || topology->ok, "A line is not drawn");
        }
    }

    // The hoops from the oldest one, the frame, the face and the check mark.
    bool shows(size_t line) const {
        const auto &layer = static_cast<const lightmorph::ShapeLayer &>(*glyph().sublayers().at(line));
        return layer.pathData() && layer.opacity() > 0;
    }

    static constexpr size_t hoop = 6;
    static constexpr size_t frame = 7;
    static constexpr size_t face = 8;
    static constexpr size_t check = 9;
};

void recognizes() {
    Fixture f;
    require(f.shows(f.frame) && f.shows(f.face) && !f.shows(f.check) && !f.shows(f.hoop), "It is not a face");
    f.change(FaceScanState::Recognized);
    f.advance(0.4);
    require(f.shows(f.hoop) && !f.shows(f.face) && !f.shows(f.frame), "Its corners do not turn");
    require(f.ends.empty(), "It ends before the check mark");
    f.advance(0.7);
    require(
        f.shows(f.check) && f.shows(f.frame) && !f.shows(f.hoop) && !f.shows(f.face), "It has no check mark"
    );
    require(f.ends == std::vector<bool>{true}, "It does not tell of its end once");
    require(f.said == std::vector<std::string>{"Recognized"}, "It does not say it");
    require(!f.view->hasPendingAnimations(), "It goes on at rest");
    f.change(FaceScanState::Idle);
    f.advance(0.4);
    require(f.shows(f.face) && !f.shows(f.check), "The face does not come back");
}

void drawsEveryMoment() {
    for (const double side : {18.0, 60.0, 147.0}) {
        Fixture f;
        f.view->setFrame({100, 100, side, side});
        for (const auto state : {FaceScanState::Recognized, FaceScanState::Idle}) {
            f.change(state);
            for (int frame = 0; frame < 66; ++frame) {
                f.advance();
                f.requireLines();
            }
        }
    }
}

void looksUntilItFinds() {
    Fixture f;
    f.change(FaceScanState::Scanning);
    require(f.ends == std::vector<bool>{true}, "Looking has an end");
    f.advance(0.5);
    require(f.glyph().opacity() < 0.7, "It does not breathe");
    f.advance(3);
    require(f.view->hasPendingAnimations(), "It gets tired");
    f.change(FaceScanState::Failed);
    f.advance(0.08);
    require(std::abs(f.glyph().position().x - 50) > 2, "It does not shake");
    f.change(FaceScanState::Recognized);
    require(f.ends == std::vector<bool>{true, false}, "What is cut short does not say so");
    f.advance(1.2);
    require(near(f.glyph().position().x, 50) && near(f.glyph().opacity(), 1), "It keeps something of before");
    // One that starts another as it ends.
    f.view->setState(FaceScanState::Failed, true, [&](bool) { f.change(FaceScanState::Scanning); });
    f.advance(1);
    require(
        f.view->state() == FaceScanState::Scanning && f.view->hasPendingAnimations(), "The next one stops"
    );
}

void leavesItsWindow() {
    Fixture f;
    f.change(FaceScanState::Recognized);
    f.advance(0.3);
    f.view->removeFromSuperview();
    require(f.ends == std::vector<bool>{false} && f.shows(f.check), "It stays halfway out of its window");
    f.change(FaceScanState::Failed);
    require(f.ends == std::vector<bool>{false, true}, "Out of a window it does not end");
}

void movesLess() {
    Fixture f;
    auto traits = f.scene->traitCollection();
    traits.accessibilityReduceMotion = true;
    f.scene->setTraitCollection(traits);
    f.change(FaceScanState::Recognized);
    for (int frame = 0; frame < 70; ++frame) {
        f.advance();
        require(!f.shows(f.hoop), "It turns for who asked it not to");
    }
    require(f.shows(f.check) && near(f.glyph().opacity(), 1), "It has no check mark with less motion");
    f.change(FaceScanState::Failed);
    for (int frame = 0; frame < 40; ++frame) {
        f.advance();
        require(near(f.glyph().position().x, 50), "It shakes for who asked it not to");
    }
}

void enrolls() {
    ComponentScene f;
    const auto view = FaceEnrollmentView::create();
    f.root->view()->addSubview(view);
    f.advance();
    require(
        view->contentView()->bounds().size.width < view->bounds().size.width, "There is no place for marks"
    );
    view->setCaptured(0, true, true);
    view->setCaptured(3, true, true);
    require(view->capturedCount() == 2 && view->isCaptured(3) && !view->isCaptured(1), "It counts others");
    require(view->accessibilityValue() == "2 of 8", "It does not say how many");
    f.advance(1);
    require(!view->hasPendingAnimations(), "The marks never fill");
    view->setFinished(true, true);
    f.advance(1);
    require(view->contentView()->alpha() == 0 && !view->hasPendingAnimations(), "The picture does not leave");
    view->setFinished(false);
    require(view->contentView()->alpha() == 1, "The picture does not come back");
    bool throws = false;
    try {
        view->setCaptured(FaceEnrollmentView::sectorCount, true);
    } catch (const std::out_of_range &) {
        throws = true;
    }
    require(throws, "There is one side too many");
}
} // namespace

int main() {
    try {
        recognizes();
        drawsEveryMoment();
        looksUntilItFinds();
        leavesItsWindow();
        movesLess();
        enrolls();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
