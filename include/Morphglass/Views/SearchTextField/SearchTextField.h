//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/TextField/TextField.h"
#include <any>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
namespace detail::widget {
class Gallery;
}

// Part of a search that is not text, shown as a capsule before it.
struct SearchToken {
    std::shared_ptr<const Image> icon;
    std::string text;
    // What the token stands for in the app.
    std::any representedObject;
};

class VisualEffectView;

// A capsule of glass with a magnifying glass and tokens before its text. Deleting at the start of the text
// selects the last token, and deleting again removes it. The app reads the tokens after EditingChanged.
class SearchTextField : public TextField {
    public:
    SearchTextField();

    ~SearchTextField() override;

    const std::vector<SearchToken> &tokens() const {
        return tokens_;
    }

    void setTokens(std::vector<SearchToken> tokens);

    void insertToken(SearchToken token, size_t index);

    void removeToken(size_t index);

    const std::optional<size_t> &selectedToken() const {
        return selected_;
    }

    void setSelectedToken(std::optional<size_t> index);

    void setTokenBackgroundColor(std::optional<Color> color);

    // Of the magnifying glass and the room after it, for a field with text of another size.
    void setSymbolPointSize(double size);

    bool handleKeyEvent(const KeyEvent &event) override;

    void insertText(std::string_view text) override;

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    std::optional<FocusEffect> focusEffect() const override;

    // As a button it takes no text gestures: its bar opens it.
    bool pointInside(lightmorph::Point point) const override {
        return !collapsed_ && TextField::pointInside(point);
    }

    protected:
    AccessibilityTraits accessibilityRole() const override {
        return AccessibilityTraits::SearchField;
    }

    void firstResponderStatusDidChange(bool isFirstResponder) override;

    void traitCollectionDidChange(const TraitCollection &previous) override;

    void layoutSubviews() override;

    bool drawsBorder() const override;

    bool hidesPlaceholder() const override {
        return !tokens_.empty() || collapsed_;
    }

    private:
    friend class SearchBar;
    friend class NavigationController;
    friend class detail::widget::Gallery;
    class LeadingView;

    // Those of a search bar's field, whose glass is the bar's.
    void joinBar();

    // Of its text and its magnifying glass in a bar, whose height it goes with.
    void setBarPointSize(double size);

    // In a floating bar the text begins farther from the glass's lens.
    void setFloating(bool floating);

    // As a button of this side, only with its magnifying glass.
    void setCollapsed(std::optional<double> side);

    // Whether its border is the glass.
    bool hasGlass() const;

    void tokensDidChange();

    std::shared_ptr<LeadingView> leading_;
    std::shared_ptr<VisualEffectView> glass_;
    std::vector<SearchToken> tokens_;
    std::optional<size_t> selected_;
    std::optional<Color> tokenColor_;
    std::optional<double> collapsed_;
    bool inBar_ = false;
    bool television_ = false;
};
} // namespace morphglass
