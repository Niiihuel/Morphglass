//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Source/Views/Widget/WidgetGallery.h"
#include "Source/Glass/GlassGroupView/GlassGroupView.h"
#include "Source/Glass/ViewGlass/ViewGlass.h"
#include "Source/Views/Widget/WidgetBadge.h"
#include "Source/Views/Widget/WidgetBoardLayout.h"
#include "Source/Views/Widget/WidgetColors.h"
#include "Source/Views/Widget/WidgetIntroduction.h"
#include "Morphglass/Events/FocusSystem/FocusSystem.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/PanGestureRecognizer/PanGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Interactions/ToolTipInteraction/ToolTipInteraction.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/ScrollView/ScrollView.h"
#include "Morphglass/Views/SearchTextField/SearchTextField.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Morphglass/Views/VisualEffectView/VisualEffectView.h"
#include "Morphglass/Views/Widget/WidgetView.h"
#include "Morphglass/VisualEffects/BlurEffect.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <span>
#include <utility>

namespace morphglass::detail::widget {
Color tone(float light, float dark, float lightAlpha, float darkAlpha) {
    return Color::dynamic([=](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                   ? Color(lightmorph::Color{dark, dark, dark, darkAlpha})
                   : Color(lightmorph::Color{light, light, light, lightAlpha});
    });
}

namespace {
// Measured on macOS 27, from the corner of the sheet.
constexpr double sidebarWidth = 240;
constexpr double listTop = 68;
constexpr double barHeight = 62;
constexpr double fieldHeight = 28;
constexpr double fieldInset = 8;
constexpr double rowHeight = 40;
constexpr double rowInset = 14;
constexpr double rowRadius = 10;
constexpr double rowTitle = 54;
constexpr double iconSide = 32;
constexpr double iconMiddle = 34;
constexpr double textSize = 13;
constexpr double captionSize = 11;
constexpr double cornerRadius = 16;
constexpr double barBlur = 12;
// Of the previews, two to a row.
constexpr double columnWidth = 256;
constexpr double headingInset = 20;
constexpr double headingTop = 11;
constexpr double headingHeight = 15;
constexpr double headingGap = 45;
constexpr double captionGap = 24;
constexpr double captionWidth = 184;
constexpr double captionHeight = 16;
constexpr double rowGap = 44;
constexpr double sectionGap = 40;
// Of the suggestions, which are the desktop's grid in small.
constexpr double suggestionScale = 110.42 / 164;
constexpr double suggestionGap = 16;
// Of the card over them, from the corner of the previews.
constexpr lightmorph::Point introductionOrigin{8, 16};
constexpr double introductionHeight = 181;
constexpr float lineOpacity = 0.14F;
constexpr float shadowOpacity = 0.13F;
constexpr double shadowRadius = 2;
constexpr double dragSlop = 4;

double scaleOf(WidgetFamily family) {
    switch (family) {
        case WidgetFamily::Small:
            return 102.0 / 164;
        case WidgetFamily::Medium:
            return 213.5 / 344;
        case WidgetFamily::Large:
            return 194.0 / 344;
        case WidgetFamily::ExtraLargePortrait:
            return 194.0 / 704;
        default:
            return 221.0 / 704;
    }
}

Color ink() {
    return tone(0, 1, 1, 1);
}

Color paleInk() {
    return tone(0, 1, 0.5F, 0.5F);
}

Color lineColor() {
    return tone(0, 1, 0.1F, 0.14F);
}

// Around its capsule, which a field without a border does not have.
class Field final : public SearchTextField {
    public:
    std::optional<FocusEffect> focusEffect() const override {
        const auto size = bounds().size;
        return FocusEffect{.rect = {0, 0, size.width, size.height}, .cornerRadius = size.height / 2};
    }
};

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char letter) {
        return char(std::tolower(letter));
    });
    return text;
}

std::shared_ptr<Label> makeLabel(const std::string &text, double size, FontWeight weight, Color color) {
    const auto label = std::make_shared<Label>();
    label->setText(text);
    label->setFont(Font::systemFont(size, weight));
    label->setTextColor(std::move(color));
    return label;
}
} // namespace

// An app in the list.
class Gallery::Row final : public View {
    public:
    Row(std::string application, std::shared_ptr<const Image> image)
        : application_(std::move(application)), image_(std::move(image)) {}

    void install(bool isSelected, std::function<void()> selects) {
        layer()->setCornerRadius(rowRadius);
        layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        if (isSelected) {
            setBackgroundColor(tone(0, 1, 0.08F, 0.1F));
        }
        if (application_.empty()) {
            const auto sign = makeSign(paleInk());
            sign->setFrame({9, 13.5, 23, 15});
            addSubview(sign);
        } else if (image_) {
            const auto icon = std::make_shared<ImageView>(image_);
            icon->setFrame(
                {iconMiddle - rowInset - iconSide / 2, (rowHeight - iconSide) / 2, iconSide, iconSide}
            );
            addSubview(icon);
        }
        const auto name = application_.empty() ? Localization::text("All Widgets") : application_;
        title_ = makeLabel(name, textSize, FontWeight::Regular, ink());
        addSubview(title_);
        setAccessibilityLabel(name);
        setAccessibilityTraits(
            isSelected ? AccessibilityTraits::Button | AccessibilityTraits::Selected
                       : AccessibilityTraits::Button
        );
        selects_ = std::move(selects);
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(std::static_pointer_cast<Row>(shared_from_this()), &Row::tapped);
        addGestureRecognizer(tap);
    }

    protected:
    void layoutSubviews() override {
        title_->setFrame({rowTitle - rowInset, 1, bounds().size.width - rowTitle, rowHeight});
    }

    private:
    void tapped(TapGestureRecognizer &) {
        // It replaces the rows, and this is one of them.
        const auto selects = selects_;
        selects();
    }

    std::string application_;
    std::shared_ptr<const Image> image_;
    std::function<void()> selects_;
    std::shared_ptr<Label> title_;
};

// A widget in small, with the button that the pointer brings up.
class Gallery::Preview final : public View {
    public:
    Preview(const Widget &widget, WidgetFamily family, double scale, std::weak_ptr<Gallery> gallery)
        : view_(WidgetView::create(widget, family, true)), scale_(scale), gallery_(std::move(gallery)) {}

    void install() {
        const auto full = sizeOfWidget(view_->family());
        setBounds({0, 0, full.width * scale_, full.height * scale_});
        // A line around it, and a soft shadow.
        const auto line = std::make_shared<View>();
        line->setUserInteractionEnabled(false);
        line->setBackgroundColor(Color(lightmorph::Color{0, 0, 0, lineOpacity}));
        line->layer()->setCornerRadius(27.5 * scale_ + 1);
        line->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
        line->setFrame({-1, -1, full.width * scale_ + 2, full.height * scale_ + 2});
        addSubview(line);
        layer()->setCornerRadius(27.5 * scale_);
        layer()->setShadowOpacity(shadowOpacity);
        layer()->setShadowRadius(shadowRadius);
        layer()->setShadowOffset({0, 0});
        view_->setUserInteractionEnabled(false);
        view_->setBounds({0, 0, full.width, full.height});
        view_->setCenter({full.width * scale_ / 2, full.height * scale_ / 2});
        view_->setTransform(lightmorph::Transform3D::scale(scale_, scale_, 1));
        addSubview(view_);
        badge_ = Badge::create(Badge::Kind::Add);
        badge_->setUserInteractionEnabled(false);
        badge_->setHidden(true);
        badge_->setFrame({-Badge::overhang, -Badge::overhang, Badge::side, Badge::side});
        addSubview(badge_);
        const auto name = view_->widget().name + " – " + nameOf(view_->family());
        addInteraction(std::make_shared<ToolTipInteraction>(name));
        setAccessibilityLabel(name);
        setAccessibilityTraits(AccessibilityTraits::Button);

        const auto self = std::static_pointer_cast<Preview>(shared_from_this());
        const auto hover = std::make_shared<HoverGestureRecognizer>();
        hover->addTarget(self, &Preview::hovered);
        addGestureRecognizer(hover);
        const auto tap = std::make_shared<TapGestureRecognizer>();
        tap->addTarget(self, &Preview::tapped);
        addGestureRecognizer(tap);
        const auto pan = std::make_shared<PanGestureRecognizer>();
        pan->setHysteresis(dragSlop);
        pan->setShouldReceive([weak = std::weak_ptr(self)](const PointerEvent &event) {
            if (const auto preview = weak.lock(); preview && event.phase == PointerPhase::Began) {
                preview->press(event.location);
            }
            return true;
        });
        pan->addTarget(self, &Preview::panned);
        addGestureRecognizer(pan);
    }

    private:
    GalleryPick pick(lightmorph::Point point) const {
        return {view_->widget(), view_->family(), scale_, point, grab_};
    }

    // Where the pointer is in it, which stays so while it is dragged.
    void press(lightmorph::Point point) {
        const auto corner = convertPointToView({0, 0}, nullptr).value_or(point);
        grab_ = {point.x - corner.x, point.y - corner.y};
    }

    void hovered(HoverGestureRecognizer &gesture) {
        badge_->setHidden(gesture.state() != GestureState::Began && gesture.state() != GestureState::Changed);
    }

    void tapped(TapGestureRecognizer &gesture) {
        if (const auto gallery = gallery_.lock()) {
            gallery->handlers_.chosen(pick(gesture.locationInView().value_or(lightmorph::Point{})));
        }
    }

    void panned(PanGestureRecognizer &gesture) {
        if (const auto gallery = gallery_.lock()) {
            badge_->setHidden(true);
            gallery->handlers_.dragged(
                pick(gesture.locationInView().value_or(lightmorph::Point{})), gesture.state()
            );
        }
    }

    std::shared_ptr<WidgetView> view_;
    double scale_;
    std::weak_ptr<Gallery> gallery_;
    std::shared_ptr<Badge> badge_;
    lightmorph::Point grab_;
};

Gallery::Gallery(std::vector<Widget> widgets, std::vector<WidgetSuggestion> suggestions, Handlers handlers)
    : widgets_(std::move(widgets)), suggestions_(std::move(suggestions)), handlers_(std::move(handlers)) {}

std::shared_ptr<Gallery>
Gallery::create(std::vector<Widget> widgets, std::vector<WidgetSuggestion> suggestions, Handlers handlers) {
    const auto gallery = std::shared_ptr<Gallery>(
        new Gallery(std::move(widgets), std::move(suggestions), std::move(handlers))
    );
    gallery->install();
    return gallery;
}

void Gallery::install() {
    glass_ = std::make_shared<glass::GlassGroupView>();
    glass_->setUserInteractionEnabled(false);
    addSubview(glass_);
    plate_ = std::make_shared<View>();
    plate_->setClipsToBounds(true);
    // Its lower corners are out of the screen.
    plate_->layer()->setCornerRadius(cornerRadius);
    plate_->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    addSubview(plate_);

    content_ = std::make_shared<ScrollView>();
    content_->setContentInset({0, 0, barHeight, 0});
    plate_->addSubview(content_);
    if (handlers_.introductionClosed) {
        introduction_ = Introduction::create([weak = weak_from_this()] {
            if (const auto self = std::static_pointer_cast<Gallery>(weak.lock())) {
                self->closeIntroduction();
            }
        });
        introduction_->setFrame(
            {introductionOrigin.x, introductionOrigin.y, Introduction::size.width, Introduction::size.height}
        );
        content_->addSubview(introduction_);
    }
    sidebar_ = std::make_shared<ScrollView>();
    sidebar_->setContentInset({0, 0, barHeight, 0});
    plate_->addSubview(sidebar_);
    bar_ = std::make_shared<VisualEffectView>(BlurEffect::effectWithBlurRadius(barBlur));
    plate_->addSubview(bar_);
    for (auto *line : {&column_, &line_}) {
        *line = std::make_shared<View>();
        (*line)->setUserInteractionEnabled(false);
        (*line)->setBackgroundColor(lineColor());
        plate_->addSubview(*line);
    }

    const auto weak = weak_from_this();
    search_ = std::make_shared<Field>();
    search_->setBorderStyle(TextFieldBorderStyle::None);
    search_->setBarPointSize(textSize);
    search_->setFont(Font::systemFont(textSize));
    search_->setPlaceholderColor(paleInk());
    search_->setContentInsets(fieldInset, fieldInset);
    search_->setBackgroundColor(tone(0, 1, 0.04F, 0.25F));
    search_->layer()->setCornerRadius(fieldHeight / 2);
    search_->setPlaceholder(Localization::text("Search Widgets"));
    search_->addAction(
        [weak](const auto &) {
            if (const auto self = std::static_pointer_cast<Gallery>(weak.lock())) {
                self->select({});
            }
        },
        ControlEvent::EditingChanged
    );
    plate_->addSubview(search_);
    hint_ = makeLabel(
        Localization::text("Drag a widget to place it on the desktop…"), textSize, FontWeight::Semibold, ink()
    );
    hint_->setHidden(!handlers_.hasDesktop);
    plate_->addSubview(hint_);
    auto configuration = ButtonConfiguration{};
    configuration.style = ButtonConfiguration::Style::Filled;
    configuration.cornerRadius = ButtonConfiguration::capsule;
    configuration.title = Localization::text("Done");
    configuration.titleFont = Font::systemFont(textSize, FontWeight::Medium);
    configuration.contentInsets = {};
    done_ = std::make_shared<Button>(ButtonType::System);
    done_->setConfiguration(configuration);
    done_->addAction(
        [weak](const auto &) {
            if (const auto self = std::static_pointer_cast<Gallery>(weak.lock())) {
                self->handlers_.done();
            }
        },
        ControlEvent::TouchUpInside
    );
    plate_->addSubview(done_);
    updateRows();
    updatePreviews();
}

std::vector<std::string> Gallery::applications() const {
    const auto wanted = lowered(search_->text());
    const auto has = [&](const std::string &text) { return lowered(text).find(wanted) != std::string::npos; };
    std::vector<std::string> result;
    for (const auto &widget : widgets_) {
        if ((has(widget.application) || has(widget.name)) &&
            std::ranges::find(result, widget.application) == result.end()) {
            result.push_back(widget.application);
        }
    }
    std::ranges::sort(result, {}, lowered);
    return result;
}

void Gallery::select(std::string application) {
    selected_ = std::move(application);
    updateRows();
    updatePreviews();
    content_->setContentOffset({0, 0});
}

void Gallery::closeIntroduction() {
    // Its button, which is being pressed, goes with it.
    const auto introduction = std::exchange(introduction_, nullptr);
    introduction->removeFromSuperview();
    updatePreviews();
    handlers_.introductionClosed();
}

void Gallery::updateRows() {
    for (const auto &view : std::vector(sidebar_->subviews())) {
        if (std::dynamic_pointer_cast<Row>(view)) {
            view->removeFromSuperview();
        }
    }
    double top = 0;
    const auto add = [&](const std::string &application, std::shared_ptr<const Image> image) {
        const auto row = std::make_shared<Row>(application, std::move(image));
        row->install(application == selected_, [weak = weak_from_this(), application] {
            if (const auto self = std::static_pointer_cast<Gallery>(weak.lock())) {
                self->select(application);
            }
        });
        row->setFrame({rowInset, top, sidebarWidth - 2 * rowInset, rowHeight});
        sidebar_->addSubview(row);
        top += rowHeight;
    };
    add({}, nullptr);
    for (const auto &application : applications()) {
        add(application, std::ranges::find(widgets_, application, &Widget::application)->applicationImage);
    }
    sidebar_->setContentSize({sidebarWidth, top});
}

void Gallery::updatePreviews() {
    for (const auto &view : std::vector(content_->subviews())) {
        if (std::dynamic_pointer_cast<Preview>(view) || std::dynamic_pointer_cast<Label>(view)) {
            view->removeFromSuperview();
        }
    }
    double top = headingTop;
    const bool isFirst = selected_.empty() && search_->text().empty();
    if (introduction_) {
        introduction_->setHidden(!isFirst);
        top += isFirst ? introductionHeight : 0;
    }
    if (isFirst && !suggestions_.empty()) {
        top = addSuggestions(top);
    }
    for (const auto &application : applications()) {
        if (selected_.empty() || application == selected_) {
            top = addApplication(application, top);
        }
    }
    content_->setContentSize({2 * columnWidth, top});
}

void Gallery::addText(
    const std::string &text, double size, bool strong, Color color, lightmorph::Rect frame
) {
    const auto label =
        makeLabel(text, size, strong ? FontWeight::Semibold : FontWeight::Regular, std::move(color));
    label->setNumberOfLines(0);
    if (frame.size.width <= captionWidth) {
        label->setTextAlignment(TextAlignment::Center);
    }
    label->setFrame(frame);
    content_->addSubview(label);
}

void Gallery::addPreview(const Widget &widget, WidgetFamily family, double scale, lightmorph::Point center) {
    const auto preview = std::make_shared<Preview>(
        widget, family, scale, std::static_pointer_cast<Gallery>(shared_from_this())
    );
    preview->install();
    preview->setCenter(center);
    content_->addSubview(preview);
}

double Gallery::addSuggestions(double top) {
    addText(
        Localization::text("Suggestions"),
        textSize - 1,
        true,
        paleInk(),
        {headingInset, top, 2 * columnWidth - headingInset, headingHeight}
    );
    top += headingHeight + suggestionGap;
    // Each at the first place of four columns where it fits.
    std::vector<lightmorph::Rect> taken;
    const lightmorph::Rect area{0, 0, 4 * place - gap, 1e6};
    double bottom = 0;
    for (const auto &[kind, family] : suggestions_) {
        const auto widget = std::ranges::find(widgets_, kind, &Widget::kind);
        if (widget == widgets_.end()) {
            continue;
        }
        const auto size = sizeOfWidget(family);
        const auto places = freePlaces({0, 0, size.width, size.height}, taken, area);
        const auto first = std::ranges::min_element(places, [](const auto &a, const auto &b) {
            return std::pair(a.origin.y, a.origin.x) < std::pair(b.origin.y, b.origin.x);
        });
        taken.push_back(*first);
        addPreview(
            *widget,
            family,
            suggestionScale,
            {headingInset + (first->origin.x + size.width / 2) * suggestionScale,
             top + (first->origin.y + size.height / 2) * suggestionScale}
        );
        bottom = std::max(bottom, (first->origin.y + size.height) * suggestionScale);
    }
    return top + bottom + sectionGap;
}

double Gallery::addApplication(const std::string &application, double top) {
    addText(
        application,
        captionSize,
        true,
        paleInk(),
        {headingInset, top, 2 * columnWidth - headingInset, headingHeight}
    );
    top += headingHeight + headingGap;
    std::vector<std::pair<const Widget *, WidgetFamily>> all;
    for (const auto &widget : widgets_) {
        if (widget.application == application) {
            for (const auto family : widget.families) {
                all.emplace_back(&widget, family);
            }
        }
    }
    for (size_t index = 0; index < all.size(); index += 2) {
        const auto pair = std::span(all).subspan(index, std::min<size_t>(2, all.size() - index));
        double tallest = 0;
        for (const auto &[widget, family] : pair) {
            tallest = std::max(tallest, sizeOfWidget(family).height * scaleOf(family));
        }
        const double captions = top + tallest + captionGap;
        double lines = 0;
        for (size_t column = 0; column < pair.size(); ++column) {
            const auto &[widget, family] = pair[column];
            const double middle = (column + 0.5) * columnWidth;
            addPreview(*widget, family, scaleOf(family), {middle, top + tallest / 2});
            const double left = middle - captionWidth / 2;
            addText(widget->name, captionSize, true, ink(), {left, captions, captionWidth, captionHeight});
            const auto measured = makeLabel(widget->description, captionSize, FontWeight::Regular, paleInk());
            measured->setNumberOfLines(0);
            const double height = std::ceil(measured->sizeThatFits({captionWidth, 1e4}).height);
            addText(
                widget->description,
                captionSize,
                false,
                paleInk(),
                {left, captions + captionHeight, captionWidth, height}
            );
            lines = std::max(lines, captionHeight + height);
        }
        top = captions + lines + rowGap;
    }
    return top;
}

void Gallery::layoutSubviews() {
    const auto size = bounds().size;
    // The corners under the screen's edge are not seen.
    const lightmorph::Rect whole{0, 0, size.width, size.height + 2 * cornerRadius};
    glass_->setFrame(bounds());
    glass_->setShapes({{.rect = whole, .cornerRadius = cornerRadius}});
    auto resolved = glass::ViewGlass{}.resolve(size, traitCollection());
    // A window's, and not a control's: even inside, with a fainter edge and a larger shadow. Measured over
    // black, gray and blue.
    const bool dark = traitCollection().userInterfaceStyle == UserInterfaceStyle::Dark;
    resolved.bleedOpacity = 0;
    resolved.faceWhite = dark ? 1.07 : 1.085;
    resolved.faceBlack = dark ? 0.139 : 0.416;
    resolved.faceMaxLuminance = dark ? 0.337 : resolved.faceMaxLuminance;
    resolved.highlightLuminance = 0.906;
    resolved.highlightChroma = 1.12;
    resolved.highlightBias = 0.143;
    resolved.shadowOpacity = 1;
    resolved.shadowRadius = dark ? 23 : 20;
    resolved.shadowOffset = 12;
    resolved.shadowColor = {0, 0, 0, dark ? 0.42F : 0.26F};
    glass_->setResolvedGlass(resolved);
    plate_->setFrame(whole);
    const double bottom = size.height - barHeight;
    search_->setFrame({20, 20, 200, fieldHeight});
    sidebar_->setFrame({0, listTop, sidebarWidth, size.height - listTop});
    content_->setFrame({sidebarWidth + 1, 0, size.width - sidebarWidth - 1, size.height});
    bar_->setFrame({0, bottom, size.width, barHeight});
    column_->setFrame({sidebarWidth, 0, 1, bottom});
    line_->setFrame({sidebarWidth, bottom - 1, size.width - sidebarWidth, 1});
    hint_->setFrame({20, bottom + 23, size.width - 160, 16});
    done_->setFrame({size.width - 20 - 84, bottom + 17, 84, 28});
}

void Gallery::traitCollectionDidChange(const TraitCollection &previous) {
    View::traitCollectionDidChange(previous);
    setNeedsLayout();
}
} // namespace morphglass::detail::widget
