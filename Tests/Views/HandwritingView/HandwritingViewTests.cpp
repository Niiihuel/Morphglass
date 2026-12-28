//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/HandwritingView/HandwritingView.h"
#include "Source/Views/HandwritingView/Internal/GlassRod.h"
#include "Source/Views/HandwritingView/Internal/Letters.h"
#include "Tests/Support/ComponentScene.h"
#include "Scene/BackdropLayer.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;
using namespace morphglass::detail::handwriting;

struct Fixture : ComponentScene {
    std::shared_ptr<HandwritingView> word;

    explicit Fixture(const std::string &text) {
        word = HandwritingView::create(text);
        word->setFrame({0, 200, 400, 200});
        root->view()->addSubview(word);
        advance();
    }

    // Where the glass is, in the view.
    std::vector<lightmorph::Rect> glasses() const {
        std::vector<lightmorph::Rect> found;
        for (const auto &layer : word->layer()->sublayers()) {
            if (std::dynamic_pointer_cast<lightmorph::BackdropLayer>(layer) && layer->opacity() > 0) {
                const auto size = layer->bounds().size;
                found.push_back(
                    {layer->position().x - size.width / 2,
                     layer->position().y - size.height / 2,
                     size.width,
                     size.height}
                );
            }
        }
        return found;
    }
};

void everyLetter() {
    require(HandwritingView::canWrite("abcdefghijklmnopqrstuvwxyz"), "A letter is missing");
    require(HandwritingView::canWrite("Corazón, niño") == false, "There is no comma");
    require(HandwritingView::canWrite("¡") == false, "There is no such sign");
    require(HandwritingView::canWrite("Olá über garçon"), "An accent is missing");
    // A word is one line, and the dots of its letters come after.
    const auto points = penPoints(letters("hi"), 0.05);
    require(std::ranges::count_if(points, &PenPoint::isStart) == 2, "The word is not one line and a dot");
    const auto spaced = penPoints(letters("hi hi"), 0.05);
    require(std::ranges::count_if(spaced, &PenPoint::isStart) == 4, "The words are joined");
    for (size_t index = 1; index < points.size(); ++index) {
        require(points[index].along >= points[index - 1].along, "The pen goes back in time");
    }
    require(letters("").empty(), "Nothing is something");
}

uint8_t covered(const GlassRod &rod, size_t x, size_t y) {
    return rod.map()[(y * rod.width() + x) * 4];
}

void rod() {
    lightmorph::Path line;
    line.moveToPoint({20, 20});
    line.addLineToPoint({80, 20});
    const auto points = penPoints(line, 1);
    GlassRod rod(100, 40, 8, true);
    rod.draw(points, 30);
    require(covered(rod, 40, 20) == 255 && covered(rod, 56, 20) == 255, "It is not drawn up to the pen");
    require(covered(rod, 70, 20) == 0, "It is ahead of the pen");
    require(covered(rod, 40, 34) == 0, "It is too thick");
    // It ends round.
    require(covered(rod, 56, 13) == 0, "Its end is square");
    rod.draw(points, 60);
    require(covered(rod, 78, 20) == 255, "It does not go on");
    // The middle does not bend, and each side looks towards the other.
    const auto look = [&](size_t x, size_t y) { return rod.map()[(y * 100 + x) * 4 + 1]; };
    require(std::abs(look(50, 20) - 128) < 12, "The middle bends");
    require(look(50, 13) > 140 && look(50, 26) < 116, "The sides do not turn over what is behind");
}

void itWritesItself() {
    Fixture f("hello");
    require(f.glasses().size() == 1, "The word is not there from the start");
    const auto whole = f.glasses().front();
    require(near(whole.origin.x + whole.size.width / 2, 200, 1), "It is not in the middle");
    int written = 0;
    f.word->write(HandwritingStart::Line, [&] { ++written; });
    f.advance(1);
    require(f.word->isWriting() && written == 0, "It ends too soon");
    f.advance(1.5);
    require(!f.word->isWriting() && written == 1, "It does not end");
    require(f.glasses().front() == whole, "It moved");
    // A drop is larger than the line, and in the middle.
    f.word->write(HandwritingStart::Drop, [&] { ++written; });
    f.advance(0.32);
    const auto drop = f.glasses().front();
    require(near(drop.origin.x + drop.size.width / 2, 200, 20), "The drop is not in the middle");
    require(drop.size.width < whole.size.width / 2 && drop.size.height > 40, "It is not a drop");
    f.advance(2.5);
    require(written == 2 && f.glasses().front() == whole, "The drop does not become the word");
}

void oneWordForAnother() {
    Fixture f("hello");
    f.word->setText("hola", true);
    f.advance(0.3);
    require(f.glasses().size() == 2, "Both words are not there meanwhile");
    f.advance(0.6);
    require(f.glasses().size() == 1, "The word before stays");
    require(f.word->accessibilityLabel() == "hola", "It is read as another");
    // What interrupts the pen does not leave it half way.
    bool written = false;
    f.word->write(HandwritingStart::Line, [&] { written = true; });
    f.advance(0.3);
    f.word->setText("ciao", true);
    f.advance(3);
    require(!written && !f.word->isWriting() && f.glasses().size() == 1, "The interrupted word goes on");
    f.word->clear();
    f.advance();
    require(f.glasses().empty(), "It is not cleared");
}

void itFits() {
    Fixture f("welcome");
    f.word->setLetterHeight(200);
    f.advance();
    require(f.glasses().front().size.width < 420, "It does not get smaller to fit");
    f.word->setLetterHeight(20);
    const auto fit = f.word->sizeThatFits({});
    require(fit.width > 150 && fit.width < 350 && fit.height > 60, "Its size is not that of its letters");
}

void withoutMotion() {
    Fixture f("hello");
    auto traits = f.scene->traitCollection();
    traits.accessibilityReduceMotion = true;
    f.scene->setTraitCollection(traits);
    f.advance();
    const auto whole = f.glasses().front();
    bool written = false;
    f.word->write(HandwritingStart::Drop, [&] { written = true; });
    f.advance(0.3);
    require(f.glasses().front() == whole, "It moves");
    f.advance(0.6);
    require(written, "It does not end");
}
} // namespace

int main() {
    try {
        everyLetter();
        rod();
        itWritesItself();
        oneWordForAnother();
        itFits();
        withoutMotion();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "HandwritingView tests passed\n";
}
