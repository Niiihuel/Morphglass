//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Scene/BlurFilter.h"
#include "Scene/Layer.h"
#include "Morphglass/Text/ContentTransition.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace morphglass::detail {
// Moves the characters of a line of text to those of the next one, each in a layer of its own.
class TextTransition {
    public:
    // Where a line is drawn in its label.
    struct Line {
        std::shared_ptr<const StringLayout> layout;
        std::string text;
        lightmorph::Size size;
        // The distance of the text from the top of the label, and the fraction of the label its alignment
        // holds on to.
        double offset = 0;
        double anchor = 0;
        double scale = 1;
    };

    using Pair = std::pair<std::optional<size_t>, std::optional<size_t>>;

    // Which character of one text becomes which of the other. Digits keep their place from the right.
    static std::vector<Pair> pairs(const std::vector<std::string> &from, const std::vector<std::string> &to);

    // Whether a number goes down from one text to the other.
    static bool countsDown(const std::string &from, const std::string &to);

    ~TextTransition();

    // The line that leaves. Between this and arrive the transition waits.
    void leave(const Line &line, const ContentTransition &transition);

    bool isWaiting() const {
        return waiting_;
    }

    void arrive(lightmorph::Layer &owner, const Line &line);

    void update(double progress, lightmorph::Size size);

    private:
    struct State {
        // From the point the alignment holds on to.
        double x = 0;
        double y = 0;
        double opacity = 1;
        double blur = 0;
        double scale = 1;
    };

    struct Character {
        std::string text;
        double x = 0;
        double width = 0;
    };

    struct Item {
        std::shared_ptr<lightmorph::Layer> layer;
        std::shared_ptr<lightmorph::BlurFilter> blur;
        State from;
        State to;
        State shown;
        // The part of the transition it waits before it moves.
        double delay = 0;
        // Its place in the text that arrives, or none if it leaves.
        std::optional<size_t> index;
    };

    static std::vector<Character> characters(const Line &line, bool divides);

    Item item(const Line &line, const Character &character) const;

    std::vector<Item> items_;
    std::vector<Character> current_;
    Line line_;
    ContentTransition transition_;
    double anchor_ = 0;
    bool waiting_ = false;
};
} // namespace morphglass::detail
