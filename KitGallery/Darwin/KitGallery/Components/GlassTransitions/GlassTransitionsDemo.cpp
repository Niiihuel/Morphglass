//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/GlassTransitions/GlassTransitionsDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Animation/MatchedGeometry.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/VisualEffects/GlassContainerEffect.h"
#include "Morphglass/VisualEffects/GlassEffect.h"
#include <array>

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

// A picture with a container of glass over it.
class Stage : public View {
    protected:
    void install(GalleryWallpaper wallpaper, double spacing) {
        wallpaper_ = std::make_shared<GalleryWallpaperView>(wallpaper);
        container_ = std::make_shared<VisualEffectView>(GlassContainerEffect::effectWithSpacing(spacing));
        addSubview(wallpaper_);
        addSubview(container_);
    }

    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        wallpaper_->setFrame({0, 0, size.width, size.height});
        container_->setFrame({0, 0, size.width, size.height});
    }

    std::shared_ptr<GalleryWallpaperView> wallpaper_;
    std::shared_ptr<VisualEffectView> container_;
};

// The first one shows and hides the others.
class Tools final : public Stage {
    public:
    static std::shared_ptr<Tools> create() {
        auto view = std::make_shared<Tools>();
        view->install(GalleryWallpaper::Dunes, 24);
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

    void setTransition(GlassEffectTransition transition) {
        transition_ = transition;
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
        view->install(GalleryWallpaper::Sunset, 0);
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
        forms_[0]->setFrame({24, size.height - toolSize - 24, toolSize, toolSize});
        forms_[1]->setFrame({24, size.height - 104 - 24, 244, 104});
    }

    private:
    std::vector<std::shared_ptr<View>> forms_;
    std::shared_ptr<MatchedGeometry> geometry_;
    lightmorph::Size laidOut_;
};

// Two and two.
class Unions final : public Stage {
    public:
    static std::shared_ptr<Unions> create() {
        auto view = std::make_shared<Unions>();
        view->install(GalleryWallpaper::Mountains, 0);
        for (const auto *name : {"bold", "italic", "text.alignleft", "text.aligncenter"}) {
            auto tool = glass(toolSize / 2);
            const auto image = symbol(name);
            image->setFrame({18, 18, toolSize - 36, toolSize - 36});
            tool->contentView()->addSubview(image);
            view->container_->contentView()->addSubview(tool);
            view->tools_.push_back(tool);
        }
        view->setUnited(true);
        return view;
    }

    void setUnited(bool united) {
        for (size_t index = 0; index < tools_.size(); ++index) {
            tools_[index]->setGlassUnionIdentifier(
                united ? std::optional<std::string>(index < 2 ? "style" : "alignment") : std::nullopt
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
};
} // namespace

std::vector<GallerySection> glassTransitionsDemoSections() {
    const auto tools = Tools::create();
    const auto transition = std::make_shared<SegmentedControl>();
    transition->setSegments({{"Matched"}, {"Materialize"}, {"Identity"}});
    transition->setSelectedSegmentIndex(0);
    transition->addAction(
        [weak = std::weak_ptr(tools)](const std::shared_ptr<Control> &sender) {
            constexpr std::array transitions{
                GlassEffectTransition::MatchedGeometry,
                GlassEffectTransition::Materialize,
                GlassEffectTransition::Identity
            };
            const auto index = std::static_pointer_cast<SegmentedControl>(sender)->selectedSegmentIndex();
            if (const auto self = weak.lock()) {
                self->setTransition(transitions.at(index.value_or(0)));
            }
        },
        ControlEvent::ValueChanged
    );
    const auto unions = Unions::create();
    const auto united = std::make_shared<Switch>();
    united->setOn(true);
    united->addAction(
        [weak = std::weak_ptr(unions)](const std::shared_ptr<Control> &sender) {
            if (const auto self = weak.lock()) {
                self->setUnited(std::static_pointer_cast<Switch>(sender)->isOn());
            }
        },
        ControlEvent::ValueChanged
    );
    return {
        {"Out of the Nearest Glass",
         {GalleryRow::card(tools, 180), GalleryRow::sample(transition, 32)},
         "Tap the pencil."},
        {"One Into Another", {GalleryRow::card(Panel::create(), 200)}, "Tap the button, and then the panel."},
        {"Unions", {GalleryRow::card(unions, 140), GalleryRow::value("United", united)}, {}},
    };
}
