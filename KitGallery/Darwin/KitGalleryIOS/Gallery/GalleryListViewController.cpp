//
//  Created by ktiays on 2026/9/25.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryListViewController.h"
#include "KitGallery/Darwin/KitGallery/Gallery/GalleryScene.h"
#include "KitGallery/Darwin/KitGalleryIOS/Gallery/GalleryPages.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/NavigationBar/NavigationBar.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include <array>

using namespace morphglass;

namespace {
std::shared_ptr<CollectionViewCompositionalLayout> makeCatalogListLayout(bool sidebar) {
    CollectionLayoutListConfiguration configuration(
        sidebar ? CollectionLayoutListAppearance::Sidebar : CollectionLayoutListAppearance::InsetGrouped
    );
    configuration.headerMode = CollectionLayoutListHeaderMode::Supplementary;
    return CollectionViewCompositionalLayout::list(configuration);
}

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
    static const std::vector<GalleryCatalogSection> sections = {
        {"Controls", {13, 2, 1, 7, 23, 17, 18, 4, 19, 20, 27, 28, 30, 36, 39, 46, 68, 70}},
        {"Materials & Effects", {14, 3, 43, 62, 63, 64, 66}},
        {"Bars & Presentation", {10, 34, 0, 26, 29, 12, 32, 21, 22, 40, 56, 69}},
        {"Content & Indicators", {8, 33, 5, 15, 16, 31, 37, 42, 48, 49, 50, 51, 52, 53, 54, 58, 67}},
        {"Layout & Containers", {6, 24, 9, 11, 25, 35, 38, 41, 44, 45, 47, 55, 57, 59, 60, 61, 65}},
    };
    return sections;
}

std::string_view galleryComponentSymbolName(size_t component) {
    static constexpr std::array<std::string_view, galleryCatalogSize> symbols = {
        "dock.rectangle",                    // 0: Tab Bar
        "rectangle.split.3x1",               // 1: Segmented Control
        "switch.2",                          // 2: Switch
        "drop.halffull",                     // 3: Liquid Lens
        "hand.tap",                          // 4: Control & Flex
        "photo",                             // 5: Image View
        "square.on.square",                  // 6: View
        "button.horizontal",                 // 7: Button
        "textformat",                        // 8: Text
        "arrow.up.and.down.text.horizontal", // 9: Scroll View
        "sidebar.left",                      // 10: Navigation
        "square.grid.2x2",                   // 11: Collection View
        "exclamationmark.triangle",          // 12: Alert
        "slider.horizontal.3",               // 13: Slider
        "sparkles",                          // 14: Visual Effect
        "chart.bar.fill",                    // 15: Progress View
        "progress.indicator",                // 16: Activity Indicator
        "plusminus",                         // 17: Stepper
        "ellipsis",                          // 18: Page Control
        "location.fill",                     // 19: Pointer
        "slider.horizontal.3",               // 20: Picker View
        "ellipsis",                          // 21: Context Menu
        "speaker.wave.3.fill",               // 22: Route Picker
        "character.cursor.ibeam",            // 23: Text Field
        "square.stack",                      // 24: Stack View
        "book",                              // 25: Page View Controller
        "square.grid.2x2",                   // 26: Tab Bar Controller
        "arrow.clockwise",                   // 27: Refresh Control
        "calendar",                          // 28: Calendar View
        "dock.rectangle",                    // 29: Toolbar
        "clock",                             // 30: Date Picker
        "tray",                              // 31: Content Unavailable
        "bubble.left",                       // 32: Popover
        "text.alignleft",                    // 33: Text View
        "magnifyingglass",                   // 34: Search Bar
        "list.bullet",                       // 35: Table View
        "paintpalette",                      // 36: Color Well
        "gauge",                             // 37: Gauge
        "list.bullet.indent",                // 38: Disclosure Group
        "rectangle.stack",                   // 39: Control Group
        "magnifyingglass",                   // 40: Search Controller
        "square.grid.2x2",                   // 41: Grid
        "photo",                             // 42: Async Image
        "paintpalette",                      // 43: Mesh Gradient
        "slider.horizontal.3",               // 44: Form
        "folder",                            // 45: Outline
        "text.alignleft",                    // 46: Edit Menu & Tool Tips
        "square.grid.2x2",                   // 47: Table & Inspector
        "doc",                               // 48: Document
        "hand.draw",                         // 49: Drag & Drop
        "star",                              // 50: Shapes & Gradients
        "wifi",                              // 51: Symbol Effects
        "1.circle",                          // 52: Text Transitions
        "play.fill",                         // 53: Animators
        "paintbrush",                        // 54: Canvas & Timeline
        "rectangle.stack",                   // 55: Scroll Transitions
        "photo",                             // 56: Zoom Transition
        "magnifyingglass",                   // 57: Zooming
        "lightbulb",                         // 58: Tips
        "sidebar.left",                      // 59: Split View
        "square.on.square",                  // 60: Matched Geometry
        "square.on.square",                  // 61: Dragging in Lists
        "rectangle.split.3x1",               // 62: Scroll Edge Effects
        "sidebar.left",                      // 63: Background Extension
        "square.on.square",                  // 64: Corners
        "rectangle.split.3x1",               // 65: Split View Controller
        "drop.halffull",                     // 66: Glass Transitions
        "magnifyingglass",                   // 67: Text Loupe
        "textformat",                        // 68: Font Picker
        "rectangle.stack",                   // 69: Sheet
        "textformat",                        // 70: Text Formatting
    };
    return component < symbols.size() ? symbols[component] : "square.on.square";
}

size_t galleryComponentAtIndexPath(const IndexPath &indexPath) {
    const auto &sections = galleryCatalogSections();
    return sections.at(indexPath.section).components.at(indexPath.item);
}

IndexPath galleryIndexPathForComponent(size_t component) {
    const auto &sections = galleryCatalogSections();
    for (size_t section = 0; section < sections.size(); ++section) {
        const auto &items = sections[section].components;
        for (size_t item = 0; item < items.size(); ++item) {
            if (items[item] == component) {
                return {section, item};
            }
        }
    }
    return {0, 0};
}

GalleryListViewController::GalleryListViewController()
    : CollectionViewController(makeCatalogListLayout(false)),
      cells_([this](CollectionViewListCell &cell, const IndexPath &, const size_t &component) {
          auto content = cell.defaultContentConfiguration();
          content.text = std::string(galleryComponentName(component));
          content.image = Image::systemNamed(galleryComponentSymbolName(component));
          content.imageProperties.reservedLayoutSize = {26, 0};
          cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
          cell.setAccessories(
              sidebarAppearance_ ? std::vector<CellAccessory>{}
                                 : std::vector<CellAccessory>{CellAccessory::disclosureIndicator()}
          );
      }),
      headers_(
          CollectionElementKindSectionHeader,
          [](CollectionViewListCell &cell, const std::string &, const IndexPath &indexPath) {
              auto content = cell.defaultContentConfiguration();
              content.text = std::string(galleryCatalogSections()[indexPath.section].title);
              cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
          }
      ),
      activeComponent_(galleryComponentAtIndexPath({0, 0})) {
    setTitle("Morphglass Gallery");
    setInstallsStandardGestureForInteractiveMovement(false);
}

size_t GalleryListViewController::numberOfSections(CollectionView &) {
    return galleryCatalogSections().size();
}

size_t GalleryListViewController::numberOfItemsInSection(CollectionView &, size_t section) {
    return galleryCatalogSections().at(section).components.size();
}

std::shared_ptr<CollectionViewCell> GalleryListViewController::cellForItemAtIndexPath(
    CollectionView &collectionView, const IndexPath &indexPath
) {
    return collectionView.dequeueConfiguredReusableCell(
        cells_, indexPath, galleryComponentAtIndexPath(indexPath)
    );
}

std::shared_ptr<CollectionReusableView> GalleryListViewController::viewForSupplementaryElementOfKind(
    CollectionView &collectionView, const std::string &, const IndexPath &indexPath
) {
    return collectionView.dequeueConfiguredReusableSupplementary(headers_, indexPath);
}

void GalleryListViewController::didSelectItemAtIndexPath(
    CollectionView &collectionView, const IndexPath &indexPath
) {
    const auto navigation = navigationController();
    if (!navigation || navigation->isTransitioning()) {
        if (!sidebarAppearance_) {
            collectionView.deselectItemAtIndexPath(indexPath, true);
        }
        return;
    }
    showComponent(galleryComponentAtIndexPath(indexPath), true);
}

void GalleryListViewController::setActiveComponent(size_t component) {
    if (component >= galleryComponentCount()) {
        return;
    }
    activeComponent_ = component;
    if (isViewLoaded() && sidebarAppearance_) {
        collectionView()->selectItemAtIndexPath(
            galleryIndexPathForComponent(activeComponent_), false, CollectionViewScrollPosition::None
        );
    }
}

void GalleryListViewController::showComponent(size_t component, bool animated) {
    if (component >= galleryComponentCount()) {
        return;
    }
    activeComponent_ = component;
    if (const auto split = splitViewController()) {
        showsChosenComponent_ = true;
        split->showDetailViewController(makeGalleryPage(component));
        if (isViewLoaded() && sidebarAppearance_) {
            collectionView()->selectItemAtIndexPath(
                galleryIndexPathForComponent(component), false, CollectionViewScrollPosition::None
            );
        }
    } else if (const auto navigation = navigationController()) {
        navigation->pushViewController(makeGalleryPage(component), animated);
    }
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

SplitViewController::Column GalleryListViewController::topColumnForCollapsingToProposedTopColumn(
    SplitViewController &, SplitViewController::Column proposed
) {
    return showsChosenComponent_ ? proposed : SplitViewController::Column::Primary;
}

void GalleryListViewController::viewDidLoad() {
    CollectionViewController::viewDidLoad();
    configureOptionsBarButtonItem();
    applyAppearanceIfNeeded(true);
}

void GalleryListViewController::viewWillAppear(bool animated) {
    CollectionViewController::viewWillAppear(animated);
    if (sidebarAppearance_) {
        collectionView()->selectItemAtIndexPath(
            galleryIndexPathForComponent(activeComponent_), false, CollectionViewScrollPosition::None
        );
    }
}

void GalleryListViewController::traitCollectionDidChange(const TraitCollection &previous) {
    CollectionViewController::traitCollectionDidChange(previous);
    if (previous.splitViewControllerContext != traitCollection().splitViewControllerContext) {
        applyAppearanceIfNeeded(false);
    }
}

bool GalleryListViewController::prefersSidebar() const {
    return traitCollection().splitViewControllerContext == SplitViewControllerContext::Primary;
}

void GalleryListViewController::applyAppearanceIfNeeded(bool force) {
    const bool sidebar = prefersSidebar();
    if (!force && sidebar == sidebarAppearance_) {
        return;
    }
    sidebarAppearance_ = sidebar;
    setClearsSelectionOnViewWillAppear(!sidebar);
    if (!isViewLoaded()) {
        return;
    }
    auto cv = collectionView();
    cv->setCollectionViewLayout(makeCatalogListLayout(sidebar), false);
    cv->reloadData();
    if (sidebar) {
        cv->selectItemAtIndexPath(
            galleryIndexPathForComponent(activeComponent_), false, CollectionViewScrollPosition::None
        );
    } else {
        cv->selectItemAtIndexPath(std::nullopt, false, CollectionViewScrollPosition::None);
    }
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
    const size_t first = initialComponent.value_or(galleryComponentAtIndexPath({0, 0}));
    auto list = std::make_shared<GalleryListViewController>();
    list->setShowsOptionsMenu(true);
    list->setActiveComponent(first);
    auto navigation = std::make_shared<NavigationController>();
    navigation->navigationBar()->setPrefersLargeTitles(true);
    navigation->setViewControllers({list});
    auto split = std::make_shared<GallerySplitViewController>(list->autoHidesHomeIndicatorState());
    split->setViewController(navigation, SplitViewController::Column::Primary);
    split->setViewController(makeGalleryPage(first), SplitViewController::Column::Secondary);
    split->setDelegate(list);
    if (initialComponent) {
        list->showComponent(*initialComponent, false);
    }
    return split;
}
