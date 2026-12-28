//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/WelcomeController/WelcomeController.h"
#include "Morphglass/Animation/ViewAnimation/ViewAnimation.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Scene/BlurFilter.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace morphglass {
namespace detail::welcome {
namespace {
// Measured on macOS 26 and iOS 26.
constexpr double focusing = 0.4;
constexpr double blurRadius = 40;
constexpr double pauseBeforeWriting = 0.65;
constexpr double pauseBeforeAction = 0.9;
constexpr double actionAppears = 0.3;
constexpr double greetingStays = 2.9;
constexpr double greetingChanges = 0.7;
constexpr double leaving = 0.25;

// Parts of the screen.
constexpr double letterOfWidth = 0.028;
constexpr double letterOfPhoneWidth = 0.089;
constexpr double wordCenter = 0.48;
constexpr double phoneWordCenter = 0.45;
constexpr double wordRoom = 0.84;
constexpr double buttonCenter = 0.89;

// Of the foot of a phone.
constexpr double hintInset = 12;
// A swipe this fast goes on, or one through a quarter of the screen.
constexpr double swipeVelocity = 500;
} // namespace

class WelcomeView final : public View {
    public:
    std::function<void()> finished;

    void install(std::vector<WelcomeGreeting> greetings) {
        greetings_ = std::move(greetings);
        setBackgroundColor(Color::systemBackground());
        setClipsToBounds(true);
        const auto self = std::static_pointer_cast<WelcomeView>(shared_from_this());
        const std::weak_ptr<WelcomeView> weak = self;
        word_ = HandwritingView::create();
        addSubview(word_);
        button_ = std::make_shared<Button>();
        // Light glass, whatever the system's appearance, as the picture behind it does not change either.
        button_->setOverrideUserInterfaceStyle(UserInterfaceStyle::Light);
        button_->setAction([weak](auto) {
            if (const auto view = weak.lock()) {
                view->leave();
            }
        });
        hint_ = std::make_shared<Label>();
        hint_->setFont(Font::systemFont(17, FontWeight::Semibold));
        hint_->setTextColor(Color::white());
        hint_->setTextAlignment(TextAlignment::Center);
        hint_->setContentTransition(ContentTransition::opacity());
        for (const auto &view : {std::shared_ptr<View>(button_), std::shared_ptr<View>(hint_)}) {
            view->setAlpha(0);
            addSubview(view);
        }
        pan_ = std::make_shared<PanGestureRecognizer>();
        pan_->addTarget(self, &WelcomeView::handlePan);
        addGestureRecognizer(pan_);
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(self, &WelcomeView::handleHover);
        addGestureRecognizer(hover);
    }

    ~WelcomeView() override {
        if (timer_) {
            timer_->invalidate();
        }
    }

    const std::shared_ptr<HandwritingView> &word() const {
        return word_;
    }

    void setBackground(std::shared_ptr<View> view) {
        if (background_) {
            background_->layer()->setFilters({});
            background_->removeFromSuperview();
        }
        background_ = std::move(view);
        if (background_) {
            insertSubview(background_, 0);
            setBlur();
        }
        setNeedsLayout();
    }

    void leave() {
        if (std::exchange(isLeaving_, true)) {
            return;
        }
        if (timer_) {
            timer_->invalidate();
        }
        const std::weak_ptr<WelcomeView> weak = std::static_pointer_cast<WelcomeView>(shared_from_this());
        View::animate(
            leaving,
            [&] { setAlpha(0); },
            [weak](bool) {
                if (const auto view = weak.lock(); view && view->finished) {
                    view->finished();
                }
            }
        );
    }

    protected:
    void didMoveToWindow() override {
        View::didMoveToWindow();
        if (!window() || started_) {
            return;
        }
        started_ = true;
        focus_ = traitCollection().accessibilityReduceMotion ? 1 : 0;
        setBlur();
        if (focus_ < 1) {
            setNeedsAnimationUpdate();
        } else {
            after(pauseBeforeWriting, &WelcomeView::write);
        }
    }

    bool advanceAnimations(double timestamp) override {
        const bool pending = View::advanceAnimations(timestamp);
        if (focus_ >= 1 || !started_) {
            return pending;
        }
        if (timestamp_) {
            focus_ = std::min(1.0, focus_ + std::max(0.0, timestamp - *timestamp_) / focusing);
        }
        timestamp_ = timestamp;
        setBlur();
        if (focus_ >= 1) {
            after(pauseBeforeWriting, &WelcomeView::write);
        }
        return pending || focus_ < 1;
    }

    void traitCollectionDidChange(const TraitCollection &previous) override {
        View::traitCollectionDidChange(previous);
        setNeedsLayout();
    }

    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        if (background_) {
            background_->setFrame({0, 0, size.width, size.height});
        }
        const bool hasButton = this->hasButton();
        button_->setHidden(!hasButton);
        hint_->setHidden(hasButton);
        pan_->setEnabled(!hasButton);
        // On a tablet, or a phone on its side, it is the shorter side that counts.
        const double letter =
            hasButton ? size.width * letterOfWidth : std::min(size.width, size.height) * letterOfPhoneWidth;
        word_->setLetterHeight(std::max(12.0, letter));
        const double height = word_->sizeThatFits(size).height;
        // A finger may have them lifted, and what is has no frame to set.
        const auto place = [&](View &view, double center, double width, double height) {
            view.setBounds({0, 0, width, height});
            view.setCenter({size.width / 2, center});
        };
        place(
            *word_, size.height * (hasButton ? wordCenter : phoneWordCenter), size.width * wordRoom, height
        );
        if (hasButton) {
            const auto fit = button_->sizeThatFits(size);
            button_->setFrame(
                {(size.width - fit.width) / 2,
                 size.height * buttonCenter - fit.height / 2,
                 fit.width,
                 fit.height}
            );
        } else {
            const auto fit = hint_->sizeThatFits(size);
            const double foot = size.height - std::max(safeAreaInsets().bottom, hintInset);
            place(*hint_, foot - hintInset - fit.height / 2, size.width, fit.height);
        }
    }

    private:
    bool hasButton() const {
        const auto idiom = traitCollection().userInterfaceIdiom;
        return idiom == UserInterfaceIdiom::Phone ? hasPointer_ : idiom != UserInterfaceIdiom::Pad;
    }

    // A narrow window of a computer has the idiom of a phone, but nobody swipes it.
    void handleHover(HoverGestureRecognizer &) {
        if (!std::exchange(hasPointer_, true)) {
            setNeedsLayout();
        }
    }

    const std::string &hintTitle() const {
        const auto &greeting = greetings_[index_];
        return greeting.swipeTitle.empty() ? greeting.actionTitle : greeting.swipeTitle;
    }

    void after(double delay, void (WelcomeView::*step)()) {
        const auto dispatcher = EventDispatcher::eventDispatcherForView(*this);
        if (!dispatcher || isLeaving_) {
            return;
        }
        const std::weak_ptr<WelcomeView> weak = std::static_pointer_cast<WelcomeView>(shared_from_this());
        timer_ = Timer::create(delay, false, [weak, step](Timer &) {
            if (const auto view = weak.lock()) {
                (*view.*step)();
            }
        });
        dispatcher->addTimer(timer_);
    }

    void setBlur() {
        if (!background_) {
            return;
        }
        if (focus_ >= 1) {
            background_->layer()->setFilters({});
            return;
        }
        blur_->setNormalizesEdges(true);
        blur_->setRadius(blurRadius * (1 - ViewAnimation::progress(AnimationCurve::EaseOut, focus_)));
        if (background_->layer()->filters().empty()) {
            background_->layer()->setFilters({blur_});
        }
    }

    void setGreeting(bool animated) {
        const auto &greeting = greetings_[index_];
        if (greeting.strokes) {
            word_->setStrokes(*greeting.strokes, greeting.text, animated);
        } else {
            word_->setText(greeting.text, animated);
        }
        auto configuration = ButtonConfiguration::glass(ButtonConfiguration::Style::ProminentGlass);
        configuration.backgroundColor = Color::white().withAlphaComponent(0.55);
        configuration.title = greeting.actionTitle;
        configuration.foregroundColor = Color::label();
        button_->setConfiguration(configuration);
        hint_->setText(hintTitle());
        setNeedsLayout();
    }

    void write() {
        if (greetings_.empty()) {
            return;
        }
        setGreeting(false);
        layoutIfNeeded();
        const std::weak_ptr<WelcomeView> weak = std::static_pointer_cast<WelcomeView>(shared_from_this());
        word_->write(hasButton() ? HandwritingStart::Line : HandwritingStart::Drop, [weak] {
            if (const auto view = weak.lock()) {
                view->after(pauseBeforeAction, &WelcomeView::showAction);
            }
        });
    }

    void showAction() {
        View::animate(actionAppears, [&] {
            button_->setAlpha(1);
            hint_->setAlpha(1);
        });
        waitForNext();
    }

    void waitForNext() {
        if (greetings_.size() > 1) {
            after(greetingStays, &WelcomeView::showNext);
        }
    }

    void showNext() {
        index_ = (index_ + 1) % greetings_.size();
        View::animate(greetingChanges, [&] {
            setGreeting(true);
            layoutIfNeeded();
        });
        after(greetingChanges, &WelcomeView::waitForNext);
    }

    // All of it goes up with the finger, and fades.
    void handlePan(PanGestureRecognizer &recognizer) {
        const auto self = shared_from_this();
        const double height = std::max(1.0, bounds().size.height);
        const double up =
            std::max(0.0, -recognizer.translationInView(superview()).value_or(lightmorph::Point{}).y);
        switch (recognizer.state()) {
            case GestureState::Began:
            case GestureState::Changed:
                lift(up / height);
                break;
            case GestureState::Ended:
                if (up > height / 4 ||
                    -recognizer.velocityInView(superview()).value_or(lightmorph::Point{}).y > swipeVelocity) {
                    leave();
                    View::animate(leaving, [&] { lift(0.5); });
                    break;
                }
                [[fallthrough]];
            case GestureState::Cancelled:
                View::animate(0.3, [&] { lift(0); });
                break;
            default:
                break;
        }
    }

    void lift(double part) {
        const double offset = -part * bounds().size.height;
        for (const auto &view : {std::shared_ptr<View>(word_), std::shared_ptr<View>(hint_)}) {
            view->setTransform(lightmorph::Transform3D::translation(0, offset, 0));
        }
        if (hint_->alpha() > 0) {
            hint_->setAlpha(std::max(0.01, 1 - 3 * part));
        }
    }

    std::vector<WelcomeGreeting> greetings_;
    size_t index_ = 0;
    bool hasPointer_ = false;
    std::shared_ptr<View> background_;
    std::shared_ptr<HandwritingView> word_;
    std::shared_ptr<Button> button_;
    std::shared_ptr<Label> hint_;
    std::shared_ptr<PanGestureRecognizer> pan_;
    std::shared_ptr<lightmorph::BlurFilter> blur_ = std::make_shared<lightmorph::BlurFilter>();
    std::shared_ptr<Timer> timer_;
    double focus_ = 0;
    std::optional<double> timestamp_;
    bool started_ = false;
    bool isLeaving_ = false;
};
} // namespace detail::welcome

using detail::welcome::WelcomeView;

WelcomeController::WelcomeController() = default;

WelcomeController::~WelcomeController() = default;

std::shared_ptr<WelcomeController>
WelcomeController::create(std::vector<WelcomeGreeting> greetings, std::function<void()> finished) {
    const auto controller = std::shared_ptr<WelcomeController>(new WelcomeController());
    controller->finished_ = std::move(finished);
    controller->welcomeView_ = std::make_shared<WelcomeView>();
    controller->welcomeView_->install(std::move(greetings));
    controller->setModalPresentationStyle(PresentationStyle::OverFullScreen);
    controller->setModalPresentationCapturesStatusBarAppearance(true);
    const std::weak_ptr<WelcomeController> weak = controller;
    controller->welcomeView_->finished = [weak] {
        const auto self = weak.lock();
        if (!self) {
            return;
        }
        auto finished = std::exchange(self->finished_, {});
        if (self->presentingViewController()) {
            self->dismiss(false, [finished = std::move(finished)](bool) {
                if (finished) {
                    finished();
                }
            });
        } else if (finished) {
            finished();
        }
    };
    return controller;
}

void WelcomeController::loadView() {
    setView(welcomeView_);
}

void WelcomeController::setBackgroundView(std::shared_ptr<View> view) {
    welcomeView_->setBackground(std::move(view));
}

const std::shared_ptr<HandwritingView> &WelcomeController::handwritingView() const {
    return welcomeView_->word();
}

void WelcomeController::finish() {
    welcomeView_->leave();
}

bool WelcomeController::handleKeyEvent(const KeyEvent &event) {
    if (event.pressed && !event.repeats && event.key == Key::Return) {
        finish();
        return true;
    }
    return ViewController::handleKeyEvent(event);
}
} // namespace morphglass
