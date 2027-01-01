//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Tests/Support/ComponentScene.h"
#include "Tests/Support/ScrollInput.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Controllers/Presentation/SheetPresentationController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Source/Glass/GlassMaterialProvider/GlassMaterialProvider.h"
#include "Morphglass/Views/VisualEffectView/BackdropSourceView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Scene/BackdropLayer.h"
#include <algorithm>
#include <array>
#include <iostream>

using namespace morphglass;
using namespace morphglass::testing;

namespace {
struct Stage : ComponentScene {
    std::shared_ptr<View> source = std::make_shared<View>();
    std::shared_ptr<ViewController> content = std::make_shared<ViewController>();

    Stage() : ComponentScene({1000, 700}) {
        root->view()->addSubview(source);
        content->setModalPresentationStyle(PresentationStyle::Popover);
        content->setPreferredContentSize({240, 160});
    }

    // Opens it from a source and returns its frame.
    lightmorph::Rect
    open(lightmorph::Rect from, PopoverArrowDirection permitted = PopoverArrowDirection::Any) {
        source->setFrame(from);
        const auto popover = content->popoverPresentationController();
        popover->setSourceView(source);
        popover->setPermittedArrowDirections(permitted);
        popover->setAdaptsToSheet(false);
        root->present(content);
        advance(1);
        return popover->frameOfPresentedViewInContainerView();
    }

    PopoverArrowDirection direction() const {
        return content->popoverPresentationController()->arrowDirection();
    }
};

void opensNextToItsSource() {
    Stage below;
    auto frame = below.open({400, 100, 60, 40});
    require(
        below.direction() == PopoverArrowDirection::Up && frame.origin.y >= 140, "Below, with room there"
    );
    require(near(frame.origin.x + frame.size.width / 2, 430), "Centered on the source");
    require(frame.size == lightmorph::Size{240, 173}, "At its preferred size, with the arrow beyond it");
    require(near(below.content->view()->bounds().size.height, 160), "Which is not the content's");
    Stage above;
    frame = above.open({400, 600, 60, 40});
    require(
        above.direction() == PopoverArrowDirection::Down && near(frame.origin.y + frame.size.height, 600),
        "Above, at the bottom"
    );
    Stage side;
    frame = side.open({900, 300, 60, 40}, PopoverArrowDirection::Left | PopoverArrowDirection::Right);
    require(
        side.direction() == PopoverArrowDirection::Right && frame.origin.x + 240 <= 900, "Only at a side"
    );
    Stage corner;
    frame = corner.open({970, 10, 20, 20});
    require(frame.origin.x + frame.size.width <= 990, "Inside the margins");
    corner.content->setPreferredContentSize({300, 200});
    corner.advance(1);
    const auto view = corner.content->popoverPresentationController()->presentedView();
    require(near(view->bounds().size.width, 313), "It follows the preferred size");
}

// The sides that iOS 27 takes for sources in columns and rows of a screen.
void takesTheSideOfApples() {
    using Direction = PopoverArrowDirection;
    constexpr auto below = Direction::Up, above = Direction::Down, right = Direction::Left,
                   left = Direction::Right;

    struct Case {
        lightmorph::Size screen;
        EdgeInsets safe;
        lightmorph::Size content;
        std::array<double, 5> rows;
        std::array<std::array<Direction, 3>, 5> sides;
    };

    const EdgeInsets phone{62, 0, 34, 0}, pad{32, 0, 20, 0};
    const std::array<double, 5> phoneRows{70, 243.5, 417, 590.5, 764}, padRows{70, 327.5, 585, 842.5, 1100};
    const std::array<Direction, 3> beside{right, above, left}, tall{right, right, left};
    for (const auto &[screen, safe, content, rows, sides] : {
             Case{
                 {402, 874},
                 phone,
                 {220, 160},
                 phoneRows,
                 {{{right, below, left}, beside, beside, beside, beside}}
             },
             Case{
                 {402, 874},
                 phone,
                 {200, 420},
                 phoneRows,
                 {{{below, below, below}, {right, below, left}, {right, below, left}, beside, beside}}
             },
             Case{
                 {834, 1210},
                 pad,
                 {220, 160},
                 padRows,
                 {{{right, below, left}, beside, beside, beside, beside}}
             },
             Case{{834, 1210}, pad, {200, 420}, padRows, {{{right, below, left}, tall, tall, tall, beside}}},
         }) {
        for (size_t row = 0; row < 5; ++row) {
            for (size_t column = 0; column < 3; ++column) {
                ComponentScene scene(screen);
                scene.scene->setSafeAreaInsets(safe);
                auto source = std::make_shared<View>();
                scene.root->view()->addSubview(source);
                source->setFrame(
                    {10 + static_cast<double>(column) * (screen.width - 80) / 2, rows[row], 60, 36}
                );
                auto shown = std::make_shared<ViewController>();
                shown->setModalPresentationStyle(PresentationStyle::Popover);
                shown->setPreferredContentSize(content);
                const auto popover = shown->popoverPresentationController();
                popover->setSourceView(source);
                popover->setAdaptsToSheet(false);
                scene.root->present(shown, false);
                scene.advance(0.1);
                require(popover->arrowDirection() == sides[row][column], "Another side");
                const auto frame = popover->frameOfPresentedViewInContainerView();
                require(
                    frame.origin.y >= safe.top &&
                        frame.origin.y + frame.size.height <= screen.height - safe.bottom &&
                        frame.origin.x >= 10 && frame.origin.x + frame.size.width <= screen.width - 10,
                    "Beyond the safe area or the margins"
                );
            }
        }
    }
}

// The pieces of glass that make the popover.
std::vector<detail::glass::GlassShape> shapesOf(const Stage &stage) {
    const auto view = stage.content->popoverPresentationController()->presentedView();
    const auto glass = std::dynamic_pointer_cast<VisualEffectView>(view->subviews().front());
    const auto group = glass->glassGroupViewForTesting();
    return group ? group->contourShapes() : std::vector<detail::glass::GlassShape>{};
}

void pointsAtItsSource() {
    const auto arrowOf = [](const Stage &stage) {
        const auto shapes = shapesOf(stage);
        require(shapes.size() == 2, "The popover and its arrow are not one piece of glass");
        require(shapes[0].transform.m12 != 0 || shapes[1].transform.m12 != 0, "The arrow is not a corner");
        return shapes[0].transform.m12 != 0 ? shapes[0].extent() : shapes[1].extent();
    };
    Stage below;
    auto frame = below.open({400, 100, 60, 40});
    require(near(frame.origin.y, 140), "The arrow does not reach the source");
    auto arrow = arrowOf(below);
    require(near(arrow.origin.x + arrow.size.width / 2, 120), "The arrow is not at the middle of the source");
    // Its rounded point is what the corner's radius takes away.
    require(arrow.origin.y < 0 && arrow.origin.y > -3, "The arrow does not end at the popover's edge");
    Stage corner;
    frame = corner.open({940, 100, 40, 40}, PopoverArrowDirection::Up);
    arrow = arrowOf(corner);
    require(
        near(frame.origin.x + arrow.origin.x + arrow.size.width / 2, 960, 1), "The arrow stays at the source"
    );
    const auto pieces = shapesOf(corner);
    const auto &balloon = pieces[0].transform.m12 != 0 ? pieces[1] : pieces[0];
    require(
        balloon.cornerRadii && balloon.cornerRadii->topRight < 20 && balloon.cornerRadii->topLeft == 34,
        "Only the corner beside the arrow gives way to it"
    );
    Stage none;
    frame = none.open({400, 300, 60, 40}, PopoverArrowDirection::None);
    require(frame == lightmorph::Rect{310, 240, 240, 160}, "Without an arrow it is over the source");
    require(shapesOf(none).size() == 1, "It has an arrow that nobody permitted");

    // An opaque background has the outline of both, and no glass behind it to look out at its edge.
    for (const auto direction :
         {PopoverArrowDirection::Up,
          PopoverArrowDirection::Down,
          PopoverArrowDirection::Left,
          PopoverArrowDirection::Right}) {
        Stage opaque;
        opaque.content->view()->setBackgroundColor(Color::secondarySystemBackground());
        frame = opaque.open({400, 300, 60, 40}, direction);
        require(shapesOf(opaque).empty(), "There is glass behind an opaque popover");
        const auto view = opaque.content->popoverPresentationController()->presentedView();
        const auto glass = std::dynamic_pointer_cast<VisualEffectView>(view->subviews().front());
        const auto outline = std::dynamic_pointer_cast<ShapeView>(glass->contentView()->subviews().front());
        require(!outline->isHidden(), "Nothing takes the place of the glass");
        const auto drawn = outline->presentedPath().boundingBox().value_or(lightmorph::Rect{});
        require(
            near(drawn.size.width, frame.size.width, 1.5) && near(drawn.size.height, frame.size.height, 1.5),
            "The arrow is not in the outline"
        );
        opaque.content->view()->setBackgroundColor(Color::clear());
        view->setNeedsLayout();
        opaque.advance(0.1);
        require(shapesOf(opaque).size() == 2, "The glass does not come back");
    }

    // A material that is asked for is in place of the glass, in the same outline.
    for (const auto direction : {PopoverArrowDirection::Up, PopoverArrowDirection::None}) {
        Stage material;
        // The desktop is behind the second one.
        const bool isTransparent = direction == PopoverArrowDirection::None;
        material.scene->layer()->setBackgroundColor({0, 0, 0, isTransparent ? 0.0F : 1.0F});
        const auto popover = material.content->popoverPresentationController();
        popover->setBackgroundEffect(BlurEffect::effectWithStyle(BlurEffectStyle::SystemThickMaterial));
        frame = material.open({400, 300, 60, 40}, direction);
        require(shapesOf(material).empty(), "There is glass behind a popover's material");
        const auto view = popover->presentedView();
        const auto glass = std::dynamic_pointer_cast<VisualEffectView>(view->subviews().front());
        const auto background =
            std::dynamic_pointer_cast<VisualEffectView>(glass->contentView()->subviews()[1]);
        const auto mask = std::dynamic_pointer_cast<ShapeView>(background->mask());
        require(!background->isHidden() && mask, "The popover has no material");
        const auto drawn = mask->presentedPath().boundingBox().value_or(lightmorph::Rect{});
        require(
            near(drawn.size.width, frame.size.width, 1.5) && near(drawn.size.height, frame.size.height, 1.5),
            "The material does not fill the popover"
        );
        // The filters leave nothing where there is nothing: what they sample, the material's color and them.
        const auto &layers = background->subviews().front()->layer()->sublayers();
        require(
            layers.size() == (isTransparent ? 3 : 1),
            "Only over a transparent window does the material have a color of its own"
        );
        require(
            !isTransparent || near(layers[1]->backgroundColor().alpha, 0.88, 0.001),
            "The color is not as strong as the material"
        );
        popover->setBackgroundEffect(nullptr);
        material.advance(0.1);
        require(
            background->isHidden() && shapesOf(material).size() == (isTransparent ? 1 : 2),
            "The glass does not come back"
        );
        popover->setShowsBackground(false);
        material.advance(0.1);
        require(shapesOf(material).empty(), "There is glass behind what has no background");
        popover->setShowsBackground(true);
        material.advance(0.1);
        require(!shapesOf(material).empty(), "The background does not come back");
    }
}

// Every backdrop of the group beneath `layer`, in drawing order.
void collectBackdrops(
    const std::shared_ptr<lightmorph::Layer> &layer,
    const std::string &group,
    std::vector<std::shared_ptr<lightmorph::BackdropLayer>> &found
) {
    if (const auto backdrop = std::dynamic_pointer_cast<lightmorph::BackdropLayer>(layer);
        backdrop && backdrop->groupName() == group) {
        found.push_back(backdrop);
    }
    for (const auto &sublayer : layer->sublayers()) {
        collectBackdrops(sublayer, group, found);
    }
}

// Glass over a transparent window has what the window says is behind it.
void samplesWhatItIsGiven() {
    for (const bool isGlass : {true, false}) {
        for (const auto style : {UserInterfaceStyle::Light, UserInterfaceStyle::Dark}) {
            Stage stage;
            auto traits = stage.scene->traitCollection();
            traits.userInterfaceStyle = style;
            stage.scene->setTraitCollection(traits);
            const auto source = BackdropSourceView::create("Desktop");
            source->setFrame({0, 0, 1000, 700});
            stage.root->view()->insertSubview(source, 0);
            const auto popover = stage.content->popoverPresentationController();
            popover->setBackdropGroupName("Desktop");
            if (!isGlass) {
                popover->setBackgroundEffect(BlurEffect::effectWithStyle(BlurEffectStyle::SystemMaterial));
            }
            stage.open({400, 100, 60, 40});

            // It is erased, from the window and not from a group of its own, once it is captured.
            require(!source->layer()->allowsGroupBlending(), "The eraser does not reach the window");
            const auto eraser = source->subviews().back();
            require(
                eraser->layer()->compositingMode() == lightmorph::CompositingMode::DestinationOut &&
                    eraser->frame() == source->bounds(),
                "What is behind the window is drawn"
            );
            std::vector<std::shared_ptr<lightmorph::BackdropLayer>> captures;
            collectBackdrops(source->layer(), "Desktop", captures);
            std::vector<std::shared_ptr<lightmorph::BackdropLayer>> samples;
            collectBackdrops(popover->presentedView()->layer(), "Desktop", samples);
            require(!samples.empty(), "The popover does not sample what it is given");
            for (const auto &sample : samples) {
                const bool isCaptured = std::ranges::any_of(captures, [&](const auto &capture) {
                    return capture->captureOnly() && capture->scale() == sample->scale() &&
                           capture->bounds() == source->bounds();
                });
                require(isCaptured, "Nothing is captured at the scale of the popover");
            }
        }
    }
}

void animatesItsSize() {
    Stage stage;
    stage.open({400, 100, 60, 40});
    const auto view = stage.content->popoverPresentationController()->presentedView();
    stage.content->setPreferredContentSize({240, 300});
    stage.advance(0);
    require(near(view->bounds().size.height, 173, 4), "The size jumps");
    double last = 0;
    bool between = false;
    for (int frame = 0; frame < 12; ++frame) {
        stage.advance(1.0 / 60);
        const double height = view->bounds().size.height;
        require(height >= last, "The size goes back");
        require(near(view->center().y - height / 2, 140, 0.5), "The edge at the source moves");
        require(
            near(stage.content->view()->bounds().size.height, height - 13, 0.5), "The content is left behind"
        );
        between = between || (height > 200 && height < 290);
        last = height;
    }
    require(between, "There is nothing between both sizes");
    stage.advance(1);
    require(near(view->bounds().size.height, 313), "It does not get to its size");
    // What it holds may be what changes.
    auto navigation = std::make_shared<NavigationController>();
    auto first = std::make_shared<ViewController>();
    auto second = std::make_shared<ViewController>();
    first->setPreferredContentSize({240, 160});
    second->setPreferredContentSize({240, 260});
    navigation->setViewControllers({first}, false);
    Stage nested;
    navigation->setModalPresentationStyle(PresentationStyle::Popover);
    nested.content = navigation;
    nested.open({400, 100, 60, 40});
    const auto outer = navigation->popoverPresentationController()->presentedView();
    const double before = outer->bounds().size.height;
    navigation->pushViewController(second, true);
    nested.advance(0.1);
    const double during = outer->bounds().size.height;
    nested.advance(1);
    require(near(outer->bounds().size.height, before + 100), "The popover ignores the page it shows");
    require(during > before + 1 && during < before + 99, "It jumps to the page's size");
}

void linesUpWithItsSource() {
    const auto open = [](Stage &stage, lightmorph::Rect from, PopoverPanelAlignment alignment) {
        stage.content->popoverPresentationController()->setPanelAlignment(alignment);
        return stage.open(from);
    };
    Stage left;
    auto frame = open(left, {400, 0, 60, 30}, PopoverPanelAlignment::Leading);
    require(left.direction() == PopoverArrowDirection::None, "A panel has no arrow");
    require(near(frame.origin.x, 400) && frame.origin.y >= 30, "It starts where its source does, below it");
    require(frame.size == lightmorph::Size{240, 160}, "And is as large as its content");
    const auto view = left.content->popoverPresentationController()->presentedView();
    left.content->setPreferredContentSize({240, 300});
    left.advance(0.05);
    const auto top = [&] { return view->center().y - view->bounds().size.height / 2; };
    require(
        view->bounds().size.height > 160 && view->bounds().size.height < 300 &&
            near(left.content->view()->bounds().size.height, view->bounds().size.height, 0.5),
        "It grows with its content"
    );
    require(near(top(), frame.origin.y, 0.5), "From its source");

    // On a Mac it is there at once, and only fades away.
    Stage mac;
    auto traits = mac.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    mac.scene->setTraitCollection(traits);
    mac.source->setFrame({400, 0, 60, 30});
    const auto popover = mac.content->popoverPresentationController();
    popover->setSourceView(mac.source);
    popover->setAdaptsToSheet(false);
    popover->setPanelAlignment(PopoverPanelAlignment::Leading);
    mac.root->present(mac.content);
    mac.advance(0);
    const auto shown = popover->presentedView();
    require(near(shown->alpha(), 1) && shown->bounds().size == lightmorph::Size{240, 160}, "It grows");
    mac.content->dismiss(true);
    mac.advance(0);
    mac.advance(0.1);
    require(shown->alpha() > 0.1 && shown->alpha() < 0.9, "It does not fade");
    require(shown->bounds().size == lightmorph::Size{240, 160} && near(shown->center().x, 520), "It moves");
    mac.advance(0.2);
    require(!mac.root->presentedViewController() && !shown->superview(), "It stays");

    Stage right;
    frame = open(right, {700, 0, 60, 30}, PopoverPanelAlignment::Trailing);
    require(near(frame.origin.x + frame.size.width, 760), "Or it ends where its source does");
    Stage corner;
    frame = open(corner, {940, 0, 60, 30}, PopoverPanelAlignment::Leading);
    require(near(frame.origin.x + frame.size.width, 990), "The margins move it in");
    Stage low;
    frame = open(low, {400, 660, 60, 40}, PopoverPanelAlignment::Leading);
    require(near(frame.origin.x, 400) && frame.origin.y + 160 <= 660, "Above, without room below");
}

class Gate final : public PopoverPresentationController::Delegate {
    public:
    bool allows = false;
    int dismissals = 0;

    bool popoverPresentationControllerShouldDismiss(PopoverPresentationController &) override {
        return allows;
    }

    void popoverPresentationControllerDidDismiss(PopoverPresentationController &) override {
        ++dismissals;
    }
};

void closesFromOutside() {
    Stage stage;
    const auto gate = std::make_shared<Gate>();
    stage.content->popoverPresentationController()->setDelegate(gate);
    const auto frame = stage.open({400, 100, 60, 40});
    stage.tap({frame.origin.x + 20, frame.origin.y + 20});
    stage.advance(1);
    require(stage.root->presentedViewController() == stage.content, "A tap inside keeps it");
    stage.tap({50, 600});
    stage.advance(1);
    require(stage.root->presentedViewController() == stage.content, "The delegate may refuse");
    gate->allows = true;
    stage.tap({50, 600});
    stage.advance(1);
    require(!stage.root->presentedViewController() && gate->dismissals == 1, "A tap outside closes it");
    stage.open({400, 100, 60, 40});
    require(stage.root->presentedViewController() == stage.content, "It opens again");
}

void adaptsToASheet() {
    ComponentScene scene;
    TraitCollection traits = scene.window->traitCollection();
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    scene.scene->setTraitCollection(traits);
    scene.advance();
    auto content = std::make_shared<ViewController>();
    content->setModalPresentationStyle(PresentationStyle::Popover);
    require(content->popoverPresentationController() != nullptr, "It is made before presenting");
    scene.root->present(content, false);
    scene.advance(1);
    require(content->sheetPresentationController() != nullptr, "A sheet, where the width is compact");
}

void animatesTheSizeOfASheet() {
    ComponentScene scene({1000, 700});
    auto content = std::make_shared<ViewController>();
    content->setModalPresentationStyle(PresentationStyle::FormSheet);
    content->setPreferredContentSize({400, 200});
    scene.root->present(content, true);
    scene.advance(1);
    const auto height = [&] { return content->view()->bounds().size.height; };
    const double before = height();
    content->setPreferredContentSize({400, 400});
    scene.advance(0.1);
    require(height() > before + 5 && height() < before + 195, "The sheet jumps to its new size");
    scene.advance(1);
    require(near(height(), before + 200, 1), "The sheet does not get to its new size");
}

// What covers the glass of a sheet is clear, and glass buttons are glass on it as well.
void isOnePieceOfGlass() {
    using detail::glass::isOnGlass;
    ComponentScene scene({440, 900});
    const auto list = OutlineView::create({{.title = "Row"}}, CollectionLayoutListAppearance::InsetGrouped);
    auto content = std::make_shared<ViewController>();
    content->view()->addSubview(list);
    const auto sheet = content->sheetPresentationController();
    sheet->setDetents(
        {SheetPresentationController::Detent::medium(), SheetPresentationController::Detent::large()}
    );
    scene.root->present(content, false);
    scene.advance(1);
    const auto background = [&] { return list->backgroundColor().components(list->traitCollection()).alpha; };
    require(isOnGlass(list->traitCollection()), "A sheet that is not at its full height is glass");
    require(background() == 0, "A list does not cover the glass it is on");
    sheet->setSelectedDetentIdentifier(SheetPresentationController::largeDetentIdentifier);
    scene.advance(1);
    require(!isOnGlass(list->traitCollection()), "At its full height it is opaque");
    require(background() == 1, "And the list has its background again");
}

// A sheet of glass follows a finger, and an opaque one does not.
void flexesWhileItIsGlass() {
    ComponentScene scene({402, 874});
    TraitCollection traits = scene.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Phone;
    traits.horizontalSizeClass = UserInterfaceSizeClass::Compact;
    scene.scene->setTraitCollection(traits);
    const auto content = std::make_shared<ViewController>();
    const auto sheet = content->sheetPresentationController();
    sheet->setDetents(
        {SheetPresentationController::Detent::medium(), SheetPresentationController::Detent::large()}
    );
    scene.root->present(content, false);
    scene.advance(1);
    // What an interaction adds is in the layers alone.
    const auto scale = [&] {
        double result = 1;
        for (const lightmorph::Layer *layer = content->view()->layer().get(); layer;
             layer = layer->superlayer()) {
            result *= layer->transform().m11;
        }
        return result;
    };
    const double resting = scale();
    const auto hold = [&](double y) {
        scene.send(PointerPhase::Began, {201, y});
        scene.advance(0.4);
        const double held = scale();
        scene.send(PointerPhase::Ended, {201, y});
        scene.advance(1.5);
        return held;
    };
    require(hold(600) > resting + 0.005, "Glass grows under a finger");
    require(near(scale(), resting, 1e-4), "And comes back");
    sheet->animateChanges([&] {
        sheet->setSelectedDetentIdentifier(SheetPresentationController::largeDetentIdentifier);
    });
    scene.advance(1);
    const double large = scale();
    require(near(hold(600), large, 1e-4), "What is opaque stays as it is");
}

void anchorsAnActionSheet() {
    Stage stage;
    stage.source->setFrame({400, 100, 60, 40});
    const auto sheet = AlertController::create("Photo", "", AlertController::Style::ActionSheet);
    int cancelled = 0;
    sheet->addAction(AlertAction::create("Share", AlertAction::Style::Default));
    sheet->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel, [&](auto &) { ++cancelled; }));
    sheet->popoverPresentationController()->setSourceView(stage.source);
    sheet->setModalInPresentation(true);
    stage.root->present(sheet, false);
    stage.advance();
    const auto popover = sheet->popoverPresentationController();
    require(popover && popover->arrowDirection() == PopoverArrowDirection::Up, "It comes out of its source");
    const auto frame = popover->frameOfPresentedViewInContainerView();
    require(
        near(frame.size.width, 240) && near(frame.origin.y, 140), "Narrower than an alert, with an arrow"
    );
    // The title's 58, one action and the space below it: its cancel action is a tap outside.
    require(frame.size.height < 150, "It shows its cancel action");
    stage.tap({50, 600});
    stage.advance(1);
    require(stage.root->presentedViewController() == sheet, "Modal, it stays");
    sheet->setModalInPresentation(false);
    stage.tap({50, 600});
    stage.advance(1);
    require(cancelled == 1 && !stage.root->presentedViewController(), "A tap outside cancels it once");
}

// The glass of a bar's button becomes the popover, over it and without an arrow, and is back at the end.
void comesOutOfABarsGlass() {
    Stage stage;
    const auto page = std::make_shared<ViewController>();
    const auto item = std::make_shared<BarButtonItem>("Share");
    const auto below = BarButtonItem::systemItem(BarButtonSystemItem::Bookmarks);
    page->navigationItem()->setRightBarButtonItem(item);
    page->setToolbarItems({below});
    const auto navigation = std::make_shared<NavigationController>();
    navigation->setViewControllers({page}, false);
    navigation->setToolbarHidden(false, false);
    stage.scene->setSafeAreaInsets({0, 0, 34, 0});
    auto traits = stage.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Pad;
    stage.scene->setTraitCollection(traits);
    stage.window->setRootViewController(navigation);
    stage.advance(1);
    for (const auto &source : {item, below}) {
        const auto view = source->view();
        require(view && view->window(), "A bar shows it");
        const auto top = view->convertPointToView({0, 0}, stage.window)->y;
        const bool isBelow = source == below;
        const auto content = std::make_shared<ViewController>();
        content->setModalPresentationStyle(PresentationStyle::Popover);
        content->setPreferredContentSize({220, 160});
        const auto popover = content->popoverPresentationController();
        popover->setSourceItem(source);
        require(popover->sourceView() == view, "Its source is what shows it");
        page->present(content);
        stage.advance(1.5);
        const auto frame = popover->frameOfPresentedViewInContainerView();
        require(popover->arrowDirection() == PopoverArrowDirection::None, "It has no arrow");
        require(frame.size == lightmorph::Size{220, 160}, "It is as large as it asks");
        require(
            isBelow ? frame.origin.y + 160 == stage.window->bounds().size.height - 34 && frame.origin.y < top
                    : frame.origin.y <= top && frame.origin.y + 160 > top,
            "It covers its source"
        );
        page->dismiss();
        stage.advance(0.4);
        require(content->view()->window() != nullptr, "It goes back in its time");
        stage.advance(1);
        require(!content->view()->window() && !page->presentedViewController(), "Nothing of it stays");
        require(source->view() == view, "The bar kept its button");
        // Without an animation it is there, and gone, at once.
        page->present(content, false);
        stage.advance();
        require(content->view()->window() != nullptr, "It is there");
        page->dismiss(false);
        stage.advance();
        require(!content->view()->window(), "It is gone");
    }
}

// A popover of a popover has the window to itself, and both leave together.
void opensFromAnother() {
    Stage stage;
    stage.open({400, 100, 60, 40});
    const auto button = std::make_shared<View>();
    button->setFrame({20, 20, 40, 40});
    stage.content->view()->addSubview(button);
    const auto second = std::make_shared<ViewController>();
    second->setModalPresentationStyle(PresentationStyle::Popover);
    second->setPreferredContentSize({320, 400});
    const auto popover = second->popoverPresentationController();
    popover->setSourceView(button);
    stage.content->present(second);
    stage.advance(1);
    require(
        popover->containerView()->bounds().size == lightmorph::Size{1000, 700}, "It is not kept in the first"
    );
    require(near(second->view()->bounds().size.height, 400), "It is as tall as it asks");
    second->dismiss();
    stage.advance(1);
    require(!stage.content->presentedViewController() && second->view()->window() == nullptr, "It leaves");
    require(stage.content->view()->window() != nullptr, "Alone");
    stage.content->present(second);
    stage.advance(1);
    const size_t before =
        stage.window->subviews().size() + stage.root->view()->superview()->subviews().size();
    stage.root->dismiss();
    stage.advance(1);
    require(!stage.root->presentedViewController(), "The root dismisses both");
    require(!stage.content->view()->window() && !second->view()->window(), "Nothing stays on the screen");
    require(
        stage.window->subviews().size() + stage.root->view()->superview()->subviews().size() < before,
        "Nor their containers"
    );
}

// As in macOS 27: what is beneath scrolls and takes the presses, and the popover stays with its source.
void letsAMacUseWhatIsBeneath() {
    Stage stage;
    auto traits = stage.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Mac;
    stage.scene->setTraitCollection(traits);
    const auto scrollView = std::make_shared<ScrollView>();
    stage.root->view()->addSubview(scrollView);
    scrollView->setFrame({0, 100, 1000, 500});
    scrollView->setContentSize({1000, 3000});
    scrollView->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    const auto button = [&](lightmorph::Rect frame, std::function<void()> action) {
        const auto result = std::make_shared<Button>();
        result->addAction(
            [action = std::move(action)](const auto &) { action(); }, ControlEvent::TouchUpInside
        );
        scrollView->addSubview(result);
        result->setFrame(frame);
        return result;
    };
    // Each presentation has its own.
    std::shared_ptr<PopoverPresentationController> popover;
    auto permitted = PopoverArrowDirection::Up;
    std::shared_ptr<Button> source;
    source = button({400, 200, 80, 40}, [&] {
        popover = stage.content->popoverPresentationController();
        popover->setAdaptsToSheet(false);
        popover->setSourceView(source);
        popover->setPermittedArrowDirections(permitted);
        stage.root->present(stage.content);
    });
    int presses = 0;
    button({100, 300, 80, 40}, [&] { ++presses; });
    const auto other = std::make_shared<ViewController>();
    other->setModalPresentationStyle(PresentationStyle::Popover);
    other->setPreferredContentSize({200, 100});
    const auto third = button({800, 300, 80, 40}, [&] { stage.root->present(other); });
    other->popoverPresentationController()->setSourceView(third);
    const auto isOpen = [&] { return stage.content->view()->window() != nullptr; };
    const auto shownFrame = [&] {
        const auto view = popover->presentedView();
        const auto size = view->bounds().size;
        return lightmorph::Rect{
            view->center().x - size.width / 2, view->center().y - size.height / 2, size.width, size.height
        };
    };
    const auto wheel = [&] {
        for (const auto phase :
             {InputPhase::Began, InputPhase::Changed, InputPhase::Changed, InputPhase::Ended}) {
            const double distance = phase == InputPhase::Ended ? 0 : -20;
            stage.scene->dispatchScroll(trackpadScroll({900, 550}, {0, distance}, stage.time, phase));
            // Slowly, for it to stay where it is left.
            stage.advance(0.2);
        }
        stage.advance(1);
    };
    stage.tap({440, 320});
    stage.advance(1);
    require(isOpen() && popover->arrowDirection() == PopoverArrowDirection::Up, "It opens below");
    const auto frame = shownFrame();
    require(near(frame.origin.y, 340), "At its source");

    wheel();
    const double offset = scrollView->contentOffset().y;
    require(isOpen() && offset > 20, "The wheel goes to what is beneath");
    require(near(shownFrame().origin.y, 340 - offset, 1), "And the popover with its source");
    scrollView->setContentOffset({0, 220}, false);
    stage.advance();
    require(near(shownFrame().origin.y, 120, 1), "Which is half hidden");
    require(popover->arrowDirection() == PopoverArrowDirection::Up, "But there");
    scrollView->setContentOffset({0, 900}, false);
    stage.advance();
    require(popover->arrowDirection() == PopoverArrowDirection::None, "Nothing to point at");
    require(near(shownFrame().origin.y, 113, 1), "It stays where its source left");
    source->removeFromSuperview();
    scrollView->setContentOffset({0, 800}, false);
    stage.advance();
    require(near(shownFrame().origin.y, 113, 1), "Also when a list takes it away");
    scrollView->addSubview(source);
    scrollView->setContentOffset({0, 0}, false);
    stage.advance(1);
    require(shownFrame() == frame, "And goes on with it when it is back");

    stage.tap({440, 320});
    stage.advance(1);
    require(!isOpen() && !stage.root->presentedViewController(), "A press on the source only closes it");
    stage.tap({440, 320});
    stage.advance(1);
    stage.tap({140, 420});
    stage.advance(1);
    require(!isOpen() && presses == 1, "A press beneath closes it and arrives");
    stage.tap({440, 320});
    stage.advance(1);
    stage.tap({840, 420});
    stage.advance(1);
    require(!isOpen() && stage.root->presentedViewController() == other, "It may open another");
    stage.root->dismiss();
    stage.advance(1);

    permitted = PopoverArrowDirection::Any;
    stage.tap({440, 320});
    stage.advance(1);
    require(near(shownFrame().origin.y + shownFrame().size.height, 300), "It is above where there is room");
    scrollView->setContentOffset({0, 200}, false);
    stage.advance(1);
    require(near(shownFrame().origin.y, 140), "It goes below when there is none");
    scrollView->setContentOffset({0, 0}, false);
    stage.advance(1);
    require(near(shownFrame().origin.y, 340), "And stays there while it fits");
    stage.root->dismiss();
    stage.advance(1);

    stage.content->setModalInPresentation(true);
    stage.tap({440, 320});
    stage.advance(1);
    stage.tap({140, 420});
    wheel();
    require(isOpen() && presses == 1 && scrollView->contentOffset().y == 0, "Unless it is modal");
}

void staysInItsContext() {
    ComponentScene f({1000, 700});
    const auto place = std::make_shared<View>();
    f.root->view()->addSubview(place);
    place->setFrame({100, 50, 400, 600});
    const auto screen = std::make_shared<ViewController>();
    const auto page = std::make_shared<ViewController>();
    f.root->addChild(screen);
    place->addSubview(screen->view());
    screen->view()->setFrame({0, 0, 400, 600});
    screen->didMoveToParent(f.root);
    screen->addChild(page);
    screen->view()->addSubview(page->view());
    page->didMoveToParent(screen);
    const auto presents = [&](bool defines) {
        screen->setDefinesPresentationContext(defines);
        const auto alert = AlertController::create("Delete?", "", AlertController::Style::Alert);
        alert->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
        page->present(alert);
        f.advance(1);
        const double middle = f.centerOf(alert->view()).x;
        const auto presenter = alert->presentingViewController();
        alert->dismiss();
        f.advance(1);
        return std::pair{middle, presenter};
    };
    require(presents(false) == std::pair{500.0, f.root}, "An alert covers the window");
    require(presents(true) == std::pair{300.0, screen}, "Or only the screen of who presents it");
}

// A window may get another size while something closes over it.
void keepsTheNewSizeOfItsPresenter() {
    ComponentScene f({1000, 700});
    const auto place = std::make_shared<View>();
    const auto page = std::make_shared<ViewController>();
    f.root->view()->addSubview(place);
    f.root->addChild(page);
    place->addSubview(page->view());
    page->didMoveToParent(f.root);
    page->setDefinesPresentationContext(true);
    const auto resize = [&](double width) {
        place->setFrame({0, 0, width, 700});
        page->view()->setFrame({0, 0, width, 700});
    };
    resize(400);
    const auto alert = AlertController::create("Delete?", "", AlertController::Style::Alert);
    alert->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
    page->present(alert);
    f.advance(1);
    alert->dismiss();
    f.advance(0.1);
    resize(900);
    f.advance(1);
    require(!page->presentedViewController(), "It closes");
    require(page->view()->bounds().size.width == 900, "The page has its new size");
}

// As in iOS 27: a finger that scrolls what is beneath closes it, and a tap there does nothing else.
void closesForAScroll() {
    Stage stage;
    auto traits = stage.window->traitCollection();
    traits.userInterfaceIdiom = UserInterfaceIdiom::Pad;
    stage.scene->setTraitCollection(traits);
    const auto scrollView = std::make_shared<ScrollView>();
    stage.root->view()->insertSubview(scrollView, 0);
    scrollView->setFrame({0, 0, 1000, 700});
    scrollView->setContentSize({1000, 3000});
    int presses = 0;
    const auto button = std::make_shared<Button>();
    button->addAction([&](const auto &) { ++presses; }, ControlEvent::TouchUpInside);
    scrollView->addSubview(button);
    button->setFrame({100, 400, 80, 40});
    const auto isOpen = [&] { return stage.content->view()->window() != nullptr; };
    const auto open = [&] {
        scrollView->setContentOffset({0, 0}, false);
        stage.open({400, 100, 60, 40});
    };
    open();
    stage.tap({140, 420});
    stage.advance(1);
    require(!isOpen() && presses == 0, "A tap only closes it");
    open();
    stage.drag({800, 600}, {800, 400});
    require(scrollView->contentOffset().y > 100, "What is beneath scrolls with the same finger");
    stage.advance(1);
    require(!isOpen(), "Which closes it");
    open();
    for (const auto phase :
         {InputPhase::Began, InputPhase::Changed, InputPhase::Changed, InputPhase::Ended}) {
        stage.scene->dispatchScroll(trackpadScroll({800, 600}, {0, -20}, stage.time, phase));
        stage.advance(0.03);
    }
    stage.advance(1);
    require(!isOpen() && scrollView->contentOffset().y > 20, "And so does a wheel");
    stage.content->setModalInPresentation(true);
    open();
    stage.drag({800, 600}, {800, 400});
    stage.tap({140, 420});
    stage.advance(1);
    require(isOpen() && scrollView->contentOffset().y == 0 && presses == 0, "Not when it is modal");
}

// What it came from can go while it is open, or while it leaves.
void staysWhereItsSourceWas() {
    Stage stage;
    const auto frame = stage.open({400, 100, 60, 40});
    const auto popover = stage.content->popoverPresentationController();
    const auto view = popover->presentedView();
    stage.source->removeFromSuperview();
    view->superview()->setNeedsLayout();
    stage.advance(0.1);
    require(popover->frameOfPresentedViewInContainerView() == frame, "It goes elsewhere without its source");
    stage.content->dismiss(true);
    stage.advance(0.05);
    require(view->window() && view->center().y < 300, "It leaves from the middle of the screen");
}
} // namespace

int main() {
    try {
        closesForAScroll();
        staysInItsContext();
        keepsTheNewSizeOfItsPresenter();
        letsAMacUseWhatIsBeneath();
        opensNextToItsSource();
        takesTheSideOfApples();
        pointsAtItsSource();
        animatesItsSize();
        linesUpWithItsSource();
        closesFromOutside();
        adaptsToASheet();
        animatesTheSizeOfASheet();
        isOnePieceOfGlass();
        samplesWhatItIsGiven();
        flexesWhileItIsGlass();
        anchorsAnActionSheet();
        comesOutOfABarsGlass();
        opensFromAnother();
        staysWhereItsSourceWas();
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
