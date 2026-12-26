//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/TextFormatting/TextFormattingDemo.h"
#include "UiUi/Application/Window.h"
#include "UiUi/Controllers/Presentation/SheetPresentationController.h"
#include "UiUi/Controllers/Presentation/PopoverPresentationController.h"
#include "UiUi/Controllers/TextFormattingViewController/TextFormattingViewController.h"
#include "UiUi/Views/Button/Button.h"
#include "UiUi/Views/Label/Label.h"
#include <algorithm>

using namespace uiui;

namespace {
using Component = TextFormattingComponent;
using Kind = TextFormattingChange::Kind;

constexpr double indentation = 24;

Color colorOf(TextHighlight highlight) {
    const Color color = highlight == TextHighlight::Purple   ? Color::systemPurple()
                        : highlight == TextHighlight::Pink   ? Color::systemPink()
                        : highlight == TextHighlight::Orange ? Color::systemOrange()
                        : highlight == TextHighlight::Mint   ? Color::systemMint()
                        : highlight == TextHighlight::Blue   ? Color::systemBlue()
                                                             : Color::systemYellow();
    return color.withAlphaComponent(0.35);
}

// Two paragraphs that take every change of the panel.
class Document final : public View, public TextFormattingViewControllerDelegate {
    public:
    static std::shared_ptr<Document> create() {
        auto view = std::make_shared<Document>();
        view->text_ = std::make_shared<Label>();
        view->text_->setNumberOfLines(0);
        view->addSubview(view->text_);
        view->formatting_.fonts = {Font()};
        view->formatting_.alignments = {TextAlignment::Left};
        view->formatting_.styleKey = "body";
        view->show();
        return view;
    }

    static std::vector<TextFormattingStyle> styles() {
        return {
            {"title", "Title", {.font = Font::boldSystemFont(28)}},
            {"heading", "Heading", {.font = Font::systemFont(22, FontWeight::Semibold)}},
            {"subheading", "Subheading", {.font = Font::systemFont(17, FontWeight::Semibold)}},
            {"body", "Body", {.font = Font()}},
        };
    }

    // From the source in a popover, or in a sheet without one.
    void format(TextFormattingConfiguration configuration, const std::shared_ptr<View> &source) {
        const auto panel = std::make_shared<TextFormattingViewController>(std::move(configuration));
        panel->setDelegate(std::static_pointer_cast<Document>(View::shared_from_this()));
        panel->setFormattingDescriptor(formatting_);
        if (source) {
            panel->setModalPresentationStyle(PresentationStyle::Popover);
            panel->popoverPresentationController()->setSourceView(source);
        } else {
            const auto sheet = panel->sheetPresentationController();
            using Sheet = SheetPresentationController;
            sheet->setDetents(
                {Sheet::Detent::custom(
                    "panel",
                    [height = panel->preferredContentSize().height](const Sheet::DetentResolutionContext &) {
                        return height;
                    }
                )}
            );
            sheet->setLargestUndimmedDetentIdentifier("panel");
        }
        window()->rootViewController()->present(panel, true);
    }

    void textFormattingViewControllerDidChange(
        TextFormattingViewController &panel, const TextFormattingChange &change
    ) override {
        formatting_ = panel.formattingDescriptor();
        auto &font = formatting_.fonts.front();
        switch (change.kind) {
            case Kind::Bold:
                font = font.withWeight(
                    std::get<bool>(change.value) ? FontWeight::Bold : FontWeight::Regular
                );
                break;
            case Kind::Italic:
                font = std::get<bool>(change.value)
                           ? font.withItalic()
                           : Font::systemFont(font.pointSize(), font.weight());
                break;
            case Kind::Style:
                for (const auto &style : panel.configuration().styles) {
                    if (style.key == formatting_.styleKey) {
                        font = *style.attributes.font;
                    }
                }
                formatting_.lineHeight.reset();
                break;
            case Kind::DecreaseIndentation:
                level_ = std::max(0, level_ - 1);
                break;
            case Kind::IncreaseIndentation:
                ++level_;
                break;
            default:
                break;
        }
        panel.setFormattingDescriptor(formatting_);
        show();
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        text_->setFrame({16, 12, size.width - 32, size.height - 24});
    }

    private:
    void show() {
        ParagraphStyle paragraph;
        paragraph.alignment = formatting_.alignments.front();
        paragraph.firstLineHeadIndent = level_ * indentation;
        paragraph.headIndent = paragraph.firstLineHeadIndent + (formatting_.lists.empty() ? 0 : indentation);
        paragraph.paragraphSpacing = 8;
        paragraph.minimumLineHeight = formatting_.lineHeight.value_or(0);
        TextAttributes attributes{
            .font = formatting_.fonts.front(),
            .paragraphStyle = paragraph,
            .underline = formatting_.underline,
            .strikethrough = formatting_.strikethrough,
        };
        if (!formatting_.textColors.empty()) {
            attributes.foregroundColor = formatting_.textColors.front();
        }
        if (!formatting_.highlights.empty()) {
            attributes.backgroundColor = colorOf(formatting_.highlights.front());
        }
        AttributedString string;
        int number = 0;
        for (const char *text :
             {"The quick brown fox jumps over the lazy dog.", "The dog does not mind the fox at all."}) {
            if (++number > 1) {
                string.append("\n", attributes);
            }
            if (!formatting_.lists.empty()) {
                const auto list = formatting_.lists.front();
                auto mark = attributes;
                mark.backgroundColor.reset();
                mark.underline = mark.strikethrough = false;
                string.append(
                    list == TextListStyle::Disc     ? "•  "
                    : list == TextListStyle::Hyphen ? "–  "
                                                    : std::to_string(number) + ". ",
                    mark
                );
            }
            string.append(text, attributes);
        }
        text_->setAttributedText(std::move(string));
    }

    std::shared_ptr<Label> text_;
    TextFormattingDescriptor formatting_;
    int level_ = 0;
};
} // namespace

std::vector<GallerySection> textFormattingDemoSections() {
    const auto document = Document::create();
    const auto weak = std::weak_ptr(document);
    const TextFormattingConfiguration notes{
        .groups =
            {{Component::FormattingStyles},
             {Component::FontAttributes, Component::Highlight, Component::HighlightPicker},
             {Component::ListStyles, Component::TextIndentation, Component::TextColor}},
        .styles = Document::styles(),
    };
    const TextFormattingConfiguration all{
        .groups =
            {{Component::FormattingStyles},
             {Component::FontPicker, Component::FontPointSize, Component::FontSize},
             {Component::FontAttributes, Component::Highlight, Component::HighlightPicker},
             {Component::TextAlignmentAndJustification, Component::LineHeight, Component::TextColor},
             {Component::ListStyles, Component::TextIndentation}},
        .styles = Document::styles(),
    };
    const auto sheet = [weak](std::string title, TextFormattingConfiguration configuration) {
        return GalleryRow::action(std::move(title), [weak, configuration] {
            if (const auto self = weak.lock()) {
                self->format(configuration, nullptr);
            }
        });
    };
    auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Format…");
    button->setAction([weak, all](const std::shared_ptr<Control> &sender) {
        if (const auto self = weak.lock()) {
            self->format(all, sender);
        }
    });
    return {
        {"Text", {GalleryRow::card(document, 180)}, ""},
        {"Panel",
         {sheet("As Apple Sets It", {}),
          sheet("As in Notes", notes),
          sheet("Everything", all),
          GalleryRow::value("In a Popover", button)},
         "The panel tells what to change and the app applies it to its text. It does not dim what is behind, "
         "so that the change is seen."}
    };
}
