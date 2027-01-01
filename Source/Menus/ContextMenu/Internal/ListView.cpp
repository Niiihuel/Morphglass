//
//  Created by ktiays on 2026/9/24.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

#include "Source/Menus/ContextMenu/Internal/ListView.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Source/Menus/ContextMenu/Internal/SelectionView.h"
#include "Source/Animation/ViewAnimation/InProcessAnimationHost.h"
#include "Source/Menus/ContextMenu/Internal/SymbolFallback.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/DeferredMenuElement/DeferredMenuElement.h"
#include "Morphglass/Animation/Spring.h"
#include "Morphglass/Text/StringLayout/StringLayout.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <tuple>

namespace morphglass::detail::contextMenu {
namespace {
// The idiom whose sizes a menu takes.
UserInterfaceIdiom sizingIdiom(const TraitCollection &traits) {
    const auto idiom = traits.userInterfaceIdiom;
    return idiom == UserInterfaceIdiom::Mac && Menu::tabletSizeOnComputers ? UserInterfaceIdiom::Pad : idiom;
}

// Row titles and symbols use label at 0.96 alpha, destructive rows use systemRed, and disabled rows
// use tertiaryLabel.
Color rowLabelColor() {
    static const Color color = Color::label().withAlphaComponent(0.96f);
    return color;
}

Color separatorColor() {
    static const Color color = Color::dynamic([](const TraitCollection &traits) {
        return Color::withWhite(traits.userInterfaceStyle == UserInterfaceStyle::Dark ? 1 : 0, 0.08f);
    });
    return color;
}

// Measuring text does not render it, so its color is irrelevant.
constexpr lightmorph::Color measurementColor{0, 0, 0, 1};
constexpr double unbounded = 100000;

double roundToPixel(double value, double scale) {
    return std::round(value * scale) / scale;
}

struct Text {
    std::shared_ptr<const Image> image;
    lightmorph::Size size;
    double firstBaseline = 0;
    double lastBaseline = 0;
    size_t lines = 0;
};

std::shared_ptr<const StringLayout> makeLayout(
    const std::string &string,
    const Font &font,
    lightmorph::Color color,
    double maximumWidth,
    size_t maximumLines,
    TextAlignment alignment
) {
    ParagraphStyle paragraph;
    paragraph.alignment = alignment;
    paragraph.lineBreakMode = LineBreakMode::TruncatingTail;
    TextAttributes attributes;
    attributes.font = font;
    attributes.foregroundColor = Color(color);
    attributes.paragraphStyle = paragraph;
    typeset::LayoutConstraints constraints;
    constraints.size = {maximumWidth, unbounded};
    constraints.maximumNumberOfLines = maximumLines;
    return StringLayout::create(AttributedString(string, attributes), {}, constraints);
}

// Lays out a menu label with up to `maximumLines` lines (0 for unlimited), tail-truncating the last
// line; a label with limited lines and a minimum scale factor shrinks its font to fit first. Draws at
// `renderScale` pixels per point, or measures only when 0.
Text makeText(
    const std::string &string,
    const Font &font,
    lightmorph::Color color,
    double maximumWidth,
    size_t maximumLines,
    double renderScale,
    TextAlignment alignment = TextAlignment::Natural,
    double minimumScaleFactor = 1
) {
    Text result;
    if (string.empty() || maximumWidth <= 0) {
        return result;
    }
    auto layout = makeLayout(string, font, color, maximumWidth, maximumLines, alignment);
    const auto fits = [](const StringLayout &candidate) {
        return !candidate.isTruncated() && !candidate.isOverflowing();
    };
    if (layout && maximumLines > 0 && minimumScaleFactor < 1 && !fits(*layout)) {
        const auto scaled = [&](double factor) {
            return makeLayout(
                string, font.withSize(font.pointSize() * factor), color, maximumWidth, maximumLines, alignment
            );
        };
        auto best = scaled(minimumScaleFactor);
        double low = minimumScaleFactor;
        double high = 1;
        for (int step = 0; step < 8 && best && fits(*best); ++step) {
            const double middle = (low + high) / 2;
            auto candidate = scaled(middle);
            if (candidate && fits(*candidate)) {
                low = middle;
                best = candidate;
            } else {
                high = middle;
            }
        }
        if (best) {
            layout = best;
        }
    }
    if (!layout || layout->lines().empty()) {
        return result;
    }
    const auto size = layout->size();
    result.size = {std::ceil(size.width), std::ceil(size.height)};
    // Centred lines sit within the full width; the image keeps it so that none is cut.
    if (alignment == TextAlignment::Center) {
        result.size.width = std::ceil(maximumWidth);
    }
    // Snap the first baseline to a display pixel within the pixel-aligned frame.
    const double firstBaseline = layout->lines().front().baseline.y;
    const double pixel = renderScale;
    const double alignedBaseline = pixel > 0 ? std::round(firstBaseline * pixel) / pixel : firstBaseline;
    if (renderScale > 0) {
        result.size.height = std::ceil((size.height + alignedBaseline - firstBaseline) * pixel) / pixel;
        result.image = layout->image(result.size, renderScale, {0, alignedBaseline - firstBaseline});
    }
    result.firstBaseline = alignedBaseline;
    result.lastBaseline = layout->lines().back().baseline.y + alignedBaseline - firstBaseline;
    result.lines = layout->lines().size();
    return result;
}

std::shared_ptr<ImageView> makeImageView(const std::shared_ptr<const Image> &image, lightmorph::Rect frame) {
    auto view = std::make_shared<ImageView>(image);
    view->setUserInteractionEnabled(false);
    view->setFrame(frame);
    return view;
}

// Draws an image as a single-color template so icons composite directly wherever rendered, including
// through morph portals.
std::shared_ptr<ImageView> makeTemplateImageView(
    const std::shared_ptr<const Image> &image, lightmorph::Rect frame, lightmorph::Color color
) {
    const auto tinted = image->withTintColor(Color(color));
    return makeImageView(tinted ? tinted : image, frame);
}

// A view's frame before any transform: its bounds' size about its centre.
lightmorph::Rect untransformedFrame(const View &view) {
    const auto size = view.bounds().size;
    const auto center = view.center();
    return {center.x - size.width / 2, center.y - size.height / 2, size.width, size.height};
}

lightmorph::Size fittedImageSize(const std::shared_ptr<const Image> &image, double maximum) {
    const auto size = image->size();
    if (!(size.width > 0) || !(size.height > 0)) {
        return {};
    }
    const double scale = std::min({1.0, maximum / size.width, maximum / size.height});
    return {size.width * scale, size.height * scale};
}

std::shared_ptr<const Image> displayedImage(const MenuElement &element) {
    if (const auto *action = dynamic_cast<const Action *>(&element)) {
        if (action->state() == MenuElementState::On && action->selectedImage()) {
            return action->selectedImage();
        }
    }
    return element.image();
}

bool isDestructive(const MenuElement &element) {
    if (const auto *action = dynamic_cast<const Action *>(&element)) {
        return contains(action->attributes(), MenuElementAttributes::Destructive);
    }
    if (const auto *menu = dynamic_cast<const Menu *>(&element)) {
        return contains(menu->options(), MenuOptions::Destructive);
    }
    return false;
}

Color contentColor(const MenuElement &element) {
    if (!element.canBeHighlighted()) {
        return Color::tertiaryLabel();
    }
    return isDestructive(element) ? Color::systemRed() : rowLabelColor();
}

// Whether a glyph in `color` renders as a vibrant material on the menu glass. Material-backed colors
// (secondaryLabel, tertiaryLabel, systemRed, and unmodified label, unlike label at 0.96 alpha) draw
// through the template content-effect path (ImageView::effectiveContentEffects) with a
// vibrantColorMatrix so color alpha does not modulate glyph coverage directly.
bool drawsAsMaterial(const Color &color, const TraitCollection &traits) {
    return color.resolvedMaterial(traits).has_value();
}

TraitCollection rowContentTraits() {
    TraitCollection traits;
    traits.vibrancy = UserInterfaceVibrancy::Vibrant;
    traits.userInterfaceRenderingMode = UserInterfaceRenderingMode::Materials;
    return traits;
}

// A template glyph in `color`: the image view's tint, which a material turns into a content effect.
std::shared_ptr<ImageView>
makeMaterialGlyphView(const std::shared_ptr<const Image> &image, lightmorph::Rect frame, const Color &color) {
    auto view = makeImageView(image->withRenderingMode(ImageRenderingMode::AlwaysTemplate), frame);
    view->setTintColor(color);
    return view;
}

// A symbol image at the icon font's size and the display scale; the image's own configuration keeps its
// other values.
std::shared_ptr<const Image> configureSymbolImage(
    std::shared_ptr<const Image> image, double pointSize, ImageSymbolWeight weight, double displayScale
) {
    if (!image || !image->isSymbolImage()) {
        return image;
    }
    auto configuration = ImageSymbolConfiguration::withPointSize(pointSize, weight);
    if (const auto *own = image->symbolConfiguration()) {
        configuration = configuration.applying(*own);
        if (weight != ImageSymbolWeight::Unspecified) {
            configuration.weight = weight;
        }
    }
    configuration.displayScale = displayScale;
    return image->applyingSymbolConfiguration(configuration);
}

MenuElementState stateOf(const MenuElement &element) {
    if (const auto *action = dynamic_cast<const Action *>(&element)) {
        return action->state();
    }
    // Submenu rows display only their own state.
    if (const auto *menu = dynamic_cast<const Menu *>(&element)) {
        return menu->state();
    }
    return MenuElementState::Off;
}
} // namespace

struct ListView::Row {
    enum class Kind { Title, Separator, Large, Group, Loading, SectionTitle };

    Kind kind = Kind::Large;
    std::shared_ptr<MenuElement> element;
    std::vector<std::shared_ptr<MenuElement>> items;
    std::string text;
    MenuElementSize size = MenuElementSize::Large;
    bool palette = false;
    // Whether a large row without an image of its own keeps the image column: most large rows of its
    // section show an image.
    bool imageColumn = false;
    double y = 0;
    double height = 0;
    std::vector<lightmorph::Rect> itemRects;
    std::shared_ptr<View> view;
    // A submenu's title drawn as the parent's row, which the title expands from.
    std::shared_ptr<View> rowStyleView;
    // The title row's parts that animate on their own: the emphasized (semibold) and regular title
    // text, each stretched to the other's width, and the one child indicator, which rotates.
    RowParts titleParts;
    RowParts rowStyleParts;
};

struct ListView::Layout {
    // Title uses tight-leading Body, emphasized title uses semibold tight-leading Body, subtitle uses
    // Footnote, menu title and section headers use medium Footnote, and medium item titles use medium
    // Caption1, all scaled for the current content size category.
    Font title;
    Font emphasizedTitle;
    Font subtitle;
    Font header;
    Font mediumTitle;
    // Decoration and child indicators use small semibold Subheadline symbols; icons use Body size.
    double symbolPointSize = 15;
    // Of the chevron of a submenu. None is that of the other symbols.
    double childPointSize = 0;
    double iconPointSize = 17;
    double childIndicatorWidth = 0;
    double renderScale = 1;
    // Accessibility sizes drop the image column and the title line limit, and turn titled medium sections
    // into large rows.
    bool accessibility = false;
    size_t titleLines = 3;
    double titleMinimumScale = 1;
    double topToFirstBaseline = 0;
    double baselineToBaseline = 0;
    double lastBaselineToBottom = 0;
    double lastBaselineToBottomWithSubtitle = 0;
    double minimumRowHeight = 0;
    // ContentMargins and contentMarginsWithoutSelection leading, and their trailing.
    double contentLeading = 0;
    double contentLeadingWithoutSelection = 0;
    double contentTrailing = 0;
    double imageBoxWidth = 0;
    double selectionCenterX = 0;
    double childCenterFromTrailing = 0;
    double menuTitleTop = 0;
    double menuTitleBottom = 0;
    double headerTop = 0;
    double headerBottom = 0;
    double mediumIconCenterY = 0;
    double mediumCaptionBaseline = 0;
    double mediumCaptionBottom = 0;
    double paletteHighlightInset = 0;
};

const ListView::Layout &ListView::layout() const {
    if (layout_) {
        return *layout_;
    }
    const auto &traits = traitCollection();
    auto result = std::make_unique<Layout>();
    auto &l = *result;
    l.renderScale = traits.displayScale > 0 ? traits.displayScale : 1;
    const double pixel = l.renderScale;
    l.accessibility = isAccessibilityCategory(traits.preferredContentSizeCategory);
    switch (sizingIdiom(traits)) {
        case UserInterfaceIdiom::Mac:
            l.title = Font::systemFont(13);
            l.subtitle = Font::systemFont(11);
            l.header = Font::systemFont(11, FontWeight::Semibold);
            l.mediumTitle = Font::systemFont(11);
            l.symbolPointSize = 13;
            l.childPointSize = 19;
            break;
        case UserInterfaceIdiom::TV:
            l.title = Font::systemFont(25, FontWeight::Medium);
            l.subtitle = l.header = l.mediumTitle = Font::systemFont(23, FontWeight::Medium);
            l.symbolPointSize = 25;
            break;
        default:
            l.title = Font::preferredFont(metrics().title, traits).withTightLeading();
            l.subtitle = Font::preferredFont(FontTextStyle::Footnote, traits);
            l.header = l.subtitle.withWeight(FontWeight::Medium);
            l.mediumTitle = Font::preferredFont(metrics().mediumTitle, traits).withWeight(FontWeight::Medium);
            l.symbolPointSize = Font::preferredFont(FontTextStyle::Subheadline, traits).pointSize();
    }
    if (l.childPointSize == 0) {
        l.childPointSize = l.symbolPointSize;
    }
    l.emphasizedTitle = l.title.withWeight(FontWeight::Semibold);
    const auto body = Font::preferredFont(FontTextStyle::Body, traits);
    l.iconPointSize = l.title.pointSize();
    l.paletteHighlightInset =
        roundToPixel(body.scaledValueForValue(metrics::paletteItemHighlightInset), pixel);
    const size_t requestedLines = menu_ ? menu_->maximumNumberOfTitleLines() : 0;
    l.titleLines = requestedLines > 0 ? requestedLines : (l.accessibility ? 0 : 3);
    l.titleMinimumScale = l.titleLines == 1 ? metrics::titleMinimumScaleFactor : 1;
    // Lengths scale with the title font's scaledValueForValue and round to the display pixel grid.
    const auto scaled = [&](const Font &font, double value) {
        return roundToPixel(font.scaledValueForValue(value), pixel);
    };
    l.topToFirstBaseline = scaled(l.title, metrics().itemTopToFirstBaseline);
    l.baselineToBaseline = scaled(l.title, metrics().itemBaselineToBaseline);
    l.lastBaselineToBottom = scaled(l.title, metrics().itemLastBaselineToBottom);
    l.lastBaselineToBottomWithSubtitle = scaled(l.title, metrics().itemLastBaselineToBottomWithSubtitle);
    l.minimumRowHeight =
        scaled(l.title, metrics().itemTopToFirstBaseline + metrics().itemLastBaselineToBottom);
    l.contentLeadingWithoutSelection = metrics().menuItemInternalPadding;
    l.contentLeading = metrics().menuItemInternalPadding +
                       (reservesSelection_ ? scaled(l.title, metrics().leadingIndentationWidth) : 0);
    l.contentTrailing = metrics().menuItemInternalPadding + (hasSubmenus_ ? metrics::menuGutterWidth : 0);
    l.imageBoxWidth = scaled(l.title, metrics().dynamicImageBoxWidth);
    l.selectionCenterX = roundToPixel(
        l.contentLeading * 0.5 + l.title.scaledValueForValue(metrics().leadingDecorationViewOffset), pixel
    );
    l.childCenterFromTrailing = roundToPixel(
        l.title.scaledValueForValue(metrics().trailingDecorationViewOffset) +
            (metrics().menuItemInternalPadding + metrics::menuGutterWidth) * 0.5,
        pixel
    );
    l.menuTitleTop = scaled(l.header, metrics().menuTitleTop);
    l.menuTitleBottom = scaled(l.header, metrics().menuTitleBottom);
    l.headerTop = scaled(l.header, metrics().headerTop);
    l.headerBottom = scaled(l.header, metrics().headerBottom);
    l.mediumIconCenterY = scaled(
        l.title, (metrics().mediumItemTopToFirstBaseline + metrics().mediumItemBaselineToBaseline) * 0.5
    );
    l.mediumCaptionBaseline =
        scaled(l.title, metrics().mediumItemTopToFirstBaseline + metrics().mediumItemBaselineToBaseline);
    l.mediumCaptionBottom = scaled(l.title, metrics().mediumItemLastBaselineToBottom);
    const auto configuration = ImageSymbolConfiguration::withPointSize(
        l.childPointSize, ImageSymbolWeight::Semibold, ImageSymbolScale::Small
    );
    if (const auto chevron = Image::systemNamed("chevron.forward", configuration)) {
        l.childIndicatorWidth = chevron->size().width;
    } else {
        l.childIndicatorWidth = makeText(
                                    std::string(symbolFallbackText("chevron.forward")),
                                    Font::systemFont(l.symbolPointSize, FontWeight::Semibold),
                                    measurementColor,
                                    unbounded,
                                    1,
                                    0
        )
                                    .size.width;
    }
    layout_ = std::move(result);
    return *layout_;
}

double ListView::selectionIndicatorCenterX() const {
    return layout().selectionCenterX;
}

double ListView::childIndicatorCenterFromTrailing() const {
    return layout().childCenterFromTrailing;
}

RowLeading ListView::leadingForRow(const Row &row) const {
    const auto &l = layout();
    RowLeading result;
    result.textLeading = l.contentLeading;
    result.selectionCenterX = l.selectionCenterX;
    const bool image = row.element && displayedImage(*row.element) != nullptr;
    if (!l.accessibility && (image || row.imageColumn)) {
        result.imageCenterX = l.contentLeading + l.imageBoxWidth * 0.5 + metrics().leadingImageOffset;
        result.textLeading =
            l.contentLeading + l.imageBoxWidth + metrics::minIntraItemSpacing + metrics().leadingImageOffset;
    }
    return result;
}

RowLeading ListView::titleLeading() const {
    // The expanded title takes contentMarginsWithoutSelection and drops the section's image column,
    // while keeping a column for its own image.
    const auto &l = layout();
    RowLeading result;
    result.textLeading = l.contentLeadingWithoutSelection;
    result.selectionCenterX = l.selectionCenterX;
    if (!l.accessibility && menu_ && menu_->image()) {
        result.imageCenterX =
            l.contentLeadingWithoutSelection + l.imageBoxWidth * 0.5 + metrics().leadingImageOffset;
        result.textLeading = l.contentLeadingWithoutSelection + l.imageBoxWidth +
                             metrics::minIntraItemSpacing + metrics().leadingImageOffset;
    }
    return result;
}

std::pair<lightmorph::Rect, double> ListView::groupItemHighlightShape(const Row &row, size_t index) const {
    const auto &rect = row.itemRects[index];
    if (!row.palette) {
        const lightmorph::Rect frame{
            rect.origin.x + 2,
            rect.origin.y + metrics().highlightInset,
            std::max(0.0, rect.size.width - 4),
            std::max(0.0, rect.size.height - 2 * metrics().highlightInset)
        };
        return {frame, metrics::mediumItemCornerRadius};
    }
    // Inset by the body font's scaled 8 points, widened around the icon (or title) by 2 * inset and
    // clamped between that height and the cell's width, with corner radius 8.
    const auto &l = layout();
    const auto &item = *row.items[index];
    const double inset = l.paletteHighlightInset;
    const double height = std::max(0.0, rect.size.height - 2 * inset);
    double contentWidth = 0;
    if (const auto image = configureSymbolImage(
            displayedImage(item), l.iconPointSize, ImageSymbolWeight::Unspecified, l.renderScale
        )) {
        contentWidth = fittedImageSize(image, metrics().maximumImageWidth).width;
    } else if (!item.title().empty()) {
        contentWidth = makeText(
                           item.title(),
                           l.title,
                           measurementColor,
                           rect.size.width,
                           l.titleLines,
                           0,
                           TextAlignment::Natural,
                           l.titleMinimumScale
        )
                           .size.width;
    }
    const double width = std::min(rect.size.width, std::max(height, contentWidth + 2 * inset));
    const lightmorph::Rect frame{
        rect.origin.x + (rect.size.width - width) / 2,
        rect.origin.y + (rect.size.height - height) / 2,
        width,
        height
    };
    return {frame, metrics::paletteItemCornerRadius};
}

std::optional<RowLeading> ListView::rowLeading(const MenuElement &element) const {
    for (const auto &row : rows_) {
        if (row->kind == Row::Kind::Large && row->element.get() == &element) {
            return leadingForRow(*row);
        }
    }
    return std::nullopt;
}

void ListView::setExpansionSource(const RowLeading &leading) {
    expansionSource_ = leading;
    measuredWidth_ = -1;
    builtWidth_ = -1;
    setNeedsLayout();
}

const Metrics &metricsFor(const TraitCollection &traits) {
    static const Metrics phone;
    static const Metrics pad{
        .title = FontTextStyle::Subheadline,
        .mediumTitle = FontTextStyle::Caption2,
        .defaultMenuWidth = 236,
        .edgeInset = 8,
        .sectionInset = 8,
        .separatorInset = 20,
        .menuItemInternalPadding = 20,
        .dynamicImageBoxWidth = 36,
        .leadingImageOffset = -5,
        .trailingDecorationViewOffset = 8,
        .itemTopToFirstBaseline = 24,
        .itemLastBaselineToBottom = 14,
        .itemLastBaselineToBottomWithSubtitle = 11,
        .emptyRowHeight = 40,
        .mediumItemTopToFirstBaseline = 36,
        .mediumItemBaselineToBaseline = 13,
        .mediumItemLastBaselineToBottom = 19,
        .mediumItemMinimumHorizontalMargin = 3,
        .groupHorizontalInset = 5,
        .highlightInset = 8,
        .largeItemCornerRadius = 18,
    };
    // Measured in macOS 26, but for the highlight, which is the phone's: it is seen through and glides from
    // row to row, and for images, of macOS 27.
    static const Metrics mac{
        .defaultMenuWidth = 0,
        .maximumMenuWidth = 10000,
        .fitsTitles = true,
        .submenuTrailing = 48,
        .cornerRadius = 13,
        .edgeInset = 5,
        .sectionInset = 5,
        .separatorInset = 16,
        .menuItemInternalPadding = 16,
        .leadingIndentationWidth = 13,
        .leadingDecorationViewOffset = 3.25,
        .dynamicImageBoxWidth = 20,
        .leadingImageOffset = -2,
        .maximumImageWidth = 16,
        .trailingDecorationViewOffset = 9.25,
        .menuTitleTop = 12,
        .menuTitleBottom = 1,
        .headerTop = 7,
        .headerBottom = 6,
        .itemTopToFirstBaseline = 17,
        .itemBaselineToBaseline = 13,
        .itemLastBaselineToBottom = 7,
        .itemLastBaselineToBottomWithSubtitle = 6,
        .emptyRowHeight = 24,
        .groupHorizontalInset = 5,
        .highlightInset = 5,
        .largeItemCornerRadius = 8,
    };
    // Measured in tvOS 26, but for what goes with a selected element, a title or a submenu.
    static const Metrics television{
        .defaultMenuWidth = 450,
        .maximumMenuWidth = 450,
        .cornerRadius = 55,
        .edgeInset = 21,
        .sectionInset = 14,
        .separatorInset = 33,
        .menuItemInternalPadding = 38,
        .leadingIndentationWidth = 36,
        .leadingDecorationViewOffset = 13,
        .dynamicImageBoxWidth = 56,
        .leadingImageOffset = -12,
        .trailingDecorationViewOffset = 25,
        .menuTitleTop = 24,
        .menuTitleBottom = 0,
        .headerTop = 8,
        .headerBottom = 14,
        .itemTopToFirstBaseline = 42,
        .itemBaselineToBaseline = 30,
        .itemLastBaselineToBottom = 24,
        .itemLastBaselineToBottomWithSubtitle = 20,
        .emptyRowHeight = 66,
        .highlightInset = 21,
        .largeItemCornerRadius = 33,
        .plate = RowPlate{.fill = Color::white(), .cornerRadius = 37, .growth = 4},
    };
    switch (sizingIdiom(traits)) {
        case UserInterfaceIdiom::Pad:
            return pad;
        case UserInterfaceIdiom::Mac:
            return mac;
        case UserInterfaceIdiom::TV:
            return television;
        default:
            return phone;
    }
}

ListView::ListView(std::shared_ptr<Menu> menu, bool submenu, bool rightToLeft)
    : menu_(std::move(menu)), submenu_(submenu), rightToLeft_(rightToLeft) {
    layer()->setName(submenu ? "ContextMenuSubmenuList" : "ContextMenuList");
    buildRows();
}

void ListView::ensureViews() {
    if (contentView_) {
        return;
    }
    contentView_ = std::make_shared<View>();
    contentView_->setUserInteractionEnabled(false);
    contentView_->setTraitOverrides(rowContentTraits());
    selectionView_ = std::make_shared<SelectionView>();
    selectionView_->setAlpha(0);
    contentView_->addSubview(selectionView_);
    addSubview(contentView_);
}

ListView::~ListView() = default;

void ListView::setMenu(std::shared_ptr<Menu> menu) {
    menu_ = std::move(menu);
    requestedElements_.clear();
    reloadData();
}

void ListView::setReversed(bool reversed) {
    if (reversed_ != reversed) {
        reversed_ = reversed;
        reloadData();
    }
}

void ListView::buildRows() {
    for (const auto &row : rows_) {
        for (const auto &view : {row->view, row->rowStyleView, row->titleParts.chevron}) {
            if (view) {
                view->removeFromSuperview();
            }
        }
    }
    rows_.clear();
    reservesSelection_ = false;
    hasSubmenus_ = false;
    layout_.reset();
    const bool accessibility = isAccessibilityCategory(traitCollection().preferredContentSizeCategory);

    struct Section {
        std::string title;
        MenuElementSize size = MenuElementSize::Large;
        bool palette = false;
        std::vector<std::shared_ptr<MenuElement>> elements;
    };

    // How many leading elements of a section appear as compact items: four small or three medium ones; the
    // rest are large rows.
    const auto compactCount = [](MenuElementSize size) -> size_t {
        switch (size) {
            case MenuElementSize::Small:
                return 4;
            case MenuElementSize::Medium:
                return 3;
            default:
                return 0;
        }
    };
    std::vector<Section> sections(1);
    // Tracks whether any visible non-compact, non-palette leaf has an active selection state (which
    // reserves leading checkmark space) and whether any submenu is present (widening trailing margins).
    std::function<void(const std::vector<std::shared_ptr<MenuElement>> &)> append;
    append = [&](const std::vector<std::shared_ptr<MenuElement>> &children) {
        size_t visibleIndex = 0;
        for (const auto &child : children) {
            if (auto deferred = std::dynamic_pointer_cast<DeferredMenuElement>(child)) {
                // An uncached element is requested again for every presentation: this list shows its
                // elements only once it requested them itself.
                if (deferred->isFulfilled() &&
                    (deferred->cachesElements() || requestedElements_.contains(deferred.get()))) {
                    append(deferred->fulfilledElements());
                } else {
                    sections.back().elements.push_back(deferred);
                }
                continue;
            }
            if (!child->isVisible()) {
                continue;
            }
            const auto menu = std::dynamic_pointer_cast<Menu>(child);
            if (!menu || !menu->displaysInline()) {
                const auto &section = sections.back();
                const bool tracked = !section.palette && visibleIndex >= compactCount(section.size);
                if (menu) {
                    hasSubmenus_ = true;
                }
                if (tracked && stateOf(*child) != MenuElementState::Off) {
                    reservesSelection_ = true;
                }
                ++visibleIndex;
                sections.back().elements.push_back(child);
                continue;
            }
            // An inline menu is a section of its own, separated from its siblings.
            if (!sections.back().elements.empty()) {
                sections.emplace_back();
            }
            sections.back().title = menu->title();
            // On a television every element has a row.
            if (traitCollection().userInterfaceIdiom != UserInterfaceIdiom::TV) {
                sections.back().palette = contains(menu->options(), MenuOptions::DisplayAsPalette);
                sections.back().size =
                    sections.back().palette ? MenuElementSize::Small : menu->preferredElementSize();
            }
            append(menu->children());
            sections.emplace_back();
            visibleIndex = 0;
        }
    };
    if (menu_) {
        append(menu_->children());
    }
    std::erase_if(sections, [](const Section &section) { return section.elements.empty(); });
    const auto addRow = [&](Row::Kind kind) -> Row & {
        rows_.push_back(std::make_unique<Row>());
        rows_.back()->kind = kind;
        return *rows_.back();
    };
    if (submenu_) {
        // A submenu repeats its title as the first section, which navigates back.
        auto &title = addRow(Row::Kind::Large);
        title.element = menu_;
        if (!sections.empty()) {
            addRow(Row::Kind::Separator);
        }
    } else if (menu_ && !menu_->title().empty()) {
        addRow(Row::Kind::Title).text = menu_->title();
    }
    for (size_t index = 0; index < sections.size(); ++index) {
        const auto &section = sections[reversed_ ? sections.size() - 1 - index : index];
        if (index > 0) {
            addRow(Row::Kind::Separator);
        }
        if (!section.title.empty()) {
            addRow(Row::Kind::SectionTitle).text = section.title;
        }
        const auto first = static_cast<std::ptrdiff_t>(rows_.size());
        auto size = section.size == MenuElementSize::Automatic ? MenuElementSize::Large : section.size;
        // A medium section with a titled compact item shows large rows at accessibility sizes.
        if (size == MenuElementSize::Medium && accessibility) {
            const size_t count = std::min(section.elements.size(), compactCount(size));
            for (size_t item = 0; item < count; ++item) {
                if (!section.elements[item]->title().empty()) {
                    size = MenuElementSize::Large;
                    break;
                }
            }
        }
        const size_t compact =
            section.palette ? section.elements.size() : std::min(section.elements.size(), compactCount(size));
        // Medium rows hold three elements side by side, small rows four; a palette groups all of
        // its elements that way.
        const size_t perRow = size == MenuElementSize::Medium ? 3 : 4;
        for (size_t start = 0; start < compact; start += perRow) {
            auto &row = addRow(Row::Kind::Group);
            row.size = size;
            row.palette = section.palette;
            const auto end = std::min(compact, start + perRow);
            row.items.assign(section.elements.begin() + start, section.elements.begin() + end);
        }
        // The section keeps an image column for its large rows when most of them show an image.
        size_t images = 0;
        for (size_t item = compact; item < section.elements.size(); ++item) {
            images += section.elements[item]->image() ? 1 : 0;
        }
        const bool imageColumn = images > section.elements.size() - compact - images;
        for (size_t item = compact; item < section.elements.size(); ++item) {
            const auto &element = section.elements[item];
            const bool loading = std::dynamic_pointer_cast<DeferredMenuElement>(element) != nullptr;
            auto &row = addRow(loading ? Row::Kind::Loading : Row::Kind::Large);
            row.element = element;
            row.imageColumn = imageColumn;
        }
        if (reversed_) {
            std::reverse(rows_.begin() + first, rows_.end());
        }
    }
    measuredWidth_ = -1;
    builtWidth_ = -1;
    requestsPending_ = true;
    if (weak_from_this().lock()) {
        if (window()) {
            requestDeferredElements();
        }
        setNeedsLayout();
    }
}

void ListView::reloadData() {
    const auto highlighted = highlighted_.lock();
    buildRows();
    if (highlighted && rectForElement(*highlighted)) {
        highlighted_ = highlighted;
    } else {
        highlighted_.reset();
    }
}

void ListView::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    const auto &traits = traitCollection();
    // Fonts, row geometry and the rasterized text follow the content size category, the legibility
    // weight and the display scale; accessibility sizes also change which rows are compact.
    if (previous.preferredContentSizeCategory != traits.preferredContentSizeCategory ||
        previous.legibilityWeight != traits.legibilityWeight ||
        previous.userInterfaceIdiom != traits.userInterfaceIdiom ||
        previous.displayScale != traits.displayScale) {
        reloadData();
        return;
    }
    if (previous.hasDifferentColorAppearance(traits)) {
        builtWidth_ = -1;
        setNeedsLayout();
    }
}

void ListView::didMoveToWindow() {
    View::didMoveToWindow();
    if (window() && requestsPending_) {
        requestDeferredElements();
    }
}

void ListView::requestDeferredElements() {
    requestsPending_ = false;
    const auto weak = std::weak_ptr(std::static_pointer_cast<ListView>(shared_from_this()));
    std::vector<std::shared_ptr<DeferredMenuElement>> pending;
    for (const auto &row : rows_) {
        if (row->kind == Row::Kind::Loading) {
            pending.push_back(std::static_pointer_cast<DeferredMenuElement>(row->element));
        }
    }
    for (const auto &deferred : pending) {
        requestedElements_.insert(deferred.get());
        deferred->fulfill([weak](DeferredMenuElement &) {
            if (auto self = weak.lock()) {
                self->reloadData();
                if (self->deferredHandler_) {
                    self->deferredHandler_();
                }
            }
        });
    }
}

void ListView::measureRows(double width) const {
    if (measuredWidth_ == width) {
        return;
    }
    measuredWidth_ = width;
    const auto &l = layout();
    const double pixel = l.renderScale;
    const auto ceilToPixel = [pixel](double value) { return std::ceil(value * pixel - 1e-6) / pixel; };
    // Each section has 10 point insets above and below its rows, except that a compact (medium or small)
    // group section has none above, and none below when it ends with its groups. A separator is the 1
    // point boundary between two sections, with nothing around it.
    double y = 0;
    bool inSection = false;
    bool endsWithGroup = false;
    const auto beginSection = [&](size_t index) {
        if (inSection) {
            return;
        }
        inSection = true;
        bool compact = false;
        for (size_t next = index; next < rows_.size() && rows_[next]->kind != Row::Kind::Separator; ++next) {
            if (rows_[next]->kind == Row::Kind::Group) {
                compact = true;
                break;
            }
            if (rows_[next]->kind == Row::Kind::Large || rows_[next]->kind == Row::Kind::Loading) {
                break;
            }
        }
        y += compact ? 0 : y > 0 ? metrics().sectionInset : metrics().edgeInset;
    };
    const auto endSection = [&](double inset) {
        if (inSection) {
            y += endsWithGroup ? 0 : inset;
        }
        inSection = false;
    };
    // A header's label sits below its top margin and its last baseline above its bottom margin.
    const auto headerHeight = [&](const std::string &text, double top, double bottom) {
        const auto label =
            makeText(text, l.header, measurementColor, width - l.contentLeading - l.contentTrailing, 0, 0);
        return top + roundToPixel(label.lastBaseline, pixel) + bottom;
    };
    for (size_t index = 0; index < rows_.size(); ++index) {
        const auto &row = rows_[index];
        if (row->kind != Row::Kind::Separator && row->kind != Row::Kind::Title) {
            beginSection(index);
            endsWithGroup = row->kind == Row::Kind::Group;
        }
        switch (row->kind) {
            case Row::Kind::Title:
                row->y = y;
                row->height = headerHeight(row->text, l.menuTitleTop, l.menuTitleBottom);
                y += row->height;
                break;
            case Row::Kind::Separator:
                endSection(metrics().sectionInset);
                row->y = y;
                row->height = metrics::separatorHeight;
                y += row->height;
                break;
            case Row::Kind::SectionTitle:
                row->y = y;
                row->height = headerHeight(row->text, l.headerTop, l.headerBottom);
                y += row->height;
                break;
            case Row::Kind::Large: {
                // A submenu's title is as high as the parent's row, which it expands from and goes back to.
                const bool title = submenu_ && row->element == menu_;
                const double leading = title ? expansionSource_.value_or(titleLeading()).textLeading
                                             : leadingForRow(*row).textLeading;
                const double trailing = trailingInset(*row);
                const auto text = makeText(
                    row->element->title(),
                    l.title,
                    measurementColor,
                    width - leading - trailing,
                    l.titleLines,
                    0,
                    TextAlignment::Natural,
                    l.titleMinimumScale
                );
                double lastBaseline = l.topToFirstBaseline + (text.lastBaseline - text.firstBaseline);
                double bottom = l.lastBaselineToBottom;
                if (!row->element->subtitle().empty()) {
                    const auto subtitle = makeText(
                        row->element->subtitle(),
                        l.subtitle,
                        measurementColor,
                        width - leading - trailing,
                        l.titleLines,
                        0
                    );
                    lastBaseline += l.baselineToBaseline + (subtitle.lastBaseline - subtitle.firstBaseline);
                    bottom = l.lastBaselineToBottomWithSubtitle;
                }
                row->y = y;
                row->height = row->element->title().empty() && row->element->subtitle().empty()
                                  ? metrics().emptyRowHeight
                                  : std::max(l.minimumRowHeight, ceilToPixel(lastBaseline + bottom));
                y += row->height;
                break;
            }
            case Row::Kind::Loading:
                row->y = y;
                row->height = l.minimumRowHeight;
                y += row->height;
                break;
            case Row::Kind::Group: {
                row->y = y;
                // Items share the row inset 8 points on each side, floor(width / n) each, with the
                // remainder given to the middle item.
                const size_t count = std::max<size_t>(1, row->items.size());
                const double available = std::max(0.0, width - 2 * metrics().groupHorizontalInset);
                const double itemWidth = std::floor(available / count);
                const double remainder = available - itemWidth * count;
                const bool medium = row->size == MenuElementSize::Medium;
                row->height =
                    medium ? l.mediumCaptionBaseline + l.mediumCaptionBottom : metrics::smallRowHeight;
                row->itemRects.clear();
                double x = metrics().groupHorizontalInset;
                for (size_t item = 0; item < row->items.size(); ++item) {
                    const double widthOfItem = itemWidth + (item == count / 2 ? remainder : 0);
                    if (medium) {
                        // The caption takes up to two lines; each extra line adds to the row.
                        const auto caption = makeText(
                            row->items[item]->title(),
                            l.mediumTitle,
                            measurementColor,
                            widthOfItem - 2 * metrics().mediumItemMinimumHorizontalMargin,
                            2,
                            0,
                            TextAlignment::Center
                        );
                        row->height = std::max(
                            row->height,
                            ceilToPixel(
                                l.mediumCaptionBaseline + (caption.lastBaseline - caption.firstBaseline) +
                                l.mediumCaptionBottom
                            )
                        );
                    }
                    row->itemRects.push_back({mirroredX(x, widthOfItem, width), 0, widthOfItem, 0});
                    x += widthOfItem;
                }
                for (auto &rect : row->itemRects) {
                    rect.size.height = row->height;
                }
                y += row->height;
                break;
            }
        }
    }
    endSection(metrics().edgeInset);
    contentHeight_ = y;
}

namespace {
std::string shortcutOf(const MenuElement &element) {
    const auto *action = dynamic_cast<const Action *>(&element);
    return action && action->keyCommand() ? action->keyCommand()->displayText() : std::string();
}
} // namespace

double ListView::trailingInset(const Row &row) const {
    // A row that opens a submenu keeps its text 4 points before the child indicator; other rows keep the
    // internal padding.
    if (std::dynamic_pointer_cast<Menu>(row.element)) {
        const auto &l = layout();
        return l.childCenterFromTrailing + l.childIndicatorWidth / 2 + metrics::minIntraItemSpacing;
    }
    if (const auto shortcut = row.element ? shortcutOf(*row.element) : std::string(); !shortcut.empty()) {
        const auto text = makeText(shortcut, layout().title, measurementColor, unbounded, 1, 0);
        return metrics().menuItemInternalPadding + text.size.width + metrics::shortcutSpacing;
    }
    return metrics().menuItemInternalPadding;
}

double ListView::widthForTitles() const {
    const auto &l = layout();
    const bool all = metrics().fitsTitles;
    const bool hasSubmenu = std::ranges::any_of(rows_, [](const auto &row) {
        return row->kind == Row::Kind::Large && std::dynamic_pointer_cast<Menu>(row->element);
    });
    const double leastTrailing = hasSubmenu ? metrics().submenuTrailing : 0;
    double width = 0;
    const auto fit = [&](const std::string &text, const Font &font, double margins) {
        const auto measured = makeText(text, font, measurementColor, unbounded, 1, 0);
        width = std::max(width, margins + std::ceil(measured.size.width));
    };
    for (const auto &row : rows_) {
        if (row->kind == Row::Kind::Large && (all || !shortcutOf(*row->element).empty())) {
            const double margins =
                leadingForRow(*row).textLeading + std::max(leastTrailing, trailingInset(*row));
            fit(row->element->title(), l.title, margins);
            if (all) {
                fit(row->element->subtitle(), l.subtitle, margins);
            }
        } else if (all && row->kind == Row::Kind::Group) {
            width = std::max(width, Metrics().defaultMenuWidth);
        } else if (all && row->kind == Row::Kind::Loading) {
            fit(Localization::text("Loading…"), l.title, l.contentLeading + l.contentTrailing);
        } else if (all) {
            fit(row->text, l.header, l.contentLeading + l.contentTrailing);
        }
    }
    return std::ceil(width);
}

lightmorph::Size ListView::preferredSize(double width) const {
    width = std::max(0.0, width);
    measureRows(width);
    // Those of the Mac and the television take all the room there is.
    const auto idiom = traitCollection().userInterfaceIdiom;
    const bool all = idiom == UserInterfaceIdiom::Mac || idiom == UserInterfaceIdiom::TV;
    return {width, all ? contentHeight_ : std::min(contentHeight_, metrics::maximumMenuHeight)};
}

std::shared_ptr<View>
ListView::makeRowView(const Row &row, double width, bool rowStyle, RowParts *parts, bool onPlate) const {
    auto view = std::make_shared<View>();
    view->setUserInteractionEnabled(false);
    view->setFrame({0, row.y, width, row.height});
    // Rows render their text and symbols in colors resolved for the list's traits; a change of
    // appearance builds them again.
    auto traits = traitCollection();
    if (onPlate) {
        traits.userInterfaceStyle = UserInterfaceStyle::Light;
    }
    // The traits the row's glyph views resolve their colors with, under the content view.
    const auto glyphTraits = traits.applying(rowContentTraits());
    const auto &l = layout();
    const double pixel = l.renderScale;
    const auto labelColor = rowLabelColor();
    const auto secondaryLabelColor = Color::secondaryLabel();
    const auto tertiaryLabelColor = Color::tertiaryLabel();
    // The color text is rendered in: a glyph drawn as a material is rendered opaque, as its coverage.
    const auto textColor = [&](const Color &color) {
        return drawsAsMaterial(color, glyphTraits) ? measurementColor : color.components(traits);
    };
    // A text raster, as a template in `color` when the color draws as a material; `flat` keeps the
    // rendered color (the submenu's title row, which cross-fades and stretches its titles).
    const auto alignment =
        effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft
            ? TextAlignment::Right
            : TextAlignment::Natural;
    const auto placeText = [&](const Text &text,
                               double x,
                               double baseline,
                               const Color &color,
                               bool flat = false) -> std::shared_ptr<View> {
        if (!text.image) {
            return nullptr;
        }
        const lightmorph::Rect frame{
            mirroredX(x, text.size.width, width),
            baseline - text.firstBaseline,
            text.size.width,
            text.size.height
        };
        auto textView = !flat && drawsAsMaterial(color, glyphTraits)
                            ? makeMaterialGlyphView(text.image, frame, color)
                            : makeImageView(text.image, frame);
        view->addSubview(textView);
        return textView;
    };
    // A template image in the content colour, or one that keeps its own.
    const auto placeImage = [&](const std::shared_ptr<const Image> &image,
                                lightmorph::Rect frame,
                                const Color &color,
                                bool flat = false) {
        if (image->renderingMode() == ImageRenderingMode::AlwaysOriginal) {
            view->addSubview(makeImageView(image, frame));
            return;
        }
        if (!flat && drawsAsMaterial(color, glyphTraits)) {
            view->addSubview(makeMaterialGlyphView(image, frame, color));
            return;
        }
        view->addSubview(makeTemplateImageView(image, frame, color.components(traits)));
    };
    const auto iconImage = [&](std::shared_ptr<const Image> image, ImageSymbolWeight weight) {
        return configureSymbolImage(std::move(image), l.iconPointSize, weight, pixel);
    };
    const auto placeSymbol = [&](const std::string &name,
                                 double centerX,
                                 double centerY,
                                 const Color &color,
                                 bool flat = false) -> std::shared_ptr<View> {
        std::shared_ptr<View> placed;
        const bool material = !flat && drawsAsMaterial(color, glyphTraits);
        const auto place = [&](const std::shared_ptr<const Image> &image, lightmorph::Size size) {
            const lightmorph::Rect frame{
                mirroredX(centerX - size.width / 2, size.width, width),
                centerY - size.height / 2,
                size.width,
                size.height
            };
            placed = material ? makeMaterialGlyphView(image, frame, color) : makeImageView(image, frame);
            view->addSubview(placed);
        };
        const double pointSize = name.starts_with("chevron") ? l.childPointSize : l.symbolPointSize;
        auto configuration = ImageSymbolConfiguration::withPointSize(
            pointSize, ImageSymbolWeight::Semibold, ImageSymbolScale::Small
        );
        configuration.displayScale = pixel;
        if (const auto symbol = Image::systemNamed(name, configuration)) {
            const auto image = material ? symbol : symbol->withTintColor(Color(color.components(traits)));
            place(image, image->size());
            return placed;
        }
        // Without system resources the decoration is drawn as text in the same style.
        const auto text = makeText(
            std::string(symbolFallbackText(name)),
            Font::systemFont(pointSize, FontWeight::Semibold),
            material ? measurementColor : color.components(traits),
            unbounded,
            1,
            pixel
        );
        if (text.image) {
            place(text.image, text.size);
        }
        return placed;
    };
    switch (row.kind) {
        case Row::Kind::Title:
        case Row::Kind::SectionTitle: {
            const bool menuTitle = row.kind == Row::Kind::Title;
            const auto text = makeText(
                row.text,
                l.header,
                textColor(secondaryLabelColor),
                width - l.contentLeading - l.contentTrailing,
                l.accessibility ? 0 : 20,
                pixel,
                alignment
            );
            const double top = menuTitle ? l.menuTitleTop : l.headerTop;
            placeText(
                text, l.contentLeading, top + roundToPixel(text.firstBaseline, pixel), secondaryLabelColor
            );
            break;
        }
        case Row::Kind::Separator: {
            // That of the Mac goes with the titles.
            const double leading =
                metrics().separatorInset +
                (metrics().fitsTitles ? l.contentLeading - l.contentLeadingWithoutSelection : 0);
            const double length = std::max(0.0, width - leading - metrics().separatorInset);
            view->setFrame({mirroredX(leading, length, width), row.y, length, row.height});
            view->setBackgroundColor(separatorColor());
            break;
        }
        case Row::Kind::Loading: {
            const auto text = makeText(
                Localization::text("Loading…"),
                l.title,
                textColor(secondaryLabelColor),
                width - l.contentLeading - metrics().menuItemInternalPadding,
                1,
                pixel
            );
            placeText(text, l.contentLeading, l.topToFirstBaseline, secondaryLabelColor);
            break;
        }
        case Row::Kind::Large: {
            const auto &element = *row.element;
            const bool titleRow = submenu_ && row.element == menu_;
            const bool title = titleRow && !rowStyle;
            // The row style reproduces the parent's row the title expands from.
            RowLeading leading = titleRow ? titleLeading() : leadingForRow(row);
            if (rowStyle) {
                leading = expansionSource_.value_or(leading);
            }
            const bool submenuRow = std::dynamic_pointer_cast<Menu>(row.element) != nullptr;
            const double trailing = trailingInset(row);
            const auto color = title ? labelColor : contentColor(element);
            // The submenu's title row cross-fades and stretches its titles; it stays flat, and so does what
            // is over a plate.
            const bool flat = titleRow || onPlate;
            // The emphasized title shrinks to fit the lines of the parent's row, whose height it has.
            size_t titleLines = l.titleLines;
            if (title) {
                const double rowLeading = expansionSource_.value_or(leading).textLeading;
                titleLines = makeText(
                                 element.title(),
                                 l.title,
                                 measurementColor,
                                 width - rowLeading - trailing,
                                 l.titleLines,
                                 0,
                                 alignment,
                                 l.titleMinimumScale
                )
                                 .lines;
            }
            const auto text = makeText(
                element.title(),
                title ? l.emphasizedTitle : l.title,
                flat ? color.components(traits) : textColor(color),
                width - leading.textLeading - trailing,
                titleLines,
                pixel,
                alignment,
                title ? metrics::titleMinimumScaleFactor : l.titleMinimumScale
            );
            const auto titleView = placeText(text, leading.textLeading, l.topToFirstBaseline, color, flat);
            if (parts) {
                parts->title = titleView;
            }
            if (const auto shortcut = shortcutOf(element); !shortcut.empty()) {
                const auto shortcutColor =
                    element.canBeHighlighted() ? secondaryLabelColor : tertiaryLabelColor;
                const auto keys = makeText(
                    shortcut,
                    l.title,
                    flat ? shortcutColor.components(traits) : textColor(shortcutColor),
                    unbounded,
                    1,
                    pixel
                );
                placeText(
                    keys,
                    width - metrics().menuItemInternalPadding - keys.size.width,
                    l.topToFirstBaseline,
                    shortcutColor,
                    flat
                );
            }
            const double lastTitleBaseline = l.topToFirstBaseline + (text.lastBaseline - text.firstBaseline);
            if (!element.subtitle().empty()) {
                const auto subtitleColor =
                    element.canBeHighlighted() ? secondaryLabelColor : tertiaryLabelColor;
                const auto subtitle = makeText(
                    element.subtitle(),
                    l.subtitle,
                    flat ? subtitleColor.components(traits) : textColor(subtitleColor),
                    width - leading.textLeading - trailing,
                    l.titleLines,
                    pixel,
                    alignment
                );
                placeText(
                    subtitle,
                    leading.textLeading,
                    lastTitleBaseline + l.baselineToBaseline,
                    subtitleColor,
                    flat
                );
            }
            // The leading image, the selection indicator and the child indicator are centred on the row.
            const double decorationCenter = row.height / 2;
            if (auto image = displayedImage(element); image && leading.imageCenterX) {
                // Emphasized title icons use the semibold symbol weight.
                image =
                    iconImage(image, title ? ImageSymbolWeight::Semibold : ImageSymbolWeight::Unspecified);
                const auto size = fittedImageSize(image, metrics().maximumImageWidth);
                placeImage(
                    image,
                    {mirroredX(*leading.imageCenterX - size.width / 2, size.width, width),
                     decorationCenter - size.height / 2 - image->alignmentRise(),
                     size.width,
                     size.height},
                    color,
                    flat
                );
            }
            const auto state = stateOf(element);
            if (!title && state != MenuElementState::Off) {
                placeSymbol(
                    state == MenuElementState::On ? "checkmark" : "minus",
                    leading.selectionCenterX,
                    decorationCenter,
                    color,
                    flat
                );
            }
            // A submenu's title has one child indicator, the forward chevron, which the title view
            // rotates as it expands; the row-style copy draws none. The indicator uses unmodified label
            // color, whose vibrant material draws it nearly black or white.
            if (submenuRow && (!titleRow || title)) {
                const auto chevron = placeSymbol(
                    rightToLeft_ ? "chevron.backward" : "chevron.forward",
                    width - l.childCenterFromTrailing,
                    decorationCenter,
                    Color::label(),
                    flat
                );
                if (parts) {
                    parts->chevron = chevron;
                }
            }
            break;
        }
        case Row::Kind::Group:
            for (size_t index = 0; index < row.items.size(); ++index) {
                const auto &item = *row.items[index];
                const auto &rect = row.itemRects[index];
                const auto state = stateOf(item);
                const auto *action = dynamic_cast<const Action *>(&item);
                const bool suppressesSelectionHighlight =
                    row.palette && state == MenuElementState::On && action && action->selectedImage();
                if ((state == MenuElementState::On || state == MenuElementState::Mixed) &&
                    !suppressesSelectionHighlight) {
                    const auto [shapeFrame, shapeRadius] = groupItemHighlightShape(row, index);
                    auto selectedBackground = std::make_shared<View>();
                    selectedBackground->setUserInteractionEnabled(false);
                    selectedBackground->setBackgroundColor(Color::tertiarySystemFill());
                    selectedBackground->setClipsToBounds(true);
                    selectedBackground->setFrame(shapeFrame);
                    selectedBackground->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
                    const double limit =
                        std::max(0.0, std::min(shapeFrame.size.width, shapeFrame.size.height) / 2);
                    selectedBackground->layer()->setCornerRadius(std::clamp(shapeRadius, 0.0, limit));
                    view->addSubview(selectedBackground);
                }
                const auto color = contentColor(item);
                const bool medium = row.size == MenuElementSize::Medium;
                const double imageCenterY = medium ? l.mediumIconCenterY : row.height / 2;
                if (const auto image = iconImage(displayedImage(item), ImageSymbolWeight::Unspecified)) {
                    const auto size = fittedImageSize(image, metrics().maximumImageWidth);
                    placeImage(
                        image,
                        {rect.origin.x + (rect.size.width - size.width) / 2,
                         imageCenterY - size.height / 2 - image->alignmentRise(),
                         size.width,
                         size.height},
                        color
                    );
                }
                if (medium) {
                    const auto text = makeText(
                        item.title(),
                        l.mediumTitle,
                        textColor(color),
                        rect.size.width - 2 * metrics().mediumItemMinimumHorizontalMargin,
                        2,
                        pixel,
                        TextAlignment::Center
                    );
                    if (text.image) {
                        const lightmorph::Rect frame{
                            rect.origin.x + (rect.size.width - text.size.width) / 2,
                            l.mediumCaptionBaseline - text.firstBaseline,
                            text.size.width,
                            text.size.height
                        };
                        view->addSubview(
                            drawsAsMaterial(color, glyphTraits)
                                ? makeMaterialGlyphView(text.image, frame, color)
                                : makeImageView(text.image, frame)
                        );
                    }
                }
            }
            break;
    }
    return view;
}

void ListView::layoutSubviews() {
    ensureViews();
    const auto size = bounds().size;
    measureRows(size.width);
    const bool scrolls = contentHeight_ > size.height + 0.5;
    if (scrolls && !scrollView_) {
        scrollView_ = std::make_shared<ScrollView>();
        scrollView_->setShowsHorizontalScrollIndicator(false);
        scrollView_->setShowsVerticalScrollIndicator(!goesByRows());
        scrollView_->setDelegate(std::static_pointer_cast<ListView>(shared_from_this()));
        addSubview(scrollView_);
        scrollView_->addSubview(contentView_);
    } else if (!scrolls && scrollView_) {
        scrollView_->removeFromSuperview();
        scrollView_.reset();
        addSubview(contentView_);
    }
    if (scrollView_) {
        scrollView_->setFrame(bounds());
        scrollView_->setContentSize({size.width, contentHeight_});
        // The indicator keeps clear of the corners, r − 2 from each end for the clamped corner radius r.
        const double radius = std::min(metrics().cornerRadius, std::min(size.width, size.height) / 2);
        const double inset = std::max(0.0, radius - 2);
        scrollView_->setScrollIndicatorInsets({inset, 0, inset, 0});
    }
    if (builtWidth_ != size.width) {
        builtWidth_ = size.width;
        movePlate(nullptr, false);
        for (auto &chevron : chevrons_) {
            if (chevron) {
                chevron->removeFromSuperview();
                chevron.reset();
            }
        }
        for (const auto &row : rows_) {
            if (row->view) {
                row->view->removeFromSuperview();
            }
            if (row->titleParts.chevron) {
                row->titleParts.chevron->removeFromSuperview();
            }
            if (row->rowStyleView) {
                row->rowStyleView->removeFromSuperview();
                row->rowStyleView.reset();
            }
            row->titleParts = {};
            row->rowStyleParts = {};
            const bool titleRow = submenu_ && row->kind == Row::Kind::Large && row->element == menu_;
            row->view = makeRowView(*row, size.width, false, titleRow ? &row->titleParts : nullptr);
            contentView_->addSubview(row->view);
            if (titleRow) {
                row->rowStyleView = makeRowView(*row, size.width, true, &row->rowStyleParts);
                contentView_->addSubview(row->rowStyleView);
                // The chevron belongs to neither copy: it stays opaque and only turns.
                if (const auto chevron = row->titleParts.chevron) {
                    auto frame = untransformedFrame(*chevron);
                    frame.origin.y += row->y;
                    chevron->removeFromSuperview();
                    chevron->setFrame(frame);
                    contentView_->addSubview(chevron);
                }
                for (auto *parts : {&row->titleParts, &row->rowStyleParts}) {
                    if (parts->title) {
                        parts->titleFrame = untransformedFrame(*parts->title);
                    }
                }
            }
        }
    }
    updateShownRows();
    applyTitleExpansion();
    setConcealedElement(concealed_);
    setHighlightedElement(highlighted_.lock());
}

void ListView::setTitleExpansion(double progress, bool collapsing) {
    titleExpansion_ = std::clamp(progress, 0.0, 1.0);
    titleCollapsing_ = collapsing;
    applyTitleExpansion();
}

void ListView::applyTitleExpansion() {
    // The title starts as the parent's row, with its margins, and moves to the title margins without the
    // selection column. The regular and semibold titles cross-fade, each stretched about its leading edge
    // to the other's width; the icons cross-fade; the child indicator turns a quarter clockwise (counter-
    // clockwise right to left). The submenu's own rows are opaque from the start and fade only while
    // collapsing.
    const double p = titleExpansion_;
    const double direction = rightToLeft_ ? -1 : 1;
    // How far the parent's row draws its text after the title's: the margins' and the image
    // column's difference.
    const double shift = expansionSource_ ? expansionSource_->textLeading - titleLeading().textLeading : 0;
    const auto stretch = [&](const RowParts &parts, double scale) {
        if (!parts.title) {
            return;
        }
        const auto &frame = parts.titleFrame;
        const double leading = rightToLeft_ ? frame.origin.x + frame.size.width : frame.origin.x;
        parts.title->setCenter(
            {leading + direction * frame.size.width * scale / 2, frame.origin.y + frame.size.height / 2}
        );
        parts.title->setTransform(lightmorph::Transform3D::scale(scale, 1));
    };
    for (const auto &row : rows_) {
        if (!row->view) {
            continue;
        }
        if (row->rowStyleView) {
            lightmorph::Rect frame{0, row->y, builtWidth_, row->height};
            frame.origin.x = direction * shift * (1 - p);
            row->view->setFrame(frame);
            row->view->setAlpha(p);
            frame.origin.x = -direction * shift * p;
            row->rowStyleView->setFrame(frame);
            row->rowStyleView->setAlpha(1 - p);
            const double emphasized = row->titleParts.titleFrame.size.width;
            const double regular = row->rowStyleParts.titleFrame.size.width;
            if (emphasized > 0 && regular > 0) {
                stretch(row->titleParts, regular / emphasized + (1 - regular / emphasized) * p);
                stretch(row->rowStyleParts, 1 + (emphasized / regular - 1) * p);
            }
            if (const auto &chevron = row->titleParts.chevron) {
                const double angle = direction * std::numbers::pi / 2 * p;
                chevron->setTransform(lightmorph::Transform3D::rotation(angle, 0, 0, 1));
            }
        } else {
            row->view->setAlpha(titleCollapsing_ ? p : 1);
        }
    }
}

void ListView::setConcealedElement(const std::shared_ptr<MenuElement> &element) {
    // The row a displayed submenu expanded from is hidden beneath the submenu's title.
    concealed_ = element;
    for (const auto &row : rows_) {
        if (row->view && row->kind == Row::Kind::Large) {
            row->view->setHidden(element && row->element == element);
        }
    }
}

void ListView::setContentAlpha(double alpha) {
    ensureViews();
    contentView_->setAlpha(alpha);
    for (const auto &chevron : chevrons_) {
        if (chevron) {
            chevron->setAlpha(alpha);
        }
    }
}

double ListView::heightThatFits(lightmorph::Size available) const {
    const double height = std::min(preferredSize(available.width).height, available.height);
    if (traitCollection().userInterfaceIdiom != UserInterfaceIdiom::Mac || contentHeight_ <= height) {
        return height;
    }
    double end = 0;
    for (const auto &row : rows_) {
        if (const double bottom = row->y + row->height; bottom + chevronHeight() <= height) {
            end = std::max(end, bottom);
        }
    }
    return end > 0 ? end + chevronHeight() : height;
}

bool ListView::goesByRows() const {
    return scrollView_ && traitCollection().userInterfaceIdiom == UserInterfaceIdiom::Mac;
}

double ListView::chevronHeight() const {
    const double height = layout().title.pointSize() * metrics::chevronHeight;
    return metrics().sectionInset + std::ceil(height);
}

std::vector<double> ListView::stops() const {
    const double end = std::max(0.0, contentHeight_ - bounds().size.height);
    std::vector<double> result{0};
    for (const auto &row : rows_) {
        if (const double stop = row->y - chevronHeight(); stop > 0 && stop < end) {
            result.push_back(stop);
        }
    }
    result.push_back(end);
    std::ranges::sort(result);
    return result;
}

double ListView::shownOffset() const {
    const double offset = scrollView_ ? scrollView_->contentOffset().y : 0;
    if (!goesByRows()) {
        return offset;
    }
    return std::ranges::min(stops(), {}, [&](double stop) { return std::abs(stop - offset); });
}

std::pair<double, double> ListView::shownRows(double offset) const {
    const double height = bounds().size.height;
    const bool begins = offset <= 0;
    const bool ends = offset >= contentHeight_ - height;
    const double top = offset + (begins ? 0 : chevronHeight());
    const double bottom = offset + height - (ends ? 0 : chevronHeight());
    // None is cut in two.
    double first = bottom;
    double last = top;
    for (const auto &row : rows_) {
        if (row->y > top - 0.01 && row->y + row->height < bottom + 0.01) {
            first = std::min(first, row->y);
            last = std::max(last, row->y + row->height);
        }
    }
    return first < last ? std::pair(begins ? top : first, ends ? bottom : last) : std::pair(top, bottom);
}

void ListView::updateShownRows() {
    const auto size = bounds().size;
    const bool byRows = goesByRows();
    const double offset = byRows ? shownOffset() : 0;
    const auto [top, bottom] = byRows ? shownRows(offset) : std::pair(0.0, contentHeight_);
    const double scrolled = byRows ? scrollView_->contentOffset().y - offset : 0;
    contentView_->setClipsToBounds(byRows);
    contentView_->setFrame({0, scrolled + top, size.width, bottom - top});
    contentView_->setBounds({0, top, size.width, bottom - top});
    for (size_t index = 0; index < chevrons_.size(); ++index) {
        auto &chevron = chevrons_[index];
        const bool up = index == 0;
        const bool shows = byRows && (up ? offset > 0 : offset < contentHeight_ - size.height);
        if (shows && !chevron) {
            chevron = makeScrollChevron(up);
            addSubview(chevron);
        }
        if (chevron) {
            const double center = (metrics().sectionInset + chevronHeight()) / 2;
            const auto extent = chevron->bounds().size;
            chevron->setHidden(!shows);
            chevron->setFrame(
                {(size.width - extent.width) / 2,
                 (up ? center : size.height - center) - extent.height / 2,
                 extent.width,
                 extent.height}
            );
        }
    }
}

std::shared_ptr<View> ListView::makeScrollChevron(bool up) const {
    const auto &l = layout();
    const double size = l.title.pointSize() * metrics::chevronPointSize;
    auto configuration = ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Medium);
    configuration.displayScale = l.renderScale;
    auto view = std::make_shared<View>();
    view->setUserInteractionEnabled(false);
    view->setTraitOverrides(rowContentTraits());
    const char *name = up ? "chevron.up" : "chevron.down";
    auto image = Image::systemNamed(name, configuration);
    lightmorph::Size extent = image ? image->size() : lightmorph::Size{};
    if (!image) {
        const auto font = Font::systemFont(size, FontWeight::Medium);
        const auto text = makeText(
            std::string(symbolFallbackText(name)), font, measurementColor, unbounded, 1, l.renderScale
        );
        image = text.image;
        extent = text.size;
    }
    const lightmorph::Rect frame{0, 0, extent.width, extent.height};
    view->setFrame(frame);
    if (image) {
        view->addSubview(makeMaterialGlyphView(image, frame, Color::secondaryLabel()));
    }
    return view;
}

void ListView::scrollViewDidScroll(ScrollView &) {
    if (goesByRows()) {
        updateShownRows();
    }
}

void ListView::scrollFromChevron(std::optional<lightmorph::Point> point) {
    int direction = 0;
    const auto size = bounds().size;
    if (point && goesByRows() && point->x >= 0 && point->x < size.width) {
        const double offset = shownOffset();
        if (offset > 0 && point->y < chevronHeight()) {
            direction = -1;
        } else if (offset < contentHeight_ - size.height && point->y >= size.height - chevronHeight()) {
            direction = 1;
        }
    }
    if (std::exchange(scrollDirection_, direction) != direction) {
        steppedAt_ = -1;
        setNeedsAnimationUpdate();
    }
}

bool ListView::advanceAnimations(double timestamp) {
    const bool pending = View::advanceAnimations(timestamp);
    if (scrollDirection_ == 0 || !goesByRows()) {
        return pending;
    }
    if (steppedAt_ < 0) {
        steppedAt_ = timestamp;
    }
    if (timestamp - steppedAt_ >= metrics::chevronStep) {
        steppedAt_ = timestamp;
        const auto all = stops();
        const double offset = shownOffset();
        const auto next = scrollDirection_ > 0 ? std::ranges::upper_bound(all, offset)
                                               : std::ranges::lower_bound(all, offset);
        if (scrollDirection_ > 0 ? next == all.end() : next == all.begin()) {
            scrollDirection_ = 0;
            return pending;
        }
        scrollView_->setContentOffset({0, scrollDirection_ > 0 ? *next : *std::prev(next)});
    }
    return true;
}

std::shared_ptr<MenuElement> ListView::elementAtPoint(lightmorph::Point point) const {
    const auto size = bounds().size;
    if (point.x < 0 || point.y < 0 || point.x > size.width || point.y > size.height) {
        return nullptr;
    }
    measureRows(size.width);
    const double offset = shownOffset();
    const double y = point.y + offset;
    if (goesByRows()) {
        const auto [top, bottom] = shownRows(offset);
        if (y < top || y >= bottom) {
            return nullptr;
        }
    }
    for (const auto &row : rows_) {
        if (y < row->y || y >= row->y + row->height) {
            continue;
        }
        if (row->kind == Row::Kind::Large) {
            return row->element->canBeHighlighted() ? row->element : nullptr;
        }
        if (row->kind == Row::Kind::Group) {
            for (size_t index = 0; index < row->items.size(); ++index) {
                const auto &rect = row->itemRects[index];
                if (point.x >= rect.origin.x && point.x < rect.origin.x + rect.size.width) {
                    return row->items[index]->canBeHighlighted() ? row->items[index] : nullptr;
                }
            }
        }
        return nullptr;
    }
    return nullptr;
}

std::vector<std::shared_ptr<MenuElement>> ListView::elements() const {
    std::vector<std::shared_ptr<MenuElement>> result;
    for (const auto &row : rows_) {
        if (row->kind == Row::Kind::Large) {
            result.push_back(row->element);
        }
        if (row->kind == Row::Kind::Group) {
            result.insert(result.end(), row->items.begin(), row->items.end());
        }
    }
    return result;
}

std::vector<std::shared_ptr<MenuElement>> ListView::highlightableElements() const {
    auto result = elements();
    std::erase_if(result, [](const auto &element) { return !element->canBeHighlighted(); });
    return result;
}

void ListView::scrollToElement(const MenuElement &element) {
    const auto rect = rectForElement(element);
    if (!scrollView_ || !rect) {
        return;
    }
    const double height = bounds().size.height;
    auto offset = scrollView_->contentOffset();
    if (goesByRows()) {
        const double shown = shownOffset();
        const double y = rect->origin.y + shown;
        auto all = stops();
        std::erase_if(all, [&](double stop) {
            const auto [top, bottom] = shownRows(stop);
            return y < top - 0.01 || y + rect->size.height > bottom + 0.01;
        });
        if (!all.empty()) {
            offset.y = std::ranges::min(all, {}, [&](double stop) { return std::abs(stop - shown); });
        }
        scrollView_->setContentOffset(offset);
        setHighlightedElement(highlighted_.lock());
        return;
    }
    if (rect->origin.y < 0) {
        offset.y += rect->origin.y;
    } else if (rect->origin.y + rect->size.height > height) {
        offset.y += rect->origin.y + rect->size.height - height;
    }
    offset.y = std::clamp(offset.y, 0.0, std::max(0.0, contentHeight_ - height));
    scrollView_->setContentOffset(offset);
    setHighlightedElement(highlighted_.lock());
}

bool ListView::isHeaderPoint(lightmorph::Point point) const {
    return submenu_ && elementAtPoint(point) == menu_;
}

std::optional<lightmorph::Rect> ListView::rectForElement(const MenuElement &element) const {
    const auto size = bounds().size;
    measureRows(size.width);
    const double offset = shownOffset();
    for (const auto &row : rows_) {
        if ((row->kind == Row::Kind::Large || row->kind == Row::Kind::Loading) &&
            row->element.get() == &element) {
            return lightmorph::Rect{0, row->y - offset, size.width, row->height};
        }
        for (size_t index = 0; index < row->items.size(); ++index) {
            if (row->items[index].get() == &element) {
                auto rect = row->itemRects[index];
                rect.origin.y = row->y - offset;
                return rect;
            }
        }
    }
    return std::nullopt;
}

void ListView::clearHighlightImmediately() {
    highlighted_.reset();
    ensureViews();
    movePlate(nullptr, false);
    static_cast<SelectionView &>(*selectionView_).hideImmediately();
}

void ListView::movePlate(const Row *row, bool animated) {
    if (row == platedRow_) {
        return;
    }
    platedRow_ = row;
    const auto &style = metrics().plate;
    static const auto options = AnimationOptions().withTimingCurve({0.25, 0.1, 0.25, 1});
    if (const auto left = std::exchange(plate_, nullptr)) {
        if (animated) {
            View::animate(
                0.2,
                0,
                options,
                [&] { left->setTransform(lightmorph::Transform3D::identity); },
                [left](bool) { left->removeFromSuperview(); }
            );
            View::animate(0.06, 0, options, [&] { left->setAlpha(0); });
        } else {
            left->removeFromSuperview();
        }
    }
    if (!row || !style) {
        return;
    }
    const double width = bounds().size.width;
    const double inset = metrics().highlightInset;
    const double rowWidth = std::max(1.0, width - 2 * inset);
    // At rest it has the row's size, so that its content is that of the row.
    const double scale = 1 + 2 * style->growth / rowWidth;
    const double height = (row->height + 2 * style->growth) / scale;
    plate_ = std::make_shared<View>();
    plate_->setUserInteractionEnabled(false);
    plate_->setFrame({inset, shownOffset() + row->y + (row->height - height) / 2, rowWidth, height});
    const auto background = std::make_shared<View>();
    background->setFrame(plate_->bounds());
    background->setBackgroundColor(style->fill);
    background->setClipsToBounds(true);
    for (const auto &layer : {plate_->layer(), background->layer()}) {
        layer->setCornerCurve(lightmorph::CornerCurve::Continuous);
        layer->setCornerRadius(std::min(style->cornerRadius / scale, height / 2));
    }
    plate_->addSubview(background);
    if (style->growth > 0) {
        const bool dark = traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark;
        const auto &layer = plate_->layer();
        layer->setShadowColor({0, 0, 0, 1});
        layer->setShadowPathIsBounds(true);
        layer->setShadowOpacity(dark ? 0.3f : 0.2f);
        layer->setShadowRadius(15);
        layer->setShadowOffset({0, 20});
    }
    const auto content = makeRowView(*row, width, false, nullptr, true);
    content->setFrame({-inset, (height - row->height) / 2, width, row->height});
    plate_->addSubview(content);
    contentView_->addSubview(plate_);
    const auto lift = [plate = plate_, scale] {
        plate->setAlpha(1);
        plate->setTransform(lightmorph::Transform3D::scale(scale, scale));
    };
    if (animated) {
        plate_->setAlpha(0);
        View::animate(0.12, 0, options, lift);
    } else {
        lift();
    }
}

void ListView::setHighlightedElement(const std::shared_ptr<MenuElement> &element) {
    highlighted_ = element;
    ensureViews();
    std::optional<lightmorph::Rect> rect;
    if (element) {
        rect = rectForElement(*element);
    }
    auto &selection = static_cast<SelectionView &>(*selectionView_);
    if (!rect) {
        movePlate(nullptr, true);
        if (selection.isShown()) {
            selection.hide();
        }
        return;
    }
    const double offset = shownOffset();
    lightmorph::Rect frame = *rect;
    frame.origin.y += offset;
    double radius = metrics().largeItemCornerRadius;
    bool grouped = false;
    for (const auto &row : rows_) {
        if (row->element == element && metrics().plate) {
            if (selection.isShown()) {
                selection.hideImmediately();
            }
            movePlate(row.get(), true);
            return;
        }
        if (row->kind != Row::Kind::Group) {
            continue;
        }
        for (size_t index = 0; index < row->items.size(); ++index) {
            if (row->items[index].get() == element.get()) {
                std::tie(frame, radius) = groupItemHighlightShape(*row, index);
                frame.origin.y += row->y;
                grouped = true;
                break;
            }
        }
        if (grouped) {
            break;
        }
    }
    movePlate(nullptr, true);
    if (!grouped) {
        frame.origin.x += metrics().highlightInset;
        frame.size.width = std::max(0.0, frame.size.width - 2 * metrics().highlightInset);
    }
    selection.moveTo(frame, radius);
}

void ListView::setEmphasized(bool emphasized) {
    ensureViews();
    if (scrollView_) {
        if (const auto pan = scrollView_->panGestureRecognizer()) {
            pan->setEnabled(emphasized);
        }
    }
}
} // namespace morphglass::detail::contextMenu
