//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// The desktop host (SDLHost) driven by SDL events: it draws a scene in a real window and turns mouse, touch,
// wheel, key and size changes into the scene's input. The steps run one at a time from a timer of the scene,
// so each one's effect is laid out and drawn before the next.

#include "Platform/SDL/include/MorphglassSDLHost.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Vulkan/Device.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
// After it.
#include <imm.h>
#endif

using namespace morphglass;

namespace {
constexpr double stepInterval = 0.05;
// Longer than a scroll sequence takes to end and its content to settle.
constexpr int settlingSteps = 24;

int failures = 0;

void expect(bool value, const std::string &message) {
    if (!value) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}

class LayoutView final : public View {
    public:
    std::function<void()> onLayout;

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        if (onLayout) {
            onLayout();
        }
    }
};

// What another thread leaves for the main one is drawn at once, also when nothing else happens.
void drawsWorkOfAnotherThread(SDLHost &host) {
    const auto view = std::make_shared<LayoutView>();
    host.contentWindow()->addSubview(view);
    double left = 0;
    double drawn = 0;
    const auto time = [] { return static_cast<double>(SDL_GetTicksNS()) * 1e-9; };
    std::function<void()> change = [&] {
        left = time();
        view->onLayout = [&] { drawn = drawn == 0 ? time() : drawn; };
        view->setNeedsLayout();
    };
    std::thread worker([&] {
        // By then it has nothing left to draw.
        SDL_Delay(500);
        SDL_RunOnMainThread(
            [](void *data) { (*static_cast<std::function<void()> *>(data))(); }, &change, true
        );
        SDL_Delay(500);
        SDL_Event close{};
        close.window.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        close.window.windowID = SDL_GetWindowID(host.window());
        SDL_PushEvent(&close);
    });
    host.run();
    worker.join();
    expect(
        drawn != 0 && drawn - left < 0.2,
        "It took " + std::to_string(drawn - left) + " s to draw another thread's work"
    );
}

class KeyView final : public View {
    public:
    bool canBecomeFirstResponder() const override {
        return true;
    }

    bool handleKeyEvent(const KeyEvent &event) override {
        events.push_back(event);
        return true;
    }

    void touchesCancelled(const Touches &, const Event &) override {
        ++cancelledTouches;
    }

    void touchesMoved(const Touches &touches, const Event &) override {
        movements.push_back((*touches.begin())->locationInView(shared_from_this())->x);
    }

    void touchesEnded(const Touches &, const Event &) override {
        ++endedTouches;
        movementsAtEnd = movements.size();
    }

    std::vector<KeyEvent> events;
    int cancelledTouches = 0;
    int endedTouches = 0;
    std::vector<double> movements;
    size_t movementsAtEnd = 0;
};

class DraggedView final : public ScrollView {
    public:
    using ScrollView::setSupportsPointerDragScrolling;
};

struct Scene {
    std::shared_ptr<SDLHost> host;
    std::shared_ptr<ViewController> controller = std::make_shared<ViewController>();
    std::shared_ptr<Switch> control = std::make_shared<Switch>();
    std::shared_ptr<DraggedView> scroll = std::make_shared<DraggedView>();
    std::shared_ptr<KeyView> keys = std::make_shared<KeyView>();
    std::shared_ptr<TextField> field = std::make_shared<TextField>();

    // An event of the window, whose location SDL gives in the window's units.
    SDL_Event event(SDL_EventType type) const {
        SDL_Event event{};
        event.type = type;
        event.window.windowID = SDL_GetWindowID(host->window());
        return event;
    }

    void button(bool down, float x, float y, Uint8 button = SDL_BUTTON_LEFT) const {
        auto value = event(down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP);
        value.button.button = button;
        value.button.down = down;
        value.button.x = x;
        value.button.y = y;
        SDL_PushEvent(&value);
    }

    void move(float x, float y) const {
        auto value = event(SDL_EVENT_MOUSE_MOTION);
        value.motion.state = SDL_BUTTON_LMASK;
        value.motion.x = x;
        value.motion.y = y;
        SDL_PushEvent(&value);
    }

    void wheel(float y) const {
        auto value = event(SDL_EVENT_MOUSE_WHEEL);
        value.wheel.y = y;
        value.wheel.mouse_x = 200;
        value.wheel.mouse_y = 200;
        SDL_PushEvent(&value);
    }

    void finger(SDL_EventType type, float x, float y) const {
        auto value = event(type);
        value.tfinger.fingerID = 7;
        value.tfinger.x = x;
        value.tfinger.y = y;
        value.tfinger.windowID = SDL_GetWindowID(host->window());
        SDL_PushEvent(&value);
    }

    // `text` outlives the event.
    void typed(const char *text) const {
        auto value = event(SDL_EVENT_TEXT_INPUT);
        value.text.text = text;
        SDL_PushEvent(&value);
    }

    void composing(const char *text, Sint32 start, Sint32 length) const {
        auto value = event(SDL_EVENT_TEXT_EDITING);
        value.edit.text = text;
        value.edit.start = start;
        value.edit.length = length;
        SDL_PushEvent(&value);
    }

    void key(SDL_Scancode code, SDL_Keymod modifiers) const {
        auto value = event(SDL_EVENT_KEY_DOWN);
        value.key.scancode = code;
        value.key.key = SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);
        value.key.mod = modifiers;
        value.key.down = true;
        SDL_PushEvent(&value);
    }
};

#if defined(_WIN32)
constexpr auto cacheVariable = "LOCALAPPDATA";

// What the application tells the system's input method, which answers the window with the messages it sends
// while a person types with it.
class InputMethod {
    public:
    explicit InputMethod(SDL_Window *window)
        : window_(
              static_cast<HWND>(SDL_GetPointerProperty(
                  SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr
              ))
          ),
          context_(ImmGetContext(window_)) {}

    ~InputMethod() {
        ImmReleaseContext(window_, context_);
    }

    InputMethod(const InputMethod &) = delete;
    InputMethod &operator=(const InputMethod &) = delete;

    // False without an input method, as on a system in English.
    bool compose(std::wstring text) const {
        const auto bytes = static_cast<DWORD>(text.size() * sizeof(wchar_t));
        return ImmSetCompositionStringW(context_, SCS_SETSTR, text.data(), bytes, nullptr, 0) != FALSE;
    }

    void commit() const {
        ImmNotifyIME(context_, NI_COMPOSITIONSTR, CPS_COMPLETE, 0);
    }

    bool isComposing() const {
        return ImmGetCompositionStringW(context_, GCS_COMPSTR, nullptr, 0) > 0;
    }

    // What its list of candidates keeps clear.
    RECT candidatesAvoid() const {
        CANDIDATEFORM form{};
        ImmGetCandidateWindow(context_, 0, &form);
        return form.rcArea;
    }

    private:
    HWND window_;
    HIMC context_;
};
#else
constexpr auto cacheVariable = "XDG_CACHE_HOME";
#endif

// The pipelines a host compiled, in a folder of this test, where the next launch finds them.
std::vector<std::filesystem::path> storedPipelines() {
    const char *cache = std::getenv(cacheVariable);
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (const auto &entry :
         std::filesystem::directory_iterator(std::string(cache ? cache : "") + "/morphglass", error)) {
        files.push_back(entry.path());
    }
    return files;
}

#if defined(_WIN32)
// Writes "nihon" as in Japanese: the letters become others, a person chooses what they say, and a click
// leaves the next ones as they are.
void addInputMethodSteps(std::vector<std::function<void()>> &steps, const Scene &scene) {
    const auto step = [&](std::function<void(const InputMethod &)> body) {
        steps.push_back([&scene, body = std::move(body)] {
            static bool isMissing = false;
            const InputMethod method(scene.host->window());
            if (!isMissing && !method.isComposing() && scene.field->text().empty() &&
                !method.compose(L"\u306B")) {
                std::cout << "Skipped: the system has no input method\n";
                isMissing = true;
            }
            if (!isMissing) {
                body(method);
            }
        });
        steps.push_back([] {});
    };
    step([](const InputMethod &) {});
    step([&](const InputMethod &method) {
        expect(
            scene.field->text() == "\u306B" && scene.field->hasMarkedText(),
            "The system's composition does not show: " + scene.field->text()
        );
        method.compose(L"\u306B\u307B\u3093");
    });
    step([&](const InputMethod &method) {
        expect(
            scene.field->text() == "\u306B\u307B\u3093",
            "The composition did not grow: " + scene.field->text()
        );
        SDL_Rect area{};
        SDL_GetTextInputArea(scene.host->window(), &area, nullptr);
        const RECT avoided = method.candidatesAvoid();
        expect(
            avoided.left == area.x && area.x > 270 && avoided.top <= area.y &&
                avoided.bottom >= area.y + area.h,
            "The candidates are not beside the caret"
        );
        method.compose(L"\u65E5\u672C");
        method.commit();
    });
    step([&](const InputMethod &method) {
        expect(
            scene.field->text() == "\u65E5\u672C" && !scene.field->hasMarkedText(),
            "The composition was not written: " + scene.field->text()
        );
        method.compose(L"\u3054");
    });
    step([&](const InputMethod &) {
        expect(scene.field->text() == "\u65E5\u672C\u3054", "A second composition does not follow the first");
        scene.button(true, 243, 37);
        scene.button(false, 243, 37);
    });
    steps.insert(steps.end(), settlingSteps, [] {});
    step([&](const InputMethod &method) {
        expect(
            scene.field->text() == "\u65E5\u672C\u3054" && !scene.field->hasMarkedText(),
            "A click did not keep the composition: " + scene.field->text()
        );
        expect(!method.isComposing(), "The input method goes on with a composition that a click ended");
        method.compose(L"\u306B");
    });
    step([&](const InputMethod &) {
        expect(
            scene.field->text() == "\u306B\u65E5\u672C\u3054",
            "The text after a click is not where the caret is: " + scene.field->text()
        );
    });
}
#else
// The other systems take no composition from a program that is not an input method.
void addInputMethodSteps(std::vector<std::function<void()>> &, const Scene &) {}
#endif
} // namespace

int main() {
    // A damaged file must be replaced, not used.
    for (const auto &file : storedPipelines()) {
        std::filesystem::resize_file(file, 20);
    }
    Scene scene;
    SDLHost::Options options;
    options.title = "SDLHostTests";
    options.size = {400, 300};
    options.appearanceOverride = UserInterfaceStyle::Dark;
    options.enablesValidation = std::getenv("LIGHTMORPH_REQUIRE_VALIDATION_LAYERS") != nullptr;
    scene.host = SDLHost::create(options, [&] {
        const auto view = scene.controller->view();
        scene.control->setFrame({20, 20, 63, 28});
        scene.scroll->setFrame({0, 100, 400, 200});
        scene.scroll->setContentSize({400, 2000});
        scene.keys->setFrame({200, 20, 20, 20});
        view->addSubview(scene.control);
        view->addSubview(scene.scroll);
        view->addSubview(scene.keys);
        scene.field->setFrame({240, 20, 140, 34});
        view->addSubview(scene.field);
        return scene.controller;
    });
    if (!scene.host) {
        // CTest reads this as skipped: a machine without a Vulkan driver cannot run the host.
        return 77;
    }

    const auto offset = [&] { return scene.scroll->contentOffset().y; };
    double before = 0;
    std::vector<std::function<void()>> steps;
    const auto settle = [&] { steps.insert(steps.end(), settlingSteps, [] {}); };

    steps.push_back([&] {
        const auto &traits = scene.host->windowScene()->traitCollection();
        expect(
            scene.controller->view()->bounds().size == lightmorph::Size{400, 300},
            "The root view does not fill the window"
        );
        expect(traits.userInterfaceStyle == UserInterfaceStyle::Dark, "The appearance override was ignored");
        expect(
            traits.horizontalSizeClass == UserInterfaceSizeClass::Compact, "A narrow window is not compact"
        );
        // Both in one batch of events, as a touchpad's tap.
        scene.button(true, 50, 34);
        scene.button(false, 50, 34);
    });
    settle();
    steps.push_back([&] {
        expect(scene.control->isOn(), "A click did not turn the switch on");
        scene.button(true, 210, 30);
    });
    steps.push_back([&] { scene.key(SDL_SCANCODE_ESCAPE, SDL_KMOD_NONE); });
    steps.push_back([&] { scene.button(false, 210, 30); });
    settle();
    steps.push_back([&] {
        expect(
            scene.keys->cancelledTouches == 1 && scene.keys->endedTouches == 0,
            "Escape did not cancel the press in progress"
        );
        scene.button(true, 210, 30);
    });
    steps.push_back([&] {
        scene.keys->movements.clear();
        for (int x = 211; x <= 300; ++x) {
            scene.move(float(x), 30);
        }
    });
    steps.push_back([&] {
        expect(
            scene.keys->movements == std::vector{100.0},
            "A fast mouse is not heard of once a frame, at its last place"
        );
        scene.move(250, 30);
        scene.button(false, 250, 30);
    });
    steps.push_back([&] {
        expect(
            scene.keys->movementsAtEnd == 2 && scene.keys->movements.back() == 50,
            "A press ended before its last movement"
        );
        scene.button(true, 50, 34, SDL_BUTTON_RIGHT);
        scene.button(false, 50, 34, SDL_BUTTON_RIGHT);
        scene.wheel(-1);
    });
    settle();
    steps.push_back([&] {
        expect(scene.control->isOn(), "A secondary click toggled the switch");
        expect(offset() > 20, "A notch of the wheel did not scroll down: " + std::to_string(offset()));
        before = offset();
        auto &window = *scene.host->windowScene();
        expect(!window.hasPointerDragScrollingAt({200, 200}), "The pointer is a hand over what it does not drag");
        scene.scroll->setSupportsPointerDragScrolling(true);
        expect(window.hasPointerDragScrollingAt({200, 200}), "The pointer is not a hand over what it drags");
        expect(!window.hasPointerDragScrollingAt({150, 50}), "The pointer is a hand beside what it drags");
        scene.scroll->setSupportsPointerDragScrolling(false);
        scene.scroll->setContentSize({2000, 2000});
        SDL_SetModState(SDL_KMOD_LSHIFT);
        scene.wheel(-1);
    });
    settle();
    steps.push_back([&] {
        expect(
            scene.scroll->contentOffset().x > 20 && offset() == before,
            "A notch with Shift did not scroll to the right: " + std::to_string(scene.scroll->contentOffset().x)
        );
        SDL_SetModState(SDL_KMOD_NONE);
        scene.scroll->setContentSize({400, 2000});
    });
    for (int index = 0; index < 5; ++index) {
        steps.push_back([&] { scene.wheel(-0.75f); });
    }
    settle();
    steps.push_back([&] {
        expect(
            offset() > before + 10, "A trackpad did not scroll down: " + std::to_string(offset() - before)
        );
        before = offset();
        scene.finger(SDL_EVENT_FINGER_DOWN, 0.5f, 0.9f);
    });
    for (const float y : {0.85f, 0.75f, 0.65f, 0.6f}) {
        steps.push_back([&, y] { scene.finger(SDL_EVENT_FINGER_MOTION, 0.5f, y); });
    }
    steps.push_back([&] {
        expect(
            offset() > before + 30, "A finger did not drag the content: " + std::to_string(offset() - before)
        );
        scene.finger(SDL_EVENT_FINGER_UP, 0.5f, 0.6f);
        scene.keys->becomeFirstResponder();
        scene.key(SDL_SCANCODE_A, SDL_KMOD_LSHIFT);
        scene.key(SDL_SCANCODE_LEFT, SDL_KMOD_LCTRL);
        scene.key(SDL_SCANCODE_F10, SDL_KMOD_LSHIFT);
    });
    steps.push_back([] {});
    steps.push_back([&] {
        const auto &events = scene.keys->events;
        expect(events.size() == 3, "The first responder did not get the three keys");
        if (events.size() == 3) {
            expect(events[2].key == Key::Menu, "Shift-F10 is not the menu key");
            expect(events[0].characters == "A" && events[0].modifiers == Shift, "Shift+A did not type A");
            expect(
                events[1].key == Key::Left && events[1].characters.empty() &&
                    events[1].modifiers == ControlModifier,
                "Control+Left was not reported"
            );
        }
        expect(!SDL_TextInputActive(scene.host->window()), "Text input is on without a field");
        scene.button(true, 300, 37);
        scene.button(false, 300, 37);
    });
    settle();
    steps.push_back([&] {
        expect(SDL_TextInputActive(scene.host->window()), "A focused field did not turn text input on");
        scene.typed("a\u00F1");
        scene.composing("\U0001F600xy", 1, 1);
    });
    steps.push_back([] {});
    steps.push_back([&] {
        expect(scene.field->text() == "a\u00F1\U0001F600xy", "The composition does not show");
        expect(scene.field->selectedTextRange() == TextRange{4, 1}, "The composition's selection is wrong");
        SDL_Rect area{};
        SDL_GetTextInputArea(scene.host->window(), &area, nullptr);
        expect(
            area.x > 250 && area.y >= 20 && area.y < 54, "The input method does not know the caret's place"
        );
        scene.typed("b");
        scene.key(SDL_SCANCODE_A, SDL_KMOD_LCTRL);
        scene.key(SDL_SCANCODE_X, SDL_KMOD_LCTRL);
        scene.key(SDL_SCANCODE_V, SDL_KMOD_LCTRL);
        scene.key(SDL_SCANCODE_V, SDL_KMOD_LCTRL);
    });
    steps.push_back([] {});
    steps.push_back([&] {
        expect(scene.field->text() == "a\u00F1ba\u00F1b", "Cut and paste failed: " + scene.field->text());
        scene.field->setText("");
    });
    addInputMethodSteps(steps, scene);
    steps.push_back([&] { scene.field->resignFirstResponder(); });
    steps.push_back([] {});
    steps.push_back([&] {
        expect(!SDL_TextInputActive(scene.host->window()), "Text input stayed on");
        SDL_SetWindowSize(scene.host->window(), 900, 500);
    });
    steps.push_back([] {});
    steps.push_back([] {});
    steps.push_back([&] {
        expect(
            scene.controller->view()->bounds().size == lightmorph::Size{900, 500},
            "The root view did not follow the window"
        );
        expect(
            scene.host->windowScene()->traitCollection().horizontalSizeClass ==
                UserInterfaceSizeClass::Regular,
            "A wide window is not regular"
        );
        auto close = scene.event(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
        SDL_PushEvent(&close);
    });

    size_t step = 0;
    scene.host->contentWindow()->eventDispatcher()->addTimer(
        Timer::create(stepInterval, true, [&](Timer &timer) {
            if (step < steps.size()) {
                steps[step++]();
            } else {
                timer.invalidate();
            }
        })
    );
    scene.host->run();
    expect(step == steps.size(), "The window closed before the last step");
    expect(scene.host->device()->validationIssueCount() == 0, "Vulkan validation reported an issue");
    // While it runs, and not only as it ends: a system may kill it.
    if (std::getenv(cacheVariable)) {
        // The checksum and the header every cache has: Mesa's software driver keeps nothing else.
        const auto files = storedPipelines();
        expect(
            std::ranges::any_of(
                files, [](const auto &file) { return std::filesystem::file_size(file) >= 8 + 32; }
            ),
            "The compiled pipelines were not kept"
        );
    }
    scene.host.reset();

    SDL_InitSubSystem(SDL_INIT_VIDEO);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 300);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 40);
    SDL_SetNumberProperty(
        properties,
        SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
        SDL_WINDOW_VULKAN | SDL_WINDOW_TRANSPARENT | SDL_WINDOW_HIDDEN
    );
    options.window = SDLHost::createWindow(properties);
    SDL_DestroyProperties(properties);
    auto panel = SDLHost::create(options, {});
    expect(panel && panel->window() == options.window, "The host did not take the application's window");
    if (panel) {
        const auto size = panel->windowScene()->layer()->bounds().size;
        int width = 0;
        int height = 0;
        SDL_GetWindowSize(options.window, &width, &height);
        expect(width == 300 && height == 40, "The host resized the application's window");
        SDL_GetWindowSizeInPixels(options.window, &width, &height);
        const double scale = SDL_GetWindowDisplayScale(options.window);
        expect(size == lightmorph::Size{width / scale, height / scale}, "The scene does not fill the window");
        expect(
            panel->windowScene()->layer()->backgroundColor().alpha == 0,
            "A transparent window has a background"
        );
        drawsWorkOfAnotherThread(*panel);
        panel.reset();
        expect(SDL_GetWindowID(options.window) != 0, "The host destroyed the application's window");
    }
    SDL_DestroyWindow(options.window);
    expect(
        !std::getenv("VK_LOADER_DRIVERS_SELECT") && !std::getenv("VK_LOADER_DRIVERS_DISABLE"),
        "What the application launches would lack Vulkan drivers"
    );
    SDL_QuitSubSystem(SDL_INIT_VIDEO);

    if (failures == 0) {
        std::cout << "The desktop host's tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
