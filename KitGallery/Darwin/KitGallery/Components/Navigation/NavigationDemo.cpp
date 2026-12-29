//
//  Created by ktiays on 2026/9/23.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Navigation/NavigationDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Wallpaper/GalleryWallpaper.h"
#include "Morphglass/Menus/DeferredMenuElement/DeferredMenuElement.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Controllers/Transition/TransitionCoordinator.h"
#include <algorithm>

namespace {
using namespace morphglass;

class NavigationPage final : public ViewController {
    public:
    NavigationPage(unsigned depth, std::string title) : depth_(depth) {
        setTitle(std::move(title));
        navigationItem()->setBackButtonDisplayMode(BackButtonDisplayMode::Minimal);
    }

    protected:
    void viewDidLoad() override {
        view()->setBackgroundColor(
            depth_ % 2 ? Color::systemBackground() : Color::secondarySystemBackground()
        );
        scroll_ = std::make_shared<ScrollView>();
        scroll_->setAlwaysBounceVertical(true);
        view()->addSubview(scroll_);
        for (size_t index = 0; index < 5; ++index) {
            // Each page begins with another one.
            const auto card = makeGalleryPhotograph(index + depth_ - 1, 20);
            card->setUserInteractionEnabled(false);
            scroll_->addSubview(card);
            cards_.push_back(card);
        }
        const auto weak = std::weak_ptr(std::static_pointer_cast<NavigationPage>(shared_from_this()));
        const auto pushNext = [weak] {
            if (auto page = weak.lock()) {
                if (auto navigation = page->navigationController();
                    navigation && !navigation->isTransitioning()) {
                    navigation->pushViewController(
                        std::make_shared<NavigationPage>(
                            page->depth_ + 1, "Page " + std::to_string(page->depth_ + 1)
                        )
                    );
                }
            }
        };
        auto more = std::make_shared<BarButtonItem>();
        // Bar button images use the body point size at medium weight and large
        // scale. Without system resources the item shows its title.
        if (auto image = Image::systemNamed(
                "ellipsis",
                ImageSymbolConfiguration::withPointSize(
                    17, ImageSymbolWeight::Medium, ImageSymbolScale::Large
                )
            )) {
            more->setImage(std::move(image));
        } else {
            more->setTitle("More");
        }
        more->setMenu(makeMenu());
        navigationItem()->setRightBarButtonItems(
            {more, std::make_shared<BarButtonItem>(depth_ % 2 ? "Next" : "Continue", pushNext)}
        );
        if (depth_ == 1) {
            // A pop-up button: the item mirrors the selected element (changesSelectionAsPrimaryAction).
            auto sort = std::make_shared<BarButtonItem>();
            sort->setMenu(Menu::create({action("Recents"), action("Name"), action("Size")}));
            sort->setChangesSelectionAsPrimaryAction(true);
            navigationItem()->setLeftBarButtonItem(sort);
            // Below another page, the pop-up button sits beside the back button.
            navigationItem()->setLeftItemsSupplementBackButton(true);
        }
    }

    static std::shared_ptr<Action> action(const std::string &title, const char *symbol = nullptr) {
        return Action::create(title, symbol ? Image::systemNamed(symbol) : nullptr, {}, [](Action &) {});
    }

    static std::shared_ptr<Menu> makeMenu() {
        auto share = action("Share", "square.and.arrow.up");
        share->setSubtitle("Send to a contact");
        auto favorite = Action::create("Favorite", Image::systemNamed("heart"), {}, [](Action &performed) {
            performed.setState(
                performed.state() == MenuElementState::On ? MenuElementState::Off : MenuElementState::On
            );
        });
        favorite->setState(MenuElementState::On);
        favorite->setSelectedImage(Image::systemNamed("heart.fill"));
        auto pin = action("Keep Open", "pin");
        pin->setAttributes(MenuElementAttributes::KeepsMenuPresented);
        auto archive = action("Archive", "archivebox");
        archive->setAttributes(MenuElementAttributes::Disabled);
        auto remove = action("Delete", "trash");
        remove->setAttributes(MenuElementAttributes::Destructive);
        auto date = action("Date");
        date->setState(MenuElementState::On);
        auto edit = Menu::create(
            {},
            nullptr,
            {},
            MenuOptions::DisplayInline,
            {action("Cut", "scissors"),
             action("Paste", "doc.on.clipboard"),
             action("Duplicate", "plus.square.on.square")}
        );
        edit->setPreferredElementSize(MenuElementSize::Medium);
        auto recent = DeferredMenuElement::createUncached([](DeferredMenuElement::Completion completion) {
            completion({action("Recent Item", "clock")});
        });
        return Menu::create(
            "Options",
            {Menu::create(
                 {}, nullptr, {}, MenuOptions::DisplayInline, {action("Copy", "doc.on.doc"), share, favorite}
             ),
             Menu::create(
                 "Sort By",
                 Image::systemNamed("arrow.up.arrow.down"),
                 {},
                 MenuOptions::SingleSelection,
                 {action("Name"), date, action("Size")}
             ),
             edit,
             Menu::create({}, nullptr, {}, MenuOptions::DisplayInline, {archive, remove, pin}),
             recent}
        );
    }

    void viewWillLayoutSubviews() override {
        const auto size = view()->bounds().size;
        scroll_->setFrame({0, 0, size.width, size.height});
        // The content stays 20 points inside the safe area: beside a split view's sidebar the page
        // spans the window under it, its safe area starting at the sidebar's edge.
        const auto safe = view()->safeAreaInsets();
        const double left = safe.left + 20;
        const double width = std::max(0.0, size.width - safe.left - safe.right - 40);
        for (size_t index = 0; index < cards_.size(); ++index) {
            cards_[index]->setFrame({left, 16 + double(index) * 176, width, 160});
        }
        scroll_->setContentSize({size.width, 16 + double(cards_.size()) * 176});
    }

    private:
    unsigned depth_;
    std::shared_ptr<ScrollView> scroll_;
    std::vector<std::shared_ptr<View>> cards_;
};
} // namespace

std::shared_ptr<morphglass::ViewController> makeNavigationDemoPage(std::string title) {
    return std::make_shared<NavigationPage>(1, std::move(title));
}

std::shared_ptr<NavigationDemo> NavigationDemo::create() {
    auto demo = std::make_shared<NavigationDemo>();
    demo->configure();
    return demo;
}

std::shared_ptr<morphglass::NavigationController> NavigationDemo::navigationController() const {
    return navigation_;
}

void NavigationDemo::configure() {
    setBackgroundColor(morphglass::Color::secondarySystemBackground());
    navigation_ = std::make_shared<morphglass::NavigationController>();
    navigation_->setViewControllers({makeNavigationDemoPage("Library")});
    addSubview(navigation_->view());
    const auto weak = std::weak_ptr(std::static_pointer_cast<NavigationDemo>(shared_from_this()));
    const std::array titles{"Preview Back", "50%", "Finish", "Cancel"};
    for (size_t index = 0; index < titles.size(); ++index) {
        auto button = std::make_shared<morphglass::Button>(morphglass::ButtonType::System);
        button->setTitle(titles[index]);
        button->setTitleFontSize(13);
        button->setAction([weak, index](auto) {
            auto demo = weak.lock();
            if (!demo) {
                return;
            }
            auto navigation = demo->navigation_;
            if (index == 0 && !navigation->isTransitioning() && navigation->viewControllers().size() > 1) {
                navigation->popViewController(true);
                if (auto coordinator = navigation->transitionCoordinator()) {
                    auto context = coordinator->context();
                    context->pauseInteractiveTransition();
                    context->updateInteractiveTransition(0.25);
                }
            } else if (auto coordinator = navigation->transitionCoordinator()) {
                auto context = coordinator->context();
                if (!context || !context->isInteractive()) {
                    return;
                }
                if (index == 1) {
                    context->updateInteractiveTransition(0.5);
                }
                if (index == 2) {
                    context->finishInteractiveTransition();
                }
                if (index == 3) {
                    context->cancelInteractiveTransition();
                }
            }
        });
        controls_.push_back(button);
        addSubview(button);
    }
}

void NavigationDemo::layoutSubviews() {
    const auto size = bounds().size;
    navigation_->view()->setFrame({0, 0, size.width, std::max(0.0, size.height - 60)});
    if (auto owner = window(); owner && !owner->isHidden() &&
                               navigation_->appearanceState() == morphglass::AppearanceState::Disappeared) {
        navigation_->beginAppearanceTransition(true, false);
        navigation_->endAppearanceTransition();
    }
    const double width = std::max(0.0, (size.width - 16) / controls_.size());
    for (size_t index = 0; index < controls_.size(); ++index) {
        controls_[index]->setFrame({8 + index * width, std::max(0.0, size.height - 52), width, 44});
    }
}

void NavigationDemo::didMoveToWindow() {
    if (!window()) {
        if (auto coordinator = navigation_->transitionCoordinator()) {
            coordinator->context()->completeTransition(false);
        }
        if (navigation_->appearanceState() == morphglass::AppearanceState::Appeared) {
            navigation_->beginAppearanceTransition(false, false);
            navigation_->endAppearanceTransition();
        }
    }
    setNeedsLayout();
}
