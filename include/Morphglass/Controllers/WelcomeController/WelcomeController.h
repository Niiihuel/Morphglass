//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Path/Path.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/HandwritingView/HandwritingView.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
namespace detail::welcome {
class WelcomeView;
} // namespace detail::welcome

// A word of welcome in one language.
struct WelcomeGreeting {
    std::string text;
    // What invites to go on: "Get Started" on a button, "Swipe up to open" at the foot of what is swiped.
    std::string actionTitle;
    // For a script that HandwritingView::canWrite does not have: see HandwritingView::setStrokes.
    std::optional<lightmorph::Path> strokes = {};
    // Where it is swiped, instead of actionTitle, for an application that is on both.
    std::string swipeTitle = {};
};

// The first screen of a new device, for the first time an app opens: the background comes into focus, a line
// of glass writes the greeting over it, and then there is a way to go on. Several greetings take turns.
//
// A Mac has a button, which Return presses, and a phone or a tablet is swiped up. So does a window as narrow
// as a phone have one, as soon as a pointer is over it. Make it the root of the window, or present it without
// animation: it fades away by itself.
class WelcomeController final : public ViewController {
    public:
    // `finished` is called once it has faded away, and dismissed if it was presented.
    static std::shared_ptr<WelcomeController>
    create(std::vector<WelcomeGreeting> greetings, std::function<void()> finished);

    ~WelcomeController() override;

    // Fills the screen: a picture, a gradient or a view that moves. The color of the system's background
    // without one.
    void setBackgroundView(std::shared_ptr<View> view);

    // To choose its glass, or how fast it writes. The size of the letters goes with the screen's.
    const std::shared_ptr<HandwritingView> &handwritingView() const;

    // Goes on, as its button does.
    void finish();

    bool handleKeyEvent(const KeyEvent &event) override;

    protected:
    void loadView() override;

    private:
    WelcomeController();

    std::shared_ptr<detail::welcome::WelcomeView> welcomeView_;
    std::function<void()> finished_;
};
} // namespace morphglass
