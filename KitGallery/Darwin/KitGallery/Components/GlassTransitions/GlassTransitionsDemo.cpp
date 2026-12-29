//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/GlassTransitions/GlassTransitionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Animation/MatchedGeometry.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"

using namespace morphglass;

namespace {
constexpr double toolSize = 60;
constexpr double toolSpacing = 14;

std::shared_ptr<ImageView> symbol(const char *name) {
    auto image = std::make_shared<ImageView>(Image::systemNamed(name));
    image->setContentGravity(lightmorph::ContentGravity::ResizeAspect);
    image->setTintColor(Color::label());
    image->setUserInteractionEnabled(false);
    return image;
}

std::shared_ptr<VisualEffectView> glass(double radius) {
    const auto effect = GlassEffect::effectWithStyle(GlassEffectStyle::Regular);
    effect->setInteractive(true);
    auto view = std::make_shared<VisualEffectView>(effect);
    view->setContinuousCornerRadius(radius);
    return view;
}

// Calls `toggle` of a stage.
template <class Stage>
void toggleWhenTapped(const std::shared_ptr<View> &view, const std::shared_ptr<Stage> &stage) {
    const auto tap = std::make_shared<TapGestureRecognizer>();
    tap->addTarget(stage, &Stage::toggle);
    view->addGestureRecognizer(tap);
}

// A container of glass over the photograph of the page.
class Stage : public View {
    protected:
    void install(double spacing) {
        container_ = std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing(spacing));
        addSubview(container_);
    }

    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        container_->setFrame({0, 0, size.width, size.height});
    }

    std::shared_ptr<VisualEffectView> container_;
};

// The first one shows and hides the others.
class Tools final : public Stage {
    public:
    static std::shared_ptr<Tools> create(GlassEffectTransition transition) {
        auto view = std::make_shared<Tools>();
        view->install(24);
        view->transition_ = transition;
        for (const auto *name : {"pencil", "scissors", "paintbrush", "eyedropper"}) {
            auto tool = glass(toolSize / 2);
            const auto image = symbol(name);
            image->setFrame({18, 18, toolSize - 36, toolSize - 36});
            tool->contentView()->addSubview(image);
            view->container_->contentView()->addSubview(tool);
            tool->setHidden(!view->tools_.empty());
            view->tools_.push_back(tool);
        }
        toggleWhenTapped(view->tools_.front(), view);
        return view;
    }

    void toggle() {
        shown_ = !shown_;
        for (size_t index = 1; index < tools_.size(); ++index) {
            tools_[index]->setGlassHidden(!shown_, transition_, Animation::bouncy(0.5), [this] {
                setNeedsLayout();
            });
        }
    }

    protected:
    void layoutSubviews() override {
        Stage::layoutSubviews();
        const auto size = bounds().size;
        const double count = shown_ ? static_cast<double>(tools_.size()) : 1;
        double left = std::round((size.width - count * toolSize - (count - 1) * toolSpacing) / 2);
        for (const auto &tool : tools_) {
            if (tool->isHidden() || tool->isLeaving()) {
                continue;
            }
            tool->setFrame({left, (size.height - toolSize) / 2, toolSize, toolSize});
            left += toolSize + toolSpacing;
        }
    }

    private:
    std::vector<std::shared_ptr<VisualEffectView>> tools_;
    GlassEffectTransition transition_ = GlassEffectTransition::MatchedGeometry;
    bool shown_ = false;
};

// A button that is the same glass as the panel that it opens.
class Panel final : public Stage {
    public:
    static std::shared_ptr<Panel> create() {
        auto view = std::make_shared<Panel>();
        view->install(0);
        const auto button = glass(toolSize / 2);
        const auto plus = symbol("plus");
        plus->setFrame({18, 18, toolSize - 36, toolSize - 36});
        button->contentView()->addSubview(plus);
        const auto panel = glass(30);
        // What the panel has no room for yet does not show.
        panel->contentView()->setClipsToBounds(true);
        panel->contentView()->layer()->setCornerRadius(30);
        double left = 24;
        for (const auto *name : {"camera", "photo", "doc", "location.fill"}) {
            const auto image = symbol(name);
            image->setFrame({left, 38, 28, 28});
            panel->contentView()->addSubview(image);
            left += 56;
        }
        view->forms_ = {button, panel};
        for (const auto &form : view->forms_) {
            view->container_->contentView()->addSubview(form);
            toggleWhenTapped(form, view);
        }
        view->geometry_ = MatchedGeometry::create({button, panel});
        return view;
    }

    void toggle() {
        geometry_->show(1 - geometry_->shownIndex(), Animation::bouncy(0.5));
    }

    protected:
    void layoutSubviews() override {
        Stage::layoutSubviews();
        const auto size = bounds().size;
        // The matched geometry has them while they are on their way.
        if (size == laidOut_) {
            return;
        }
        laidOut_ = size;
        forms_[0]->setFrame({(size.width - toolSize) / 2, (size.height - toolSize) / 2, toolSize, toolSize});
        forms_[1]->setFrame({(size.width - 244) / 2, (size.height - 104) / 2, 244, 104});
    }

    private:
    std::vector<std::shared_ptr<View>> forms_;
    std::shared_ptr<MatchedGeometry> geometry_;
    lightmorph::Size laidOut_;
};

// Two and two, until one is tapped.
class Unions final : public Stage {
    public:
    static std::shared_ptr<Unions> create() {
        auto view = std::make_shared<Unions>();
        view->install(0);
        for (const auto *name : {"bold", "italic", "text.alignleft", "text.aligncenter"}) {
            auto tool = glass(toolSize / 2);
            const auto image = symbol(name);
            image->setFrame({18, 18, toolSize - 36, toolSize - 36});
            tool->contentView()->addSubview(image);
            view->container_->contentView()->addSubview(tool);
            toggleWhenTapped(tool, view);
            view->tools_.push_back(tool);
        }
        view->toggle();
        return view;
    }

    void toggle() {
        united_ = !united_;
        for (size_t index = 0; index < tools_.size(); ++index) {
            tools_[index]->setGlassUnionIdentifier(
                united_ ? std::optional<std::string>(index < 2 ? "style" : "alignment") : std::nullopt
            );
        }
    }

    protected:
    void layoutSubviews() override {
        Stage::layoutSubviews();
        const auto size = bounds().size;
        const double width = tools_.size() * toolSize + 3 * toolSpacing;
        double left = std::round((size.width - width) / 2);
        for (const auto &tool : tools_) {
            tool->setFrame({left, (size.height - toolSize) / 2, toolSize, toolSize});
            left += toolSize + toolSpacing;
        }
    }

    private:
    std::vector<std::shared_ptr<VisualEffectView>> tools_;
    bool united_ = false;
};
} // namespace

std::shared_ptr<ViewController> makeGlassTransitionsDemo() {
    return makeGalleryStage(
        {{.title = "Matched",
          .content = Tools::create(GlassEffectTransition::MatchedGeometry),
          .photograph = GalleryWallpaper::Dunes},
         {.title = "Materialize",
          .content = Tools::create(GlassEffectTransition::Materialize),
          .photograph = GalleryWallpaper::Sky},
         {.title = "Morph", .content = Panel::create(), .photograph = GalleryWallpaper::Sunset},
         {.title = "Union", .content = Unions::create(), .photograph = GalleryWallpaper::Mountains}}
    );
}
