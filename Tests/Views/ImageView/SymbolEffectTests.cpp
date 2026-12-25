//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Images/Internal/SymbolImage.h"
#include "Tests/Support/ComponentScene.h"
#include "UiUi/Views/ImageView/ImageView.h"
#include <cmath>
#include <iostream>

namespace {
using namespace uiui;
using namespace uiui::testing;

std::shared_ptr<const Image> symbol(const char *name) {
    const auto image = Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(40));
    require(image != nullptr, std::string("There is no symbol named ") + name);
    return image;
}

struct Fixture : ComponentScene {
    std::shared_ptr<ImageView> view = std::make_shared<ImageView>(symbol("heart.fill"));

    Fixture() {
        view->setFrame({100, 100, 60, 60});
        root->view()->addSubview(view);
        advance();
    }

    std::shared_ptr<ipr::Layer> drawing() const {
        require(!view->layer()->sublayers().empty(), "The effect draws nothing");
        return view->layer()->sublayers().back();
    }

    double scale() const {
        const auto transform = drawing()->transform();
        return std::hypot(transform.m11, transform.m12);
    }

    bool atRest() const {
        return view->layer()->sublayers().empty() && view->layer()->content();
    }
};

void parts() {
    using Description = detail::SymbolImageDescription;
    const auto wifi = Description::parts(*symbol("wifi"));
    require(wifi.images.size() == 4 && wifi.fixed == 0, "The signal is not a dot and three arcs");
    require(wifi.images[0]->size().width == symbol("wifi")->size().width, "A part has a size of its own");
    // The dot comes first: it has less ink than the arcs.
    const auto ink = [](const Image &image) {
        std::vector<uint8_t> pixels;
        const auto size = image.pixelSize();
        const auto width = static_cast<size_t>(size.width);
        const auto height = static_cast<size_t>(size.height);
        require(image.source()->rasterize(width, height, size, pixels), "A part does not draw");
        double sum = 0;
        for (size_t index = 3; index < pixels.size(); index += 4) {
            sum += pixels[index];
        }
        return sum;
    };
    require(ink(*wifi.images[0]) < ink(*wifi.images[1]), "The parts do not begin at the center");
    double sum = 0;
    for (const auto &part : wifi.images) {
        sum += ink(*part);
    }
    require(std::abs(sum / ink(*symbol("wifi")) - 1) < 0.02, "The parts do not add up to the symbol");
    const auto speaker = Description::parts(*symbol("speaker.wave.3.fill"));
    require(
        speaker.images.size() > speaker.fixed && speaker.fixed == 2,
        "The waves are not apart from the speaker"
    );
    // A ring and what is inside it are two parts, and the ring keeps its hole.
    const auto question = Description::parts(*symbol("questionmark.circle"));
    require(question.images.size() >= 2, "What is inside a ring is a part of it");
    require(Description::parts(*symbol("heart.fill")).images.size() == 1, "A heart is divided");
}

void playingOnce() {
    Fixture f;
    bool finished = false;
    f.view->addSymbolEffect(SymbolEffect::bounce(), {}, true, [&](bool done) { finished = done; });
    f.advance(0.16);
    require(f.scale() > 1.1, "A bounce does not grow");
    f.advance(0.22);
    require(f.scale() < 1, "A bounce does not come back past its size");
    f.advance(1);
    require(finished && f.atRest(), "A bounce does not end");

    // Another one of the same kind takes its place.
    bool interrupted = false;
    f.view->addSymbolEffect(SymbolEffect::wiggle(), {}, true, [&](bool done) { interrupted = !done; });
    f.advance(0.05);
    require(std::abs(f.drawing()->transform().m12) > 0.01, "A wiggle does not turn");
    f.view->addSymbolEffect(SymbolEffect::wiggle(SymbolEffect::Wiggle::Left));
    require(interrupted, "The wiggle before does not know that it ended");
    f.advance(0.05);
    require(
        f.drawing()->position().x < 30 && f.drawing()->transform().m12 == 0, "It does not move to the left"
    );
    f.advance(1);
    require(f.atRest(), "The second wiggle does not end");
}

void repeating() {
    Fixture f;
    f.view->addSymbolEffect(SymbolEffect::pulse());
    f.advance(1);
    require(f.drawing()->opacity() < 0.4, "A pulse does not fade");
    f.advance(6);
    require(!f.atRest(), "A pulse stops on its own");
    f.view->removeSymbolEffect(SymbolEffect::Kind::Pulse);
    f.advance(2.1);
    require(f.atRest(), "A pulse does not stop after the time it was playing");

    int ends = 0;
    f.view->addSymbolEffect(SymbolEffect::rotate(), {.speed = 2, .repeatCount = 2}, true, [&](bool) {
        ++ends;
    });
    f.advance(0.9);
    require(ends == 0, "Two turns end after one");
    f.advance(0.7);
    require(ends == 1 && f.atRest(), "Two turns do not end");

    f.view->addSymbolEffect(SymbolEffect::breathe());
    f.advance(1.2);
    require(f.scale() > 1.1, "A breath does not grow");
    f.view->removeAllSymbolEffects(false);
    f.advance(0.1);
    require(f.atRest(), "Removing every effect at once leaves one");
}

void colors() {
    Fixture f;
    f.view->setImage(symbol("wifi"));
    f.view->addSymbolEffect(SymbolEffect::variableColor(true));
    const auto lit = [&] {
        size_t count = 0;
        for (const auto &part : f.drawing()->sublayers()) {
            count += part->opacity() > 0.9;
        }
        return count;
    };
    require(f.drawing()->sublayers().size() == 4, "The parts are not in layers of their own");
    f.advance(0.5);
    const size_t first = lit();
    f.advance(0.6);
    require(first < lit() && lit() == 4, "The parts do not light one after the other");
    f.view->addSymbolEffect(SymbolEffect::variableColor(false, false, true));
    f.advance(0.45);
    require(lit() == 1, "More than one part is lit at a time");
}

void staying() {
    Fixture f;
    f.view->addSymbolEffect(SymbolEffect::scale());
    f.advance(2);
    require(near(f.scale(), 1.15, 0.01), "A larger scale does not stay");
    f.view->removeSymbolEffect(SymbolEffect::Kind::Scale);
    f.advance(2);
    require(f.atRest(), "The scale does not go back");

    f.view->addSymbolEffect(SymbolEffect::disappear());
    f.advance(2);
    require(f.drawing()->opacity() == 0 && !f.view->layer()->content(), "The symbol does not go");
    // Another image does not bring it back.
    f.view->setImage(symbol("star"));
    require(f.drawing()->opacity() == 0, "Another image appears on its own");
    f.view->addSymbolEffect(SymbolEffect::appear());
    f.advance(2);
    require(f.atRest(), "The symbol does not come back");
}

void replacing() {
    Fixture f;
    bool finished = false;
    f.view->setSymbolImage(symbol("star"), SymbolReplaceTransition::DownUp, {}, [&](bool done) {
        finished = done;
    });
    f.advance(0.05);
    const auto &layers = f.view->layer()->sublayers();
    require(layers.size() == 2, "The two symbols do not meet");
    require(
        layers[0]->opacity() > 0.4 && layers[1]->opacity() == 0,
        "The new symbol does not wait for the old one"
    );
    f.advance(1.2);
    require(finished && f.atRest() && f.view->image() == symbol("star"), "The new symbol does not stay");
}

void otherImages() {
    Fixture f;
    f.view->setImage(nullptr);
    bool refused = false;
    f.view->addSymbolEffect(SymbolEffect::bounce(), {}, true, [&](bool done) { refused = !done; });
    require(refused, "An effect plays without a symbol");
    // A completion that adds the next effect.
    f.view->setImage(symbol("star"));
    int count = 0;
    std::function<void(bool)> again = [&](bool) {
        if (++count < 3) {
            f.view->addSymbolEffect(SymbolEffect::bounce(), {.speed = 4}, true, again);
        }
    };
    f.view->addSymbolEffect(SymbolEffect::bounce(), {.speed = 4}, true, again);
    f.advance(2);
    require(count == 3 && f.atRest(), "An effect cannot follow another");
}
} // namespace

int main() {
    if (!Image::systemNamed("star")) {
        std::cout << "Symbol effect tests skipped: no vector symbols\n";
        return 0;
    }
    try {
        parts();
        playingOnce();
        repeating();
        colors();
        staying();
        replacing();
        otherImages();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
