//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Controllers/FontPickerViewController/FontPickerViewController.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Colors/Internal/ControlColors.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/OutlineView/OutlineView.h"
#include "Morphglass/Views/SearchBar/SearchBar.h"
#include <algorithm>
#include <set>

namespace morphglass {
namespace {
constexpr lightmorph::Size defaultSize{375, 600};

std::string folded(std::string text) {
    std::ranges::transform(text, text.begin(), [](char letter) {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    });
    return text;
}

// The title of the section of a name.
std::string initial(const std::string &name) {
    const char letter = name.empty() ? '#' : name.front();
    const char upper = letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
    return std::string(1, upper >= 'A' && upper <= 'Z' ? upper : '#');
}

Font faceOf(const Font &family, const FontFace &face) {
    const auto font = family.withWeight(face.weight);
    return face.italic ? font.withItalic() : font;
}

bool isSameFace(const Font &font, const Font &other) {
    return font.familyName() == other.familyName() && font.weight() == other.weight() &&
           font.isItalic() == other.isItalic();
}
} // namespace

class FontPickerViewController::List final : public ViewController, public SearchResultsUpdating {
    public:
    explicit List(FontPickerViewController &picker) : picker_(picker) {}

    void updateSearchResults(SearchController &search) override {
        const auto text = folded(search.searchBar()->text());
        if (std::exchange(text_, text) != text) {
            showFamilies();
        }
    }

    // The families that match the search, with the selected font marked.
    void showFamilies() {
        if (!isViewLoaded()) {
            return;
        }
        const auto &configuration = picker_.configuration_;
        const auto &selected = picker_.selected_;
        fonts_.clear();
        std::vector<OutlineNode> nodes;
        std::string previous;
        for (const auto &name : families_) {
            const auto font = folded(name).find(text_) == std::string::npos
                                  ? std::nullopt
                                  : Font::ofFamily(name, Font::labelFontSize);
            if (!font) {
                continue;
            }
            const auto shown = [&](std::string title, const Font &own) {
                OutlineNode node{.title = std::move(title)};
                if (!configuration.displayUsingSystemFont) {
                    node.font = own;
                }
                return node;
            };
            auto node = shown(name, *font);
            auto &choices = fonts_.emplace_back();
            const bool isSelected = selected && selected->familyName() == name;
            const auto faces = configuration.includeFaces ? Font::faces(name) : std::vector<FontFace>{};
            if (faces.size() > 1) {
                for (const auto &face : faces) {
                    choices.push_back(faceOf(*font, face));
                    auto child = shown(face.name, choices.back());
                    child.isChecked = isSelected && isSameFace(*selected, choices.back());
                    node.children.push_back(std::move(child));
                }
                node.isExpanded = expanded_.contains(name);
            } else {
                choices.push_back(faces.empty() ? *font : faceOf(*font, faces.front()));
            }
            node.isChecked = isSelected && !node.isExpanded;
            if (auto letter = initial(name); letter != previous) {
                node.header = previous = std::move(letter);
            }
            nodes.push_back(std::move(node));
        }
        outline_->setNodes(std::move(nodes));
    }

    // Once the list has its place.
    void scrollToSelectedFont() {
        scrollsToSelectedFont_ = true;
        view()->setNeedsLayout();
    }

    private:
    void scrollIfNeeded() {
        if (!scrollsToSelectedFont_ || outline_->bounds().size.height <= 0) {
            return;
        }
        scrollsToSelectedFont_ = false;
        outline_->layoutIfNeeded();
        for (size_t index = 0; picker_.selected_ && index < fonts_.size(); ++index) {
            if (outline_->node({index}).title == picker_.selected_->familyName()) {
                outline_->scrollToNode({index}, CollectionViewScrollPosition::CenteredVertically, false);
                return;
            }
        }
    }

    protected:
    void viewDidLoad() override {
        ViewController::viewDidLoad();
        families_ = Font::familyNames();
        if (const auto &filter = picker_.configuration_.filter) {
            std::erase_if(families_, [&](const std::string &name) { return !filter(name); });
        }
        navigationItem()->setTitle(Localization::text("Choose Font"));
        const auto weak = picker_.weak_from_this();
        auto cancel = std::make_shared<BarButtonItem>(Localization::text("Cancel"), [weak] {
            if (const auto picker = weak.lock()) {
                static_cast<FontPickerViewController &>(*picker).dismiss();
            }
        });
        cancel->setImage(Image::systemNamed("xmark"));
        navigationItem()->setLeftBarButtonItem(cancel);
        const auto search = SearchController::create();
        search->setObscuresBackgroundDuringPresentation(false);
        search->setSearchResultsUpdater(std::static_pointer_cast<List>(shared_from_this()));
        navigationItem()->setSearchController(search);
        navigationItem()->setPreferredSearchBarPlacement(SearchBarPlacement::Stacked);
        outline_ = OutlineView::create({}, CollectionLayoutListAppearance::InsetGrouped);
        outline_->setSelectionHandler([this, weak](const OutlineView::Path &path) {
            const auto picker = weak.lock();
            if (!picker) {
                return;
            }
            outline_->setSelectedNode(std::nullopt);
            picker_.pick(fonts_[path[0]][path.size() > 1 ? path[1] : 0]);
        });
        outline_->setExpansionHandler([this, weak](const OutlineView::Path &path, bool expanded) {
            const auto picker = weak.lock();
            if (!picker) {
                return;
            }
            const auto name = outline_->node(path).title;
            expanded ? void(expanded_.insert(name)) : void(expanded_.erase(name));
        });
        view()->setBackgroundColor(detail::surfaceColor(true));
        view()->addSubview(outline_);
        showFamilies();
    }

    void viewDidLayoutSubviews() override {
        ViewController::viewDidLayoutSubviews();
        outline_->setFrame(view()->bounds());
        scrollIfNeeded();
    }

    private:
    FontPickerViewController &picker_;
    std::vector<std::string> families_;
    std::string text_;
    bool scrollsToSelectedFont_ = false;
    std::set<std::string> expanded_;
    std::shared_ptr<OutlineView> outline_;
    // What each row of a family chooses, by the indexes of the outline's nodes.
    std::vector<std::vector<Font>> fonts_;
};

FontPickerViewController::FontPickerViewController(FontPickerConfiguration configuration)
    : configuration_(std::move(configuration)) {
    setTitle(Localization::text("Choose Font"));
    setPreferredContentSize(defaultSize);
}

FontPickerViewController::~FontPickerViewController() = default;

void FontPickerViewController::setSelectedFont(std::optional<Font> font) {
    selected_ = font ? std::optional(font->withSize(Font::labelFontSize)) : std::nullopt;
    if (list_) {
        list_->showFamilies();
    }
}

void FontPickerViewController::pick(Font font) {
    const auto lifetime = shared_from_this();
    picked_ = true;
    setSelectedFont(std::move(font));
    if (const auto receiver = delegate_.lock()) {
        receiver->fontPickerViewControllerDidPickFont(*this);
    }
}

void FontPickerViewController::viewDidLoad() {
    ViewController::viewDidLoad();
    view()->setBackgroundColor(detail::surfaceColor(true));
    list_ = std::make_shared<List>(*this);
    navigation_ = std::make_shared<NavigationController>();
    navigation_->setViewControllers({list_});
    addChild(navigation_);
    view()->addSubview(navigation_->view());
    navigation_->didMoveToParent(std::static_pointer_cast<ViewController>(shared_from_this()));
}

void FontPickerViewController::viewWillAppear(bool animated) {
    ViewController::viewWillAppear(animated);
    picked_ = false;
    list_->scrollToSelectedFont();
}

void FontPickerViewController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    navigation_->view()->setFrame(view()->bounds());
}

void FontPickerViewController::viewDidDisappear(bool animated) {
    ViewController::viewDidDisappear(animated);
    if (const auto receiver = delegate_.lock(); receiver && isBeingDismissed() && !picked_) {
        receiver->fontPickerViewControllerDidCancel(*this);
    }
}
} // namespace morphglass
