//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/Label/Internal/TextTransition.h"
#include "Tests/Support/ComponentScene.h"
#include "Morphglass/Views/Label/Label.h"
#include <iostream>

namespace {
using namespace morphglass;
using namespace morphglass::testing;

// The pairs as text: "9>0" for a digit that changes, "+1" for one that comes and "-1" for one that goes.
std::string pairing(const std::string &from, const std::string &to) {
    const auto split = [](const std::string &text) {
        std::vector<std::string> result;
        for (const char character : text) {
            result.emplace_back(1, character);
        }
        return result;
    };
    const auto a = split(from);
    const auto b = split(to);
    std::string result;
    for (const auto &[first, second] : detail::TextTransition::pairs(a, b)) {
        if (first && second) {
            result += a[*first] == b[*second] ? a[*first] : a[*first] + ">" + b[*second];
        } else {
            result += first ? "-" + a[*first] : "+" + b[*second];
        }
        result += "|";
    }
    return result;
}

void pairs() {
    const auto expect = [](const std::string &from, const std::string &to, const std::string &expected) {
        const auto result = pairing(from, to);
        require(result == expected, from + " to " + to + " is " + result);
    };
    expect("1,234", "1,235", "1|,|2|3|4>5|");
    expect("99", "100", "+1|9>0|9>0|");
    expect("9 km", "10 km", "+1|9>0| |k|m|");
    expect("Score 9 of 20", "Score 10 of 20", "S|c|o|r|e| |+1|9>0| |o|f| |2|0|");
    expect("100", "7", "-1|-0|0>7|");
    expect("", "5", "+5|");
    expect("41", "41 km", "4|1|+ |+k|+m|");
    expect("999", "1,000", "+1|+,|9>0|9>0|9>0|");
    expect("one", "two", "+t|+w|o|-n|-e|");
    using Transition = detail::TextTransition;
    require(
        !Transition::countsDown("9", "10") && Transition::countsDown("1,000", "999"), "The direction is wrong"
    );
    require(
        Transition::countsDown("$5.50", "$5.25") && Transition::countsDown("2", "-3"),
        "Signs or cents are not read"
    );
    require(!Transition::countsDown("one", "two"), "Words count down");
}

struct Fixture : ComponentScene {
    std::shared_ptr<Label> label = std::make_shared<Label>();

    Fixture() {
        label->setFont(Font::systemFont(20));
        label->setText("41");
        label->setContentTransition(ContentTransition::numericText());
        label->setFrame({0, 0, 200, 30});
        root->view()->addSubview(label);
        advance();
        require(label->layer()->content() && label->layer()->sublayers().empty(), "The label does not draw");
    }

    void change(const std::string &text, double duration = 1) {
        View::animate(
            duration, 0, AnimationOptions(AnimationCurve::Linear), [&] { label->setText(text); }, {}
        );
        window->layoutIfNeeded();
    }

    size_t characters() const {
        return label->layer()->sublayers().size();
    }
};

void rolling() {
    Fixture f;
    f.change("42");
    require(!f.label->layer()->content() && f.characters() == 3, "The digits are not in layers of their own");
    f.advance(0.5);
    // The 4 stays, the 1 goes up and the 2 follows it from below.
    const auto &layers = f.label->layer()->sublayers();
    const double middle = layers[0]->position().y;
    require(near(middle, 15) && layers[0]->opacity() == 1, "The digit that stays moves");
    require(
        layers[1]->position().y < middle && layers[2]->position().y > middle, "The digits do not roll upwards"
    );
    require(layers[1]->opacity() < 1 && layers[2]->opacity() > 0, "The digits do not cross");
    f.advance(0.6);
    require(f.characters() == 0 && f.label->layer()->content(), "The label does not draw its text again");

    f.change("12");
    f.advance(0.5);
    require(
        f.label->layer()->sublayers()[0]->position().y > middle,
        "A number that shrinks does not roll downwards"
    );
    // Another change goes on from there.
    const double shown = f.label->layer()->sublayers()[0]->opacity();
    f.change("13");
    require(near(f.label->layer()->sublayers()[0]->opacity(), shown, 0.1), "What was leaving jumps");
    f.advance(2);
    require(f.characters() == 0 && f.label->layer()->content(), "The interrupted change does not end");

    // Two changes at once are one.
    View::animate(0.3, [&] {
        f.label->setText("500");
        f.label->setText("600");
    });
    f.advance(1);
    require(f.characters() == 0 && f.label->text() == "600", "Two changes in one animation do not end");
}

void places() {
    // The text holds on to the edge it is aligned to.
    Fixture f;
    f.label->setTextAlignment(TextAlignment::Right);
    f.advance();
    f.change("41 km");
    const auto &layers = f.label->layer()->sublayers();
    const double before = layers[0]->position().x;
    f.advance(1 - 1.0 / 60);
    const double after = layers[0]->position().x;
    require(before > 170 && after < before - 20, "The digits do not make room for the unit");
}

void without() {
    Fixture f;
    f.label->setText("7");
    f.advance();
    require(f.characters() == 0, "A change without animation rolls");
    f.label->setContentTransition(ContentTransition::identity());
    f.change("8");
    require(f.characters() == 0, "A label without a transition rolls");
    f.label->setContentTransition(ContentTransition::opacity());
    f.change("900");
    require(f.characters() == 2, "A fade divides the text");
    f.advance(0.5);
    require(near(f.label->layer()->sublayers()[0]->opacity(), 0.5, 0.1), "The texts do not cross");
    // A label that leaves the window or loses its text drops the transition.
    f.label->setText("");
    f.advance(0.1);
    require(f.characters() == 0, "An empty label still draws");
}

// A line is drawn once while its place gets wider and narrower around it.
void widths() {
    Fixture f;
    const auto widen = [&](double width) {
        const auto content = f.label->layer()->content();
        f.label->setFrame({0, 0, width, 30});
        f.advance();
        return f.label->layer()->content() != content;
    };
    require(!widen(300) && !widen(120.5), "A line at its edge is drawn again");
    require(f.label->sizeThatFits({300, 30}) == f.label->sizeThatFits({0, 0}), "Room to spare is measured");
    f.label->setTextAlignment(TextAlignment::Center);
    f.advance();
    require(!widen(140.5), "Ten points to each side are whole pixels");
    require(widen(141.5), "Half a pixel is not");
    f.label->setText("Forty-one and a half");
    f.advance();
    require(widen(60) && widen(400), "A text that does not fit is not cut");
}
} // namespace

int main() {
    try {
        pairs();
        if (!typeset::TextLayout::isSupported()) {
            return 0;
        }
        rolling();
        places();
        without();
        widths();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
