//
//  Created by ktiays on 2026/11/14.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Pointer/PointerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Application/WindowScene.h"
#include "Morphglass/Interactions/PointerInteraction/PointerInteraction.h"
#include "Morphglass/Interactions/TargetedPreview/TargetedPreview.h"
#include "Morphglass/Views/LabeledContent/LabeledContent.h"
#include "Morphglass/Views/Switch/Switch.h"
#include <functional>
#include <string>
#include <vector>

using namespace morphglass;

namespace {
using Style = std::function<std::optional<PointerStyle>(const TargetedPreview &)>;

// The whole view is one region, with its style.
class StyleDelegate final : public PointerInteractionDelegate {
    public:
    explicit StyleDelegate(Style style) : style_(std::move(style)) {}

    std::optional<PointerStyle>
    styleForRegion(PointerInteraction &interaction, const std::shared_ptr<PointerRegion> &) override {
        const auto view = interaction.view();
        return view ? style_(TargetedPreview(view)) : std::nullopt;
    }

    private:
    Style style_;
};

// Each of the views inside is a region, highlighted with its corners.
class CellsDelegate final : public PointerInteractionDelegate {
    public:
    std::shared_ptr<PointerRegion> regionForRequest(
        PointerInteraction &interaction,
        const PointerRegionRequest &request,
        const std::shared_ptr<PointerRegion> &
    ) override {
        const auto view = interaction.view();
        const auto &cells = view ? view->subviews() : std::vector<std::shared_ptr<View>>{};
        for (size_t index = 0; index < cells.size(); ++index) {
            const auto frame = cells[index]->frame();
            const double x = request.location.x - frame.origin.x;
            const double y = request.location.y - frame.origin.y;
            if (x >= 0 && y >= 0 && x < frame.size.width && y < frame.size.height) {
                return PointerRegion::regionWithRect(frame, "cell." + std::to_string(index));
            }
        }
        return nullptr;
    }

    std::optional<PointerStyle>
    styleForRegion(PointerInteraction &interaction, const std::shared_ptr<PointerRegion> &region) override {
        const auto view = interaction.view();
        // The shape is in the preview's container: the superview.
        const auto origin =
            view && region ? view->convertPointToSuperview(region->rect().origin) : std::nullopt;
        if (!origin) {
            return std::nullopt;
        }
        return PointerStyle::styleWithEffect(
            PointerHighlightEffect::effectWithPreview(TargetedPreview(view)),
            PointerShape::shapeWithRoundedRect(
                {origin->x, origin->y, region->rect().size.width, region->rect().size.height}, 16
            )
        );
    }
};

// Nine cells that share one interaction.
class Cells final : public View {
    public:
    static std::shared_ptr<Cells> create() {
        auto view = std::make_shared<Cells>();
        for (int index = 0; index < 9; ++index) {
            const auto cell = std::make_shared<View>();
            cell->setBackgroundColor(Color::tertiarySystemFill());
            cell->setCornerConfiguration(CornerConfiguration::corners(16));
            view->addSubview(cell);
        }
        view->addInteraction(std::make_shared<PointerInteraction>(view->delegate_));
        return view;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        constexpr double gap = 12;
        const double width = (bounds().size.width - 2 * gap) / 3;
        const double height = (bounds().size.height - 2 * gap) / 3;
        for (size_t index = 0; index < subviews().size(); ++index) {
            subviews()[index]->setFrame(
                {double(index % 3) * (width + gap), double(index / 3) * (height + gap), width, height}
            );
        }
    }

    private:
    std::shared_ptr<CellsDelegate> delegate_ = std::make_shared<CellsDelegate>();
};

// A view with its name in the middle, that keeps the delegate of its pointer.
class Target final : public View {
    public:
    static std::shared_ptr<Target> create(std::string name, Color color, Style style) {
        auto view = std::make_shared<Target>();
        view->setBackgroundColor(std::move(color));
        view->setCornerConfiguration(CornerConfiguration::corners(16));
        view->label_->setText(std::move(name));
        view->label_->setFont(Font::systemFont(15, FontWeight::Semibold));
        view->label_->setTextColor(Color::white());
        view->label_->setTextAlignment(TextAlignment::Center);
        view->addSubview(view->label_);
        view->delegate_ = std::make_shared<StyleDelegate>(std::move(style));
        view->addInteraction(std::make_shared<PointerInteraction>(view->delegate_));
        return view;
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        label_->setFrame({0, 0, bounds().size.width, bounds().size.height});
    }

    private:
    std::shared_ptr<Label> label_ = std::make_shared<Label>();
    std::shared_ptr<PointerInteractionDelegate> delegate_;
};

// Whether Morphglass draws its pointer in place of the system's. Off by default: while it is, the host turns
// the presses of a mouse into touches.
class PointerSwitch final : public Switch {
    public:
    void install() {
        addAction(
            [](const std::shared_ptr<Control> &sender) {
                const auto window = sender->window();
                if (const auto scene = window ? window->windowScene() : nullptr) {
                    scene->setPrefersDrawnPointer(std::static_pointer_cast<Switch>(sender)->isOn());
                }
            },
            ControlEvent::ValueChanged
        );
    }

    protected:
    void didMoveToWindow() override {
        Switch::didMoveToWindow();
        if (const auto scene = window() ? window()->windowScene() : nullptr) {
            setOn(scene->prefersDrawnPointer());
        }
    }
};
} // namespace

std::shared_ptr<ViewController> makePointerDemo() {
    auto effects = GalleryStagePane::grid(
        {},
        {Target::create(
             "Highlight",
             Color::systemTeal(),
             [](const auto &preview) {
                 return PointerStyle::styleWithEffect(PointerHighlightEffect::effectWithPreview(preview));
             }
         ),
         Target::create(
             "Lift",
             Color::systemOrange(),
             [](const auto &preview) {
                 return PointerStyle::styleWithEffect(PointerLiftEffect::effectWithPreview(preview));
             }
         ),
         Target::create(
             "Hover",
             Color::systemPurple(),
             [](const auto &preview) {
                 const auto effect = PointerHoverEffect::effectWithPreview(preview);
                 effect->setPrefersShadow(true);
                 return PointerStyle::styleWithEffect(effect);
             }
         ),
         Target::create(
             "Text",
             Color::systemIndigo(),
             [](const auto &) {
                 return PointerStyle::styleWithShape(
                     PointerShape::beamWithPreferredLength(22, Axis::Vertical), Axis::Vertical
                 );
             }
         )},
        2,
        {150, 90}
    );
    const auto drawn = std::make_shared<PointerSwitch>();
    drawn->install();
    return makeGalleryStage(
        {GalleryStagePane::column(
             "Effects",
             {{effects.content, *effects.size},
              {LabeledContent::create("Morphglass's Pointer", std::shared_ptr<View>(drawn)), {312, 34}}}
         ),
         {.title = "Regions", .content = Cells::create(), .size = lightmorph::Size{320, 240}}}
    );
}
