//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "UiUi/Controllers/TextFormattingViewController/TextFormattingViewController.h"
#include "UiUi/Controllers/ColorPickerViewController/ColorPickerViewController.h"
#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include "UiUi/Images/Image.h"
#include "UiUi/Menus/Action/Action.h"
#include "UiUi/Menus/Menu/Menu.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/ControlGroup/ControlGroup.h"
#include "UiUi/Views/Label/Label.h"
#include "UiUi/Views/ScrollView/ScrollView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace uiui {
namespace {
using Component = TextFormattingComponent;
using Kind = TextFormattingChange::Kind;

constexpr double margin = 16;
constexpr double headerHeight = 58;
constexpr double headerGap = 8;
constexpr double rowHeight = 44;
constexpr double gap = 14;
constexpr double closeSide = 44;
constexpr double defaultWidth = 375;
constexpr double stylePadding = 12;
constexpr std::array fontSizes{9.0, 10.0, 11.0, 12.0, 14.0, 18.0, 24.0, 36.0, 48.0, 64.0, 72.0, 96.0};
constexpr std::array lineHeights{1.0, 1.15, 1.5, 2.0};

struct HighlightName {
    TextHighlight highlight;
    const char *title;
    Color (*color)();
};

const std::array highlights{
    HighlightName{TextHighlight::Default, "Default", Color::systemYellow},
    HighlightName{TextHighlight::Purple, "Purple", Color::systemPurple},
    HighlightName{TextHighlight::Pink, "Pink", Color::systemPink},
    HighlightName{TextHighlight::Orange, "Orange", Color::systemOrange},
    HighlightName{TextHighlight::Mint, "Mint", Color::systemMint},
    HighlightName{TextHighlight::Blue, "Blue", Color::systemBlue},
};

// A number without the zeros after its point.
std::string text(double value) {
    auto result = std::to_string(value);
    result.erase(result.find_last_not_of('0') + 1);
    if (result.back() == '.') {
        result.pop_back();
    }
    return result;
}

template <typename T> std::optional<T> onlyOne(const std::vector<T> &values) {
    return values.size() == 1 ? std::optional(values.front()) : std::nullopt;
}

void paint(Button &button, bool on) {
    auto configuration = *button.configuration();
    configuration.style = on ? ButtonConfiguration::Style::Filled : ButtonConfiguration::Style::Plain;
    configuration.backgroundColor = on ? std::nullopt : std::optional(Color::tertiarySystemFill());
    configuration.foregroundColor = on ? Color::white() : Color::label();
    button.setConfiguration(std::move(configuration));
}
} // namespace

// The panel's own pickers report to it.
class TextFormattingViewController::Receiver final : public FontPickerViewControllerDelegate,
                                                     public ColorPickerViewControllerDelegate {
    public:
    explicit Receiver(TextFormattingViewController &panel) : panel_(panel) {}

    void fontPickerViewControllerDidPickFont(FontPickerViewController &picker) override {
        const auto lifetime = panel_.shared_from_this();
        const auto font = *picker.selectedFont();
        picker.dismiss();
        panel_.change({Kind::Font, font});
    }

    void
    colorPickerViewControllerDidSelectColor(ColorPickerViewController &, const Color &color, bool) override {
        const auto lifetime = panel_.shared_from_this();
        panel_.change({Kind::TextColor, color});
    }

    private:
    // The panel owns this and the pickers hold it weakly.
    TextFormattingViewController &panel_;
};

TextFormattingViewController::TextFormattingViewController(TextFormattingConfiguration configuration)
    : configuration_(std::move(configuration)), receiver_(std::make_shared<Receiver>(*this)) {
    setTitle("Format");
    const double rows = static_cast<double>(configuration_.groups.size());
    setPreferredContentSize(
        {defaultWidth, headerHeight + headerGap + rows * (rowHeight + gap) - gap + margin}
    );
}

TextFormattingViewController::~TextFormattingViewController() = default;

void TextFormattingViewController::setFormattingDescriptor(TextFormattingDescriptor descriptor) {
    descriptor_ = std::move(descriptor);
    const auto &fonts = descriptor_.fonts;
    bold_ = !fonts.empty() && std::ranges::all_of(fonts, [](const Font &font) {
        return font.weight() >= FontWeight::Semibold;
    });
    italic_ = !fonts.empty() && std::ranges::all_of(fonts, &Font::isItalic);
    showFormatting();
}

void TextFormattingViewController::showFormatting() {
    for (const auto &update : updates_) {
        update();
    }
}

void TextFormattingViewController::change(TextFormattingChange change) {
    const auto &value = change.value;
    const auto resize = [&](auto size) {
        for (auto &font : descriptor_.fonts) {
            font = font.withSize(size(font.pointSize()));
        }
    };
    switch (change.kind) {
        case Kind::Bold:
            bold_ = std::get<bool>(value);
            break;
        case Kind::Italic:
            italic_ = std::get<bool>(value);
            break;
        case Kind::Underline:
            descriptor_.underline = std::get<bool>(value);
            break;
        case Kind::Strikethrough:
            descriptor_.strikethrough = std::get<bool>(value);
            break;
        case Kind::DecreaseFontSize:
            resize([](double size) { return std::max(1.0, size - 1); });
            break;
        case Kind::IncreaseFontSize:
            resize([](double size) { return size + 1; });
            break;
        case Kind::FontSize:
            resize([&](double) { return std::get<double>(value); });
            break;
        case Kind::Font:
            descriptor_.fonts = {std::get<Font>(value)};
            break;
        case Kind::Style:
            descriptor_.styleKey = std::get<std::string>(value);
            break;
        case Kind::Highlight:
            descriptor_.highlights.clear();
            if (const auto *highlight = std::get_if<TextHighlight>(&value)) {
                highlight_ = *highlight;
                descriptor_.highlights = {*highlight};
            }
            break;
        case Kind::LineHeight:
            descriptor_.lineHeight = std::get<double>(value);
            break;
        case Kind::Alignment:
            descriptor_.alignments = {std::get<TextAlignment>(value)};
            break;
        case Kind::TextColor:
            descriptor_.textColors = {std::get<Color>(value)};
            break;
        case Kind::List:
            descriptor_.lists.clear();
            if (const auto *list = std::get_if<TextListStyle>(&value)) {
                descriptor_.lists = {*list};
            }
            break;
        case Kind::DecreaseIndentation:
        case Kind::IncreaseIndentation:
            break;
    }
    showFormatting();
    if (change.kind == Kind::Style) {
        scrollToStyle(true);
    }
    if (const auto receiver = delegate_.lock()) {
        receiver->textFormattingViewControllerDidChange(*this, change);
    }
}

std::shared_ptr<Button>
TextFormattingViewController::makeButton(std::string symbol, std::function<void()> action) {
    auto button = std::make_shared<Button>(ButtonType::System);
    ButtonConfiguration configuration;
    if (!symbol.empty()) {
        configuration.image =
            Image::systemNamed(symbol, ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium));
    }
    configuration.contentInsets = {0, 0, 0, 0};
    configuration.cornerRadius = 0;
    button->setConfiguration(std::move(configuration));
    paint(*button, false);
    if (action) {
        button->setAction([action = std::move(action)](const auto &) { action(); });
    }
    return button;
}

std::shared_ptr<Button> TextFormattingViewController::makeToggle(
    std::string symbol, std::function<bool()> isOn, std::function<void()> action
) {
    auto button = makeButton(std::move(symbol), std::move(action));
    updates_.push_back([button = std::weak_ptr(button), isOn = std::move(isOn)] {
        const auto self = button.lock();
        if (self && self->isSelected() != isOn()) {
            self->setSelected(isOn());
            paint(*self, isOn());
        }
    });
    return button;
}

TextFormattingViewController::Group TextFormattingViewController::makeStyles() {
    styles_ = std::make_shared<ScrollView>();
    styles_->setShowsHorizontalScrollIndicator(false);
    for (const auto &style : configuration_.styles) {
        const auto button = makeToggle(
            {},
            [this, key = style.key] { return descriptor_.styleKey == key; },
            [this, key = style.key] { change({Kind::Style, key}); }
        );
        auto configuration = *button->configuration();
        configuration.title = style.title;
        configuration.titleFont = style.attributes.font;
        configuration.contentInsets = {0, stylePadding, 0, stylePadding};
        configuration.cornerRadius = ButtonConfiguration::capsule;
        configuration.backgroundColor.reset();
        button->setConfiguration(std::move(configuration));
        updates_.push_back([button = std::weak_ptr(button)] {
            const auto self = button.lock();
            if (self && !self->isSelected()) {
                auto configuration = *self->configuration();
                configuration.backgroundColor.reset();
                self->setConfiguration(std::move(configuration));
            }
        });
        styles_->addSubview(button);
        styleButtons_.push_back(button);
    }
    return {styles_};
}

size_t TextFormattingViewController::addButtons(
    Component component, std::vector<std::shared_ptr<Button>> &buttons
) {
    size_t columns = 1;
    const auto flag = [&](std::string symbol, Kind kind, std::function<bool()> isOn) {
        buttons.push_back(makeToggle(std::move(symbol), isOn, [this, kind, isOn] {
            change({kind, !isOn()});
        }));
    };
    const auto step = [&](std::string symbol, Kind kind) {
        buttons.push_back(makeButton(std::move(symbol), [this, kind] { change({kind}); }));
    };
    // A letter of the size it leads to.
    const auto letter = [&](double size, Kind kind) {
        step({}, kind);
        auto configuration = *buttons.back()->configuration();
        configuration.title = "A";
        configuration.titleFont = Font::systemFont(size, FontWeight::Medium);
        buttons.back()->setConfiguration(std::move(configuration));
    };
    const auto alignment = [&](std::string symbol, TextAlignment value) {
        buttons.push_back(makeToggle(
            std::move(symbol),
            [this, value] { return onlyOne(descriptor_.alignments) == value; },
            [this, value] { change({Kind::Alignment, value}); }
        ));
    };
    const auto list = [&](std::string symbol, TextListStyle value) {
        const auto isOn = [this, value] { return onlyOne(descriptor_.lists) == value; };
        buttons.push_back(makeToggle(std::move(symbol), isOn, [this, value, isOn] {
            change(isOn() ? TextFormattingChange{Kind::List} : TextFormattingChange{Kind::List, value});
        }));
    };
    // A menu whose choices are made again when the formatting changes, with the one in use marked.
    const auto menu = [&](std::string symbol, auto makeActions) {
        const auto button = makeButton(std::move(symbol), {});
        button->setShowsMenuAsPrimaryAction(true);
        updates_.push_back([button = std::weak_ptr(button), makeActions] {
            if (const auto self = button.lock()) {
                self->setMenu(Menu::create(makeActions()));
            }
        });
        buttons.push_back(button);
        return button;
    };
    const auto choice = [](std::string title, bool isOn, std::function<void()> choose) {
        auto action = Action::create(std::move(title), [choose = std::move(choose)](Action &) { choose(); });
        action->setState(isOn ? MenuElementState::On : MenuElementState::Off);
        return action;
    };
    switch (component) {
        case Component::FormattingStyles:
            break;
        case Component::FontAttributes:
            flag("bold", Kind::Bold, [this] { return bold_; });
            flag("italic", Kind::Italic, [this] { return italic_; });
            flag("underline", Kind::Underline, [this] { return descriptor_.underline; });
            flag("strikethrough", Kind::Strikethrough, [this] { return descriptor_.strikethrough; });
            break;
        case Component::FontPicker: {
            const auto button = makeButton({}, {});
            button->setAction([this](const std::shared_ptr<Control> &sender) { openFontPicker(sender); });
            updates_.push_back([this, button = std::weak_ptr(button)] {
                if (const auto self = button.lock()) {
                    auto configuration = *self->configuration();
                    const auto font = onlyOne(descriptor_.fonts);
                    const auto family = font ? font->familyName() : "Font";
                    configuration.title = family == Font().familyName() ? "System" : family;
                    configuration.titleFont = font ? font->withSize(Font::labelFontSize) : Font();
                    configuration.contentInsets = {0, stylePadding, 0, stylePadding};
                    self->setConfiguration(std::move(configuration));
                }
            });
            buttons.push_back(button);
            columns = 4;
            break;
        }
        case Component::FontPointSize: {
            const auto button = menu({}, [this, choice] {
                const auto font = onlyOne(descriptor_.fonts);
                std::vector<std::shared_ptr<MenuElement>> actions;
                for (const double size : fontSizes) {
                    actions.push_back(choice(text(size), font && font->pointSize() == size, [this, size] {
                        change({Kind::FontSize, size});
                    }));
                }
                return actions;
            });
            updates_.push_back([this, button = std::weak_ptr(button)] {
                if (const auto self = button.lock()) {
                    auto configuration = *self->configuration();
                    const auto font = onlyOne(descriptor_.fonts);
                    configuration.title = font ? text(std::round(font->pointSize() * 10) / 10) : "–";
                    self->setConfiguration(std::move(configuration));
                }
            });
            break;
        }
        case Component::FontSize:
            letter(15, Kind::DecreaseFontSize);
            letter(22, Kind::IncreaseFontSize);
            break;
        case Component::Highlight:
            buttons.push_back(makeToggle(
                "highlighter",
                [this] { return !descriptor_.highlights.empty(); },
                [this] {
                    change(
                        descriptor_.highlights.empty() ? TextFormattingChange{Kind::Highlight, highlight_}
                                                       : TextFormattingChange{Kind::Highlight}
                    );
                }
            ));
            break;
        case Component::HighlightPicker: {
            const auto button = menu("circle.fill", [this, choice] {
                const auto current = onlyOne(descriptor_.highlights);
                std::vector<std::shared_ptr<MenuElement>> actions;
                for (const auto &[highlight, title, color] : highlights) {
                    auto action = choice(title, current == highlight, [this, highlight = highlight] {
                        change({Kind::Highlight, highlight});
                    });
                    if (const auto dot = Image::systemNamed("circle.fill")) {
                        action->setImage(dot->withTintColor(color()));
                    }
                    actions.push_back(action);
                }
                return actions;
            });
            updates_.push_back([this, button = std::weak_ptr(button)] {
                if (const auto self = button.lock()) {
                    auto configuration = *self->configuration();
                    configuration.foregroundColor =
                        std::ranges::find(highlights, highlight_, &HighlightName::highlight)->color();
                    self->setConfiguration(std::move(configuration));
                }
            });
            break;
        }
        case Component::LineHeight:
            menu("arrow.up.and.down.text.horizontal", [this, choice] {
                const double natural =
                    (descriptor_.fonts.empty() ? Font() : descriptor_.fonts.front()).lineHeight();
                const double current = descriptor_.lineHeight.value_or(natural);
                std::vector<std::shared_ptr<MenuElement>> actions;
                for (const double multiple : lineHeights) {
                    const double height = natural * multiple;
                    actions.push_back(
                        choice(text(multiple), std::abs(height - current) < 0.01, [this, height] {
                            change({Kind::LineHeight, height});
                        })
                    );
                }
                return actions;
            });
            break;
        case Component::ListStyles:
            list("list.bullet", TextListStyle::Disc);
            list("list.dash", TextListStyle::Hyphen);
            list("list.number", TextListStyle::Decimal);
            break;
        case Component::TextAlignment:
        case Component::TextAlignmentAndJustification:
            alignment("text.alignleft", TextAlignment::Left);
            alignment("text.aligncenter", TextAlignment::Center);
            alignment("text.alignright", TextAlignment::Right);
            if (component == Component::TextAlignmentAndJustification) {
                alignment("text.justify", TextAlignment::Justified);
            }
            break;
        case Component::TextColor: {
            const auto button = makeButton("circle.fill", {});
            button->setAction([this](const std::shared_ptr<Control> &sender) { openColorPicker(sender); });
            updates_.push_back([this, button = std::weak_ptr(button)] {
                if (const auto self = button.lock()) {
                    auto configuration = *self->configuration();
                    configuration.foregroundColor =
                        onlyOne(descriptor_.textColors).value_or(Color::label());
                    self->setConfiguration(std::move(configuration));
                }
            });
            buttons.push_back(button);
            break;
        }
        case Component::TextIndentation:
            step("decrease.indent", Kind::DecreaseIndentation);
            step("increase.indent", Kind::IncreaseIndentation);
            break;
    }
    return std::max(columns, buttons.size());
}

void TextFormattingViewController::viewDidLoad() {
    ViewController::viewDidLoad();
    scroll_ = std::make_shared<ScrollView>();
    view()->addSubview(scroll_);
    auto title = std::make_shared<Label>();
    title->setText(this->title());
    title->setFont(Font::systemFont(20, FontWeight::Medium));
    title_ = title;
    scroll_->addSubview(title_);
    auto close = std::make_shared<Button>(ButtonType::System);
    ButtonConfiguration cross;
    cross.style = ButtonConfiguration::Style::Gray;
    cross.image =
        Image::systemNamed("xmark", ImageSymbolConfiguration::withPointSize(17, ImageSymbolWeight::Medium));
    cross.foregroundColor = Color::label();
    cross.contentInsets = {0, 0, 0, 0};
    cross.cornerRadius = ButtonConfiguration::capsule;
    close->setConfiguration(std::move(cross));
    close->setAction([this](const auto &) { dismiss(); });
    close_ = close;
    scroll_->addSubview(close_);
    for (const auto &components : configuration_.groups) {
        auto &row = rows_.emplace_back();
        for (size_t index = 0; index < components.size(); ++index) {
            if (components[index] == Component::FormattingStyles) {
                row.push_back(makeStyles());
            } else {
                std::vector<std::shared_ptr<Button>> buttons;
                size_t columns = addButtons(components[index], buttons);
                // The highlight and its color share a capsule.
                if (components[index] == Component::Highlight && index + 1 < components.size() &&
                    components[index + 1] == Component::HighlightPicker) {
                    columns = addButtons(components[++index], buttons);
                }
                const auto group = ControlGroup::create(std::move(buttons));
                group->setSpacing(1);
                row.push_back({group, columns});
            }
            scroll_->addSubview(row.back().view);
        }
    }
    showFormatting();
}

void TextFormattingViewController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    const bool reversed =
        view()->effectiveUserInterfaceLayoutDirection() == UserInterfaceLayoutDirection::RightToLeft;
    scroll_->setFrame({0, 0, size.width, size.height});
    const double width = size.width - margin * 2;
    const auto place = [&](View &shown, double x, double y, double extent, double height) {
        shown.setFrame({reversed ? size.width - x - extent : x, y, extent, height});
    };
    const double top = headerHeight - closeSide;
    place(*title_, margin, top, width - closeSide, closeSide);
    place(*close_, margin + width - closeSide, top, closeSide, closeSide);
    double y = headerHeight + headerGap;
    for (const auto &row : rows_) {
        size_t columns = 0;
        for (const auto &group : row) {
            columns += group.columns;
        }
        // The columns of a row are as wide in every group, with the gaps between them taken from their ends.
        const double column = (width + gap) / static_cast<double>(std::max<size_t>(1, columns));
        double x = margin;
        for (const auto &group : row) {
            const double extent = column * static_cast<double>(group.columns);
            if (group.view == styles_) {
                styles_->setFrame({0, y, size.width, rowHeight});
            } else {
                place(*group.view, x, y, extent - gap, rowHeight);
            }
            x += extent;
        }
        y += rowHeight + gap;
    }
    scroll_->setContentSize({size.width, y - gap + margin});
    if (!styles_) {
        return;
    }
    double x = margin;
    std::vector<double> widths;
    for (const auto &button : styleButtons_) {
        widths.push_back(button->sizeThatFits({0, rowHeight}).width);
        x += widths.back();
    }
    const double content = std::max(x + margin, size.width);
    x = margin;
    for (size_t index = 0; index < widths.size(); ++index) {
        styleButtons_[index]->setFrame(
            {reversed ? content - x - widths[index] : x, 0, widths[index], rowHeight}
        );
        x += widths[index];
    }
    styles_->setContentSize({content, rowHeight});
    if (!std::exchange(showedStyle_, true)) {
        scrollToStyle(false);
    }
}

void TextFormattingViewController::scrollToStyle(bool animated) {
    const auto chosen = std::ranges::find_if(styleButtons_, &Button::isSelected);
    if (chosen != styleButtons_.end()) {
        const auto center = (*chosen)->center();
        const auto size = (*chosen)->bounds().size;
        styles_->scrollRectToVisible(
            {center.x - size.width / 2 - margin, 0, size.width + margin * 2, rowHeight}, animated
        );
    }
}

void TextFormattingViewController::openFontPicker(const std::shared_ptr<View> &source) {
    const auto receiver = delegate_.lock();
    if (receiver && !receiver->textFormattingViewControllerShouldPresentFontPicker(*this)) {
        return;
    }
    const auto picker = std::make_shared<FontPickerViewController>(configuration_.fontPicker);
    picker->setSelectedFont(onlyOne(descriptor_.fonts));
    picker->setDelegate(receiver_);
    picker->setModalPresentationStyle(PresentationStyle::Popover);
    picker->popoverPresentationController()->setSourceView(source);
    present(picker);
}

void TextFormattingViewController::openColorPicker(const std::shared_ptr<View> &source) {
    const auto receiver = delegate_.lock();
    if (receiver && !receiver->textFormattingViewControllerShouldPresentColorPicker(*this)) {
        return;
    }
    const auto picker = std::make_shared<ColorPickerViewController>();
    if (const auto color = onlyOne(descriptor_.textColors)) {
        picker->setSelectedColor(*color);
    }
    picker->setDelegate(receiver_);
    picker->setModalPresentationStyle(PresentationStyle::Popover);
    picker->popoverPresentationController()->setSourceView(source);
    present(picker);
}

void TextFormattingViewController::viewDidDisappear(bool animated) {
    ViewController::viewDidDisappear(animated);
    if (const auto receiver = delegate_.lock(); receiver && isBeingDismissed()) {
        receiver->textFormattingViewControllerDidFinish(*this);
    }
}
} // namespace uiui
