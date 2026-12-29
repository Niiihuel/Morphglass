//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/MatchedGeometry/MatchedGeometryDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Animation/MatchedGeometry.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>

using namespace morphglass;

namespace {
// A small player that becomes a large one: the cover, the title and the panel each are the same thing in
// both.
class Player final : public View {
    public:
    static std::shared_ptr<Player> create() {
        auto view = std::make_shared<Player>();
        view->install();
        return view;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        // The matched geometry has them while they are on their way.
        if (size == laidOut_) {
            return;
        }
        laidOut_ = size;
        const double small = 64;
        const double top = (size.height - small) / 2;
        const auto place = [](const std::shared_ptr<View> &view, lightmorph::Rect frame) {
            view->setFrame(frame);
        };
        const auto name = titles_[0]->sizeThatFits({});
        const auto largeName = titles_[1]->sizeThatFits({});
        place(panels_[0], {16, top, size.width - 32, small});
        place(covers_[0], {24, top + 8, 48, 48});
        place(titles_[0], {84, top + (small - name.height) / 2, name.width, name.height});
        const double cover = std::max(1.0, std::min(size.height - 110, size.width - 80));
        place(panels_[1], {16, 16, size.width - 32, size.height - 32});
        place(covers_[1], {(size.width - cover) / 2, 32, cover, cover});
        place(
            titles_[1], {(size.width - largeName.width) / 2, 44 + cover, largeName.width, largeName.height}
        );
    }

    private:
    void install() {
        const auto bundle = galleryResourceBundle();
        const auto image = bundle ? Image::named("Wallpapers/SunsetLight", *bundle) : nullptr;
        for (const bool large : {false, true}) {
            auto panel = std::make_shared<View>();
            panel->setBackgroundColor(Color::tertiarySystemBackground());
            panel->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            panel->layer()->setCornerRadius(large ? 28 : 22);
            addSubview(panel);
            panels_.push_back(panel);
        }
        for (const bool large : {false, true}) {
            auto cover = std::make_shared<ImageView>(image);
            cover->setClipsToBounds(true);
            cover->setContentGravity(lightmorph::ContentGravity::ResizeAspectFill);
            cover->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
            cover->layer()->setCornerRadius(large ? 20 : 12);
            addSubview(cover);
            covers_.push_back(cover);
        }
        for (const bool large : {false, true}) {
            auto title = std::make_shared<Label>();
            title->setText("Last Light");
            title->setFont(Font::systemFont(large ? 24 : 17, FontWeight::Semibold));
            title->layer()->setContentGravity(lightmorph::ContentGravity::Center);
            addSubview(title);
            titles_.push_back(title);
        }
        for (const auto *views : {&panels_, &covers_, &titles_}) {
            matched_.push_back(MatchedGeometry::create({views->begin(), views->end()}));
        }
        matched_.back()->setMatchesSize(false);
        auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(std::static_pointer_cast<Player>(shared_from_this()), &Player::toggle);
        addGestureRecognizer(tap);
    }

    void toggle(TapGestureRecognizer &) {
        for (const auto &matched : matched_) {
            matched->show(1 - matched->shownIndex(), Animation::bouncy(0.5));
        }
    }

    lightmorph::Size laidOut_;
    std::vector<std::shared_ptr<View>> panels_;
    std::vector<std::shared_ptr<View>> covers_;
    std::vector<std::shared_ptr<View>> titles_;
    std::vector<std::shared_ptr<MatchedGeometry>> matched_;
};
} // namespace

std::shared_ptr<ViewController> makeMatchedGeometryDemo() {
    return makeGalleryStage(
        {{.content = Player::create(),
          .size = lightmorph::Size{360, 400},
          .caption = makeStageCaption("Tap the player")}}
    );
}
