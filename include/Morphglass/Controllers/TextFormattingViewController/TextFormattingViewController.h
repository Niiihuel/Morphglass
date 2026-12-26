//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Colors/Color.h"
#include "Morphglass/Controllers/FontPickerViewController/FontPickerViewController.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Text/AttributedString/AttributedString.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace morphglass {
class Button;
class ScrollView;
class TextFormattingViewController;

enum class TextHighlight { Default, Purple, Pink, Orange, Mint, Blue };

enum class TextListStyle { Disc, Hyphen, Decimal };

// What the panel offers to change, each in a capsule of its own.
enum class TextFormattingComponent {
    // The styles of the configuration, in a row that scrolls.
    FormattingStyles,
    // Bold, italic, underline and strikethrough.
    FontAttributes,
    // The name of the font, which opens a FontPickerViewController.
    FontPicker,
    // The size, in a menu.
    FontPointSize,
    // Smaller and larger.
    FontSize,
    // On or off, in the last color chosen.
    Highlight,
    // The colors of a highlight, in a menu.
    HighlightPicker,
    LineHeight,
    ListStyles,
    TextAlignment,
    TextAlignmentAndJustification,
    // Opens a ColorPickerViewController.
    TextColor,
    TextIndentation,
};

// A style to choose by its name, which is written in its attributes.
struct TextFormattingStyle {
    std::string key;
    std::string title;
    TextAttributes attributes = {};
};

struct TextFormattingConfiguration {
    // Each begins a row, and goes on in others when it is wider than the panel.
    std::vector<std::vector<TextFormattingComponent>> groups = {
        {TextFormattingComponent::FontAttributes,
         TextFormattingComponent::TextColor,
         TextFormattingComponent::FontPicker,
         TextFormattingComponent::FontSize,
         TextFormattingComponent::Highlight,
         TextFormattingComponent::TextAlignment,
         TextFormattingComponent::ListStyles},
    };
    std::vector<TextFormattingStyle> styles = {};
    FontPickerConfiguration fontPicker = {};
};

// The formatting of the selected text. What has several values shows none.
struct TextFormattingDescriptor {
    std::vector<Font> fonts = {};
    std::vector<Color> textColors = {};
    // In points; nothing for the font's own.
    std::optional<double> lineHeight = {};
    bool underline = false;
    bool strikethrough = false;
    std::vector<TextAlignment> alignments = {};
    std::vector<TextListStyle> lists = {};
    std::optional<std::string> styleKey = {};
    std::vector<TextHighlight> highlights = {};
};

// One change that was asked for, with its new value.
struct TextFormattingChange {
    enum class Kind {
        Bold,          // bool
        Italic,        // bool
        Underline,     // bool
        Strikethrough, // bool
        DecreaseFontSize,
        IncreaseFontSize,
        FontSize,  // double
        Font,      // Font
        Style,     // std::string, its key
        Highlight, // TextHighlight, or nothing to remove it
        DecreaseIndentation,
        IncreaseIndentation,
        LineHeight, // double
        Alignment,  // TextAlignment
        TextColor,  // Color
        List,       // TextListStyle, or nothing to remove it
    };

    Kind kind;
    std::variant<
        std::monostate,
        bool,
        double,
        morphglass::Font,
        Color,
        std::string,
        TextHighlight,
        TextAlignment,
        TextListStyle>
        value = {};
};

class TextFormattingViewControllerDelegate {
    public:
    virtual ~TextFormattingViewControllerDelegate() = default;

    // The panel already shows the change; the app applies it to its text.
    virtual void textFormattingViewControllerDidChange(
        TextFormattingViewController &, [[maybe_unused]] const TextFormattingChange &change
    ) {}

    // Whether the panel opens its own font picker. False to show another.
    virtual bool textFormattingViewControllerShouldPresentFontPicker(TextFormattingViewController &) {
        return true;
    }

    virtual bool textFormattingViewControllerShouldPresentColorPicker(TextFormattingViewController &) {
        return true;
    }

    virtual void textFormattingViewControllerDidFinish(TextFormattingViewController &) {}
};

// A panel with the formatting of the selected text. It shows the formatting it is given and tells its
// delegate what to change. Present it as a popover or as a sheet, which is as tall as the panel and has its
// title and a button to close it.
class TextFormattingViewController : public ViewController {
    public:
    explicit TextFormattingViewController(TextFormattingConfiguration configuration = {});

    ~TextFormattingViewController() override;

    const TextFormattingConfiguration &configuration() const {
        return configuration_;
    }

    std::shared_ptr<TextFormattingViewControllerDelegate> delegate() const {
        return delegate_.lock();
    }

    void setDelegate(const std::shared_ptr<TextFormattingViewControllerDelegate> &delegate) {
        delegate_ = delegate;
    }

    const TextFormattingDescriptor &formattingDescriptor() const {
        return descriptor_;
    }

    // Call it when the selection changes.
    void setFormattingDescriptor(TextFormattingDescriptor descriptor);

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    void viewDidDisappear(bool animated) override;

    void prepareSheet(SheetPresentationController &sheet) override;

    private:
    class Receiver;

    class Well;

    struct Group {
        std::shared_ptr<View> view;
        // Its width, in buttons.
        size_t columns = 1;
        // The first of its row in any width.
        bool begins = false;
    };

    // The groups of each row of the width, by their first index.
    std::vector<size_t> rows(double width) const;

    // Of what is under the header, with its margins.
    double contentHeight(double width) const;

    void makeGroups();

    Group makeStyles();

    // Adds the buttons of a component to those of its capsule and answers how many columns they take.
    size_t addButtons(TextFormattingComponent component, std::vector<std::shared_ptr<Button>> &buttons);

    void scrollToStyle(bool animated);

    std::shared_ptr<Button> makeButton(std::string symbol, std::function<void()> action);

    // A button that is filled while `isOn`.
    std::shared_ptr<Button>
    makeToggle(std::string symbol, std::function<bool()> isOn, std::function<void()> action);

    void change(TextFormattingChange change);

    void showFormatting();

    void openFontPicker(const std::shared_ptr<View> &source);

    TextFormattingConfiguration configuration_;
    TextFormattingDescriptor descriptor_;
    bool bold_ = false;
    bool italic_ = false;
    TextHighlight highlight_ = TextHighlight::Default;
    std::weak_ptr<TextFormattingViewControllerDelegate> delegate_;
    std::shared_ptr<Receiver> receiver_;
    std::shared_ptr<ScrollView> scroll_;
    std::shared_ptr<View> title_;
    std::shared_ptr<View> close_;
    std::vector<Group> groups_;
    std::shared_ptr<ScrollView> styles_;
    std::vector<std::shared_ptr<Button>> styleButtons_;
    bool showedStyle_ = false;
    // What each button shows of the formatting.
    std::vector<std::function<void()>> updates_;
};
} // namespace morphglass
