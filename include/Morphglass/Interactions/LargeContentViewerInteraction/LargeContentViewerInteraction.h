//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Gestures/GestureRecognizer.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Interactions/Interaction.h"
#include <memory>
#include <optional>
#include <string>

namespace morphglass {
class LargeContentViewerInteraction;
class LongPressGestureRecognizer;
class VisualEffectView;

struct LargeContent {
    std::string title;
    std::shared_ptr<const Image> image;

    bool operator==(const LargeContent &) const = default;
};

class LargeContentViewerInteractionDelegate {
    public:
    virtual ~LargeContentViewerInteractionDelegate() = default;

    // What is at a point of the interaction's view.
    virtual std::optional<LargeContent>
    largeContentAt(LargeContentViewerInteraction &interaction, lightmorph::Point point) = 0;
};

// Shows what a control has, large and in the middle of the window, while a long press rests on it. It is for
// controls that do not grow with the text, such as those of the bars, which have one, and does nothing unless
// the text has one of the accessibility sizes. The control still gets the touch and acts when it ends.
class LargeContentViewerInteraction final : public Interaction, public GestureRecognizerDelegate {
    public:
    explicit LargeContentViewerInteraction(LargeContent content) : content_(std::move(content)) {}

    // For a view with several controls: the content follows the finger.
    explicit LargeContentViewerInteraction(std::weak_ptr<LargeContentViewerInteractionDelegate> delegate)
        : delegate_(std::move(delegate)) {}

    ~LargeContentViewerInteraction() override;

    // Without a title and an image nothing is shown.
    void setContent(LargeContent content);

    bool isEnabled() const;

    // What is shown now.
    const std::optional<LargeContent> &visibleContent() const {
        return visible_;
    }

    bool gestureRecognizerShouldBegin(const GestureRecognizer &gesture) override;

    bool shouldRecognizeSimultaneously(const GestureRecognizer &, const GestureRecognizer &) override {
        return true;
    }

    protected:
    void willMoveToView(const std::shared_ptr<View> &view) override;

    void didMoveToView(const std::shared_ptr<View> &view) override;

    void didMoveToWindow(
        const std::shared_ptr<Window> &oldWindow, const std::shared_ptr<Window> &newWindow
    ) override;

    private:
    std::optional<LargeContent> contentAt(lightmorph::Point point);

    void pressed(LongPressGestureRecognizer &gesture);

    void show(std::optional<LargeContent> content);

    LargeContent content_;
    std::weak_ptr<LargeContentViewerInteractionDelegate> delegate_;
    std::shared_ptr<LongPressGestureRecognizer> press_;
    std::shared_ptr<VisualEffectView> panel_;
    std::optional<LargeContent> visible_;
};
} // namespace morphglass
