//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Morphglass/Views/View/View.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace morphglass {
namespace detail::handwriting {
class Word;
} // namespace detail::handwriting

// How the pen begins.
enum class HandwritingStart : uint8_t {
    Line,
    // A drop of glass comes out in the middle of the view, and stretches into the line.
    Drop
};

// A word written by hand with a line of glass, as a new Mac or iPhone greets. It writes itself, and another
// word can take its place. What is behind it shows through the glass.
class HandwritingView : public View {
    public:
    // Whole from the start: `write` shows how it is written.
    static std::shared_ptr<HandwritingView> create(std::string text = {});

    ~HandwritingView() override;

    // Whether there is a letter for each character: those of the Latin alphabet, with accents, and a few
    // signs. Capitals are written as small letters.
    static bool canWrite(std::string_view text);

    const std::string &text() const {
        return text_;
    }

    // Animated, a soft edge crosses the view from left to right: the word before it goes, and this one comes.
    void setText(std::string text, bool animated = false);

    // Lines of the app's own instead of letters: another script, or a signature. A small letter is one unit
    // tall and stands on y = 0, which grows downwards. The pen follows them in their order, and `text` is
    // what is read aloud.
    void setStrokes(lightmorph::Path strokes, std::string text, bool animated = false);

    // Writes the word from its start. The completion is not called if something else interrupts it.
    void write(HandwritingStart start = HandwritingStart::Line, std::function<void()> completion = {});

    // Takes the word away, for `write` to begin with nothing.
    void clear();

    bool isWriting() const {
        return writing_;
    }

    // Of the whole word, whatever its length. 2.3 seconds by default.
    double writingDuration() const {
        return writingDuration_;
    }

    void setWritingDuration(double duration);

    // Of a small letter, in points: a tall one is twice that. A word too wide for the view is made smaller.
    double letterHeight() const {
        return letterHeight_;
    }

    void setLetterHeight(double height);

    // Of the line. Without one, a third of the letters' height.
    void setLineWidth(std::optional<double> width);

    // Regular glass is milky. Clear glass shows what is behind it as it is, for pictures it stands out from.
    void setGlassStyle(GlassEffectStyle style);

    // Of the word at its letter height, in one line.
    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    bool isAccessibilityElementByDefault() const override;

    std::string defaultAccessibilityLabel() const override;

    protected:
    HandwritingView() = default;

    void layoutSubviews() override;

    void didMoveToWindow() override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    bool advanceAnimations(double timestamp) override;

    private:
    double lineWidth() const;

    void show(lightmorph::Path strokes, bool animated);

    void update();

    std::string text_;
    double letterHeight_ = 44;
    std::optional<double> lineWidth_;
    double writingDuration_ = 2.3;
    GlassEffectStyle glassStyle_ = GlassEffectStyle::Regular;

    lightmorph::Path strokes_;
    std::unique_ptr<detail::handwriting::Word> word_;
    // The same one while it is a drop, and larger.
    std::unique_ptr<detail::handwriting::Word> drop_;
    // The word that leaves.
    std::unique_ptr<detail::handwriting::Word> previous_;

    bool writing_ = false;
    HandwritingStart start_ = HandwritingStart::Line;
    std::function<void()> completion_;
    // Since the pen began, and since a word began to leave.
    double elapsed_ = 0;
    double replacing_ = 0;
    std::optional<double> timestamp_;
};
} // namespace morphglass
