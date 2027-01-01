//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryOverviewController.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include <algorithm>
#include <cctype>

using namespace morphglass;

namespace {
class GalleryNavigationController final : public NavigationController {
    public:
    explicit GalleryNavigationController(std::shared_ptr<const bool> autoHidesHomeIndicator)
        : autoHidesHomeIndicator_(std::move(autoHidesHomeIndicator)) {}

    bool prefersHomeIndicatorAutoHidden() const override {
        return autoHidesHomeIndicator_ && *autoHidesHomeIndicator_;
    }

    std::shared_ptr<ViewController> childForHomeIndicatorAutoHidden() const override {
        if (autoHidesHomeIndicator_ && *autoHidesHomeIndicator_) {
            return nullptr;
        }
        return NavigationController::childForHomeIndicatorAutoHidden();
    }

    private:
    std::shared_ptr<const bool> autoHidesHomeIndicator_;
};

class GallerySplitViewController final : public SplitViewController {
    public:
    explicit GallerySplitViewController(std::shared_ptr<const bool> autoHidesHomeIndicator)
        : autoHidesHomeIndicator_(std::move(autoHidesHomeIndicator)) {}

    bool prefersHomeIndicatorAutoHidden() const override {
        return autoHidesHomeIndicator_ && *autoHidesHomeIndicator_;
    }

    std::shared_ptr<ViewController> childForHomeIndicatorAutoHidden() const override {
        if (autoHidesHomeIndicator_ && *autoHidesHomeIndicator_) {
            return nullptr;
        }
        return SplitViewController::childForHomeIndicatorAutoHidden();
    }

    private:
    std::shared_ptr<const bool> autoHidesHomeIndicator_;
};
} // namespace

const std::vector<GalleryCatalogSection> &galleryCatalogSections() {
    // By what a component is for. The website reads them here too.
    static const std::vector<GalleryCatalogSection> sections = {
        {"Menus & Actions", "hand.tap", {7, 21, 39, 77, 49, 46, 29}},
        {"Selection & Input",
         "slider.horizontal.3",
         {28, 36, 4, 30, 68, 44, 20, 19, 1, 13, 17, 2, 23, 70, 67, 33}},
        {"Navigation & Search", "sidebar.left", {10, 18, 80, 81, 25, 34, 40, 65, 0, 26}},
        {"Presentation", "square.on.square", {12, 32, 22, 69, 73, 74, 75, 58}},
        {"Layout & Organization", "rectangle.split.3x1", {11, 38, 61, 41, 45, 9, 59, 24, 47, 35, 6, 57}},
        {"Content", "photo", {42, 78, 76, 71, 72, 54, 48, 5, 43, 50, 8}},
        {"Status", "progress.indicator", {16, 31, 37, 15, 27, 79}},
        {"Materials & Effects", "drop.halffull", {63, 64, 66, 3, 62, 14}},
        {"Motion", "sparkles", {53, 60, 55, 51, 52, 56}},
    };
    return sections;
}

GalleryListViewController::GalleryListViewController() {
    setTitle("Morphglass");
}

void GalleryListViewController::loadView() {
    outline_ = OutlineView::create({}, CollectionLayoutListAppearance::Sidebar);
    outline_->setSelectionHandler([this](const OutlineView::Path &path) {
        const auto navigation = navigationController();
        if (navigation && navigation->isTransitioning()) {
            showSelection();
            return;
        }
        if (const auto component = componentAt(path)) {
            showComponent(*component, true);
        } else {
            showOverview();
        }
    });
    setView(outline_);
}

void GalleryListViewController::updateSearchResults(SearchController &search) {
    const auto lowercase = [](std::string text) {
        std::ranges::transform(text, text.begin(), [](unsigned char c) { return std::tolower(c); });
        return text;
    };
    const auto query = lowercase(search.searchBar()->text());
    if (query == query_) {
        return;
    }
    query_ = query;
    found_.clear();
    for (const auto &section : galleryCatalogSections()) {
        for (const auto component : section.components) {
            if (lowercase(std::string(galleryComponentName(component))).find(query) != std::string::npos) {
                found_.push_back(component);
            }
        }
    }
    showRows();
}

// The sections, folded but for the one of the component on show, or what the search found.
void GalleryListViewController::showRows() {
    std::vector<OutlineNode> nodes;
    if (query_.empty()) {
        const auto overview = Image::systemNamed("square.grid.2x2");
        // Puts the names of the components under that of their section.
        const auto space = overview ? overview->withTintColor(Color::clear()) : nullptr;
        nodes.push_back({.title = "Overview", .image = overview});
        for (const auto &section : galleryCatalogSections()) {
            OutlineNode node{
                .title = std::string(section.title), .image = Image::systemNamed(section.symbol)
            };
            for (const auto component : section.components) {
                node.children.push_back(
                    {.title = std::string(galleryComponentName(component)), .image = space}
                );
                node.isExpanded |= component == activeComponent_;
            }
            nodes.push_back(std::move(node));
        }
    } else {
        for (const auto component : found_) {
            nodes.push_back({.title = std::string(galleryComponentName(component))});
        }
    }
    outline_->setNodes(std::move(nodes));
    showSelection();
}

std::optional<size_t> GalleryListViewController::componentAt(const OutlineView::Path &path) const {
    if (!query_.empty()) {
        return found_.at(path.front());
    }
    return path.size() < 2 ? std::nullopt
                           : std::optional(galleryCatalogSections().at(path[0] - 1).components.at(path[1]));
}

void GalleryListViewController::showSelection() {
    if (!outline_) {
        return;
    }
    if (!isSidebar()) {
        outline_->setSelectedNode(std::nullopt);
        return;
    }
    if (!query_.empty()) {
        const auto found = std::ranges::find(found_, activeComponent_);
        outline_->setSelectedNode(
            found == found_.end() ? std::nullopt
                                  : std::optional(OutlineView::Path{size_t(found - found_.begin())})
        );
        return;
    }
    if (!activeComponent_) {
        outline_->setSelectedNode(OutlineView::Path{0});
        return;
    }
    const auto &sections = galleryCatalogSections();
    for (size_t section = 0; section < sections.size(); ++section) {
        const auto &components = sections[section].components;
        const auto found = std::ranges::find(components, *activeComponent_);
        if (found != components.end()) {
            const OutlineView::Path path{section + 1, size_t(found - components.begin())};
            outline_->setExpanded({section + 1}, true);
            outline_->setSelectedNode(path);
            return;
        }
    }
}

void GalleryListViewController::setActiveComponent(std::optional<size_t> component) {
    if (component && *component >= galleryComponentCount()) {
        return;
    }
    activeComponent_ = component;
    showSelection();
}

void GalleryListViewController::showComponent(size_t component, bool animated) {
    if (component >= galleryComponentCount()) {
        return;
    }
    setActiveComponent(component);
    if (const auto split = splitViewController()) {
        split->showDetailViewController(makeGalleryPage(component));
    } else if (const auto navigation = navigationController()) {
        navigation->pushViewController(makeGalleryPage(component), animated);
    }
}

void GalleryListViewController::showOverview() {
    setActiveComponent(std::nullopt);
    if (const auto split = splitViewController()) {
        split->showDetailViewController(overview());
    } else if (const auto navigation = navigationController()) {
        navigation->pushViewController(overview(), true);
    }
}

const std::shared_ptr<ViewController> &GalleryListViewController::overview() {
    if (!overview_) {
        const auto weak =
            std::weak_ptr(std::static_pointer_cast<GalleryListViewController>(shared_from_this()));
        overview_ = std::make_shared<GalleryOverviewController>([weak](size_t component) {
            const auto list = weak.lock();
            if (!list) {
                return;
            }
            const auto navigation = list->overview_->navigationController();
            if (list->isSidebar()) {
                list->showComponent(component, true);
            } else if (navigation && !navigation->isTransitioning()) {
                // Going back leads to the tiles again.
                list->setActiveComponent(component);
                navigation->pushViewController(makeGalleryPage(component), true);
            }
        });
    }
    return overview_;
}

void GalleryListViewController::setShowsOptionsMenu(bool shows) {
    if (showsOptionsMenu_ == shows) {
        return;
    }
    showsOptionsMenu_ = shows;
    if (isViewLoaded()) {
        configureOptionsBarButtonItem();
    }
}

void GalleryListViewController::setAutoHidesHomeIndicator(bool autoHides) {
    if (*autoHidesHomeIndicator_ == autoHides) {
        return;
    }
    *autoHidesHomeIndicator_ = autoHides;
    if (optionsItem_) {
        optionsItem_->setMenu(makeOptionsMenu());
    }
    setNeedsUpdateOfHomeIndicatorAutoHidden();
}

bool GalleryListViewController::prefersHomeIndicatorAutoHidden() const {
    return *autoHidesHomeIndicator_;
}

void GalleryListViewController::viewDidLoad() {
    ViewController::viewDidLoad();
    configureOptionsBarButtonItem();
    auto search = SearchController::create();
    search->setSearchResultsUpdater(std::static_pointer_cast<GalleryListViewController>(shared_from_this()));
    search->setObscuresBackgroundDuringPresentation(false);
    search->setHidesNavigationBarDuringPresentation(false);
    navigationItem()->setSearchController(search);
    navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::Stacked);
    // Under the buttons, in line with the search field and the rows.
    navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Always);
    showRows();
}

void GalleryListViewController::viewWillAppear(bool animated) {
    ViewController::viewWillAppear(animated);
    showSelection();
}

void GalleryListViewController::traitCollectionDidChange(const TraitCollection &previous) {
    ViewController::traitCollectionDidChange(previous);
    if (previous.splitViewControllerContext != traitCollection().splitViewControllerContext) {
        showSelection();
    }
}

bool GalleryListViewController::isSidebar() const {
    return traitCollection().splitViewControllerContext == SplitViewControllerContext::Primary;
}

void GalleryListViewController::configureOptionsBarButtonItem() {
    if (!showsOptionsMenu_) {
        optionsItem_.reset();
        navigationItem()->setRightBarButtonItem(nullptr);
        return;
    }
    if (optionsItem_) {
        return;
    }
    optionsItem_ = std::make_shared<BarButtonItem>();
    optionsItem_->setIdentifier("gallery.options");
    if (auto image = Image::systemNamed(
            "ellipsis",
            ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium, ImageSymbolScale::Large)
        )) {
        optionsItem_->setImage(std::move(image));
    } else {
        optionsItem_->setTitle("Options");
    }
    optionsItem_->setMenu(makeOptionsMenu());
    navigationItem()->setRightBarButtonItem(optionsItem_);
}

std::shared_ptr<Menu> GalleryListViewController::makeOptionsMenu() {
    const auto weak = std::weak_ptr(std::static_pointer_cast<GalleryListViewController>(shared_from_this()));
    auto toggle = Action::create(
        "Auto-Hide Home Indicator",
        Image::systemNamed("dock.rectangle"),
        "gallery.autoHideHomeIndicator",
        [weak](Action &performed) {
            if (const auto self = weak.lock()) {
                const bool enabled = !self->autoHidesHomeIndicator();
                performed.setState(enabled ? MenuElementState::On : MenuElementState::Off);
                self->setAutoHidesHomeIndicator(enabled);
            }
        }
    );
    toggle->setState(*autoHidesHomeIndicator_ ? MenuElementState::On : MenuElementState::Off);
    // What the components adapt to, for the whole window.
    const auto choices = [weak](
                             std::string title,
                             std::string symbol,
                             std::vector<std::pair<std::string, std::function<void(TraitCollection &)>>>
                                 values
                         ) {
        std::vector<std::shared_ptr<MenuElement>> actions;
        for (auto &[name, change] : values) {
            actions.push_back(Action::create(name, [weak, change = std::move(change)](Action &) {
                const auto self = weak.lock();
                if (const auto window = self ? self->view()->window() : nullptr) {
                    auto traits = window->traitOverrides();
                    change(traits);
                    window->setTraitOverrides(traits);
                }
            }));
        }
        std::static_pointer_cast<Action>(actions.front())->setState(MenuElementState::On);
        return Menu::create(
            std::move(title), Image::systemNamed(symbol), {}, MenuOptions::SingleSelection, std::move(actions)
        );
    };
    // What a person asks the system for, besides what this one's says.
    const auto preference = [weak](std::string title, auto trait, auto wanted) {
        return Action::create(std::move(title), [weak, trait, wanted](Action &performed) {
            const auto self = weak.lock();
            if (const auto window = self ? self->view()->window() : nullptr) {
                auto traits = window->traitOverrides();
                const bool on = traits.*trait != wanted;
                traits.*trait = on ? wanted : TraitCollection().*trait;
                performed.setState(on ? MenuElementState::On : MenuElementState::Off);
                window->setTraitOverrides(traits);
            }
        });
    };
    const auto size = [](ContentSizeCategory category) {
        return [category](TraitCollection &traits) { traits.preferredContentSizeCategory = category; };
    };
    const auto style = [](UserInterfaceStyle style) {
        return [style](TraitCollection &traits) { traits.userInterfaceStyle = style; };
    };
    const auto direction = [](TraitEnvironmentLayoutDirection direction) {
        return [direction](TraitCollection &traits) { traits.layoutDirection = direction; };
    };
    const auto device = [](UserInterfaceIdiom idiom) {
        return [idiom](TraitCollection &traits) { traits.userInterfaceIdiom = idiom; };
    };
    return Menu::create(
        "",
        nullptr,
        "gallery.options.menu",
        MenuOptions::None,
        {choices(
             "Appearance",
             "sun.max.fill",
             {{"Automatic", style(UserInterfaceStyle::Unspecified)},
              {"Light", style(UserInterfaceStyle::Light)},
              {"Dark", style(UserInterfaceStyle::Dark)}}
         ),
         choices(
             "Text Size",
             "textformat",
             {{"Automatic", size(ContentSizeCategory::Unspecified)},
              {"Small", size(ContentSizeCategory::ExtraSmall)},
              {"Large", size(ContentSizeCategory::ExtraExtraExtraLarge)},
              {"Larger", size(ContentSizeCategory::AccessibilityLarge)},
              {"Largest", size(ContentSizeCategory::AccessibilityExtraExtraExtraLarge)}}
         ),
         choices(
             "Direction",
             "arrow.up.arrow.down",
             {{"Automatic", direction(TraitEnvironmentLayoutDirection::Unspecified)},
              {"Right to Left", direction(TraitEnvironmentLayoutDirection::RightToLeft)}}
         ),
         // Those whose alerts, menus and bars the components take, whatever this one is.
         choices(
             "Device",
             "iphone",
             {{"Automatic", device(UserInterfaceIdiom::Unspecified)},
              {"iPhone", device(UserInterfaceIdiom::Phone)},
              {"iPad", device(UserInterfaceIdiom::Pad)},
              {"Mac", device(UserInterfaceIdiom::Mac)}}
         ),
         Menu::create(
             "Accessibility",
             Image::systemNamed("person.crop.circle"),
             {},
             MenuOptions::None,
             {preference("Reduce Motion", &TraitCollection::accessibilityReduceMotion, true),
              preference(
                  "Prefer Cross-Fade Transitions",
                  &TraitCollection::accessibilityPrefersCrossFadeTransitions,
                  true
              ),
              preference("Reduce Transparency", &TraitCollection::accessibilityReduceTransparency, true),
              preference(
                  "Increase Contrast", &TraitCollection::accessibilityContrast, AccessibilityContrast::High
              )}
         ),
         toggle}
    );
}

std::shared_ptr<NavigationController>
makeGalleryNavigationController(std::optional<size_t> initialComponent) {
    auto list = std::make_shared<GalleryListViewController>();
    auto navigation = std::make_shared<GalleryNavigationController>(list->autoHidesHomeIndicatorState());
    navigation->navigationBar()->setPrefersLargeTitles(true);
    navigation->setViewControllers({list});
    if (initialComponent) {
        list->showComponent(*initialComponent, false);
    }
    return navigation;
}

std::shared_ptr<SplitViewController> makeGallerySplitViewController(std::optional<size_t> initialComponent) {
    auto list = std::make_shared<GalleryListViewController>();
    list->setShowsOptionsMenu(true);
    list->setActiveComponent(initialComponent);
    auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(true);
    navigation->setViewControllers({list});
    auto split = std::make_shared<GallerySplitViewController>(list->autoHidesHomeIndicatorState());
    split->setViewController(navigation, SplitViewController::Column::Primary);
    split->setViewController(
        initialComponent ? makeGalleryPage(*initialComponent) : list->overview(),
        SplitViewController::Column::Secondary
    );
    return split;
}
