//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/FaceScan/FaceScanDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/FaceEnrollmentView/FaceEnrollmentView.h"
#include "Morphglass/Views/FaceScanView/FaceScanView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include <functional>
#include <string>

using namespace morphglass;

namespace {
constexpr lightmorph::Size closedIsland{124, 36};
constexpr double openIsland = 148;
constexpr double glyphSide = 76;
constexpr lightmorph::Size buttonSize{150, 44};
constexpr double gap = 16;

std::shared_ptr<Button> makeButton(std::string title, std::function<void()> action) {
    auto button = std::make_shared<Button>(ButtonType::System);
    auto configuration = ButtonConfiguration::glass(ButtonConfiguration::Style::Glass);
    configuration.title = std::move(title);
    button->setConfiguration(std::move(configuration));
    button->setAction([action = std::move(action)](const auto &) { action(); });
    return button;
}

// What both faces of the page share: something that takes a while, and two buttons under it.
class Steps : public View {
    public:
    ~Steps() override {
        if (timer_) {
            timer_->invalidate();
        }
    }

    protected:
    void addButton(std::string title, std::function<void()> action) {
        buttons_.push_back(makeButton(std::move(title), std::move(action)));
        addSubview(buttons_.back());
    }

    // In place of what was going to happen.
    void after(double seconds, std::function<void()> action) {
        if (timer_) {
            timer_->invalidate();
        }
        timer_ = Timer::create(seconds, false, [action = std::move(action)](Timer &) { action(); });
        if (const auto dispatcher = EventDispatcher::eventDispatcherForView(*this)) {
            dispatcher->addTimer(timer_);
        }
    }

    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const auto count = static_cast<double>(buttons_.size());
        double x = (size.width - count * buttonSize.width - (count - 1) * gap) / 2;
        for (const auto &button : buttons_) {
            button->setFrame({x, size.height - buttonSize.height, buttonSize.width, buttonSize.height});
            x += buttonSize.width + gap;
        }
    }

    private:
    std::vector<std::shared_ptr<Button>> buttons_;
    std::shared_ptr<Timer> timer_;
};

class Island final : public Steps {
    public:
    void install(std::shared_ptr<Label> caption) {
        caption_ = std::move(caption);
        island_->setBackgroundColor(Color::black());
        island_->setClipsToBounds(true);
        island_->setCornerConfiguration(CornerConfiguration::capsule(44));
        glyph_->setTintColor(Color::systemGreen());
        glyph_->setAlpha(0);
        island_->addSubview(glyph_);
        addSubview(island_);
        addButton("Look at It", [this] { look(FaceScanState::Recognized); });
        addButton("Someone Else", [this] { look(FaceScanState::Failed); });
    }

    protected:
    void layoutSubviews() override {
        Steps::layoutSubviews();
        place();
    }

    private:
    void place() {
        const auto size = open_ ? lightmorph::Size{openIsland, openIsland} : closedIsland;
        island_->setFrame({(bounds().size.width - size.width) / 2, 0, size.width, size.height});
        const double side = open_ ? glyphSide : closedIsland.height / 2;
        glyph_->setFrame({(size.width - side) / 2, (size.height - side) / 2, side, side});
        glyph_->setAlpha(open_ ? 1 : 0);
    }

    void setOpen(bool open) {
        open_ = open;
        View::animateSpring(
            open ? 0.42 : 0.38,
            open ? 0.2 : 0,
            0,
            0,
            {},
            [this] { place(); },
            [this](bool) {
                if (!open_) {
                    glyph_->setState(FaceScanState::Idle);
                }
            }
        );
    }

    void look(FaceScanState end) {
        caption_->setText("Looking for you…");
        glyph_->setState(FaceScanState::Scanning, true);
        setOpen(true);
        after(1.6, [this, end] {
            glyph_->setState(end, true, [this, end](bool finished) {
                if (!finished) {
                    return;
                }
                caption_->setText(end == FaceScanState::Recognized ? "Unlocked" : "Try again");
                after(end == FaceScanState::Recognized ? 0.4 : 0.8, [this] { setOpen(false); });
            });
        });
    }

    bool open_ = false;
    std::shared_ptr<View> island_ = std::make_shared<View>();
    std::shared_ptr<FaceScanView> glyph_ = FaceScanView::create();
    std::shared_ptr<Label> caption_;
};

class Enrollment final : public Steps {
    public:
    void install(std::shared_ptr<Label> caption) {
        caption_ = std::move(caption);
        // In place of the camera.
        const auto person = std::make_shared<ImageView>(Image::systemNamed("person.fill"));
        person->setTintColor(Color::secondaryLabel());
        person_ = person;
        enrollment_->contentView()->setBackgroundColor(Color::secondarySystemFill());
        enrollment_->contentView()->addSubview(person);
        enrollment_->setTintColor(Color::systemGreen());
        addSubview(enrollment_);
        addButton("Turn the Head", [this] { begin(); });
    }

    protected:
    void layoutSubviews() override {
        Steps::layoutSubviews();
        const double side = bounds().size.height - buttonSize.height - gap;
        enrollment_->setFrame({(bounds().size.width - side) / 2, 0, side, side});
        enrollment_->layoutIfNeeded();
        const auto inner = enrollment_->contentView()->bounds().size;
        person_->setFrame({inner.width * 0.2, inner.height * 0.2, inner.width * 0.6, inner.height * 0.6});
    }

    private:
    void begin() {
        enrollment_->setFinished(false, true);
        for (size_t sector = 0; sector < FaceEnrollmentView::sectorCount; ++sector) {
            enrollment_->setCaptured(sector, false, true);
        }
        caption_->setText("Move your head slowly to complete the circle");
        after(0.5, [this] { capture(0); });
    }

    void capture(size_t sector) {
        if (sector == FaceEnrollmentView::sectorCount) {
            enrollment_->setFinished(true, true);
            caption_->setText("Your face is ready");
            return;
        }
        enrollment_->setCaptured(sector, true, true);
        after(0.45, [this, sector] { capture(sector + 1); });
    }

    std::shared_ptr<FaceEnrollmentView> enrollment_ = FaceEnrollmentView::create();
    std::shared_ptr<View> person_;
    std::shared_ptr<Label> caption_;
};
} // namespace

std::shared_ptr<ViewController> makeFaceScanDemo() {
    const auto island = std::make_shared<Island>();
    const auto islandCaption = makeStageCaption("The corners meet, turn and close around a check mark");
    island->install(islandCaption);
    const auto enrollment = std::make_shared<Enrollment>();
    const auto enrollmentCaption = makeStageCaption("The marks fill as the head turns to each side");
    enrollment->install(enrollmentCaption);
    return makeGalleryStage(
        {{.title = "Recognition",
          .content = island,
          .size = lightmorph::Size{2 * buttonSize.width + gap, openIsland + gap + buttonSize.height},
          .photograph = GalleryWallpaper::Mountains,
          .caption = islandCaption},
         {.title = "Enrollment",
          .content = enrollment,
          .size = lightmorph::Size{2 * buttonSize.width + gap, 220 + gap + buttonSize.height},
          .caption = enrollmentCaption}}
    );
}
