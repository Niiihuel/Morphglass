//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Views/SearchBar/Internal/SearchKeyboard.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include <algorithm>
#include <string_view>
#include <utility>

namespace morphglass::detail {
namespace {
constexpr std::string_view letters = "abcdefghijklmnopqrstuvwxyz";
constexpr std::string_view symbols = "1234567890-/:;()$&@.,?!'\"#";
static_assert(letters.size() == symbols.size());

// Measured in tvOS 26, in a row of 1760 points: the keys with a word, then one character every so many.
constexpr double rowWidth = 1760;
constexpr double wordTop = 13;
constexpr lightmorph::Size wordSize{87, 38};
constexpr double firstWord = 24;
constexpr double secondWord = 126;
constexpr double firstCharacter = 245;
constexpr double characterStep = 54.77;
constexpr lightmorph::Size characterSize{54, 64};
constexpr double characterRadius = 14;
constexpr double wordRadius = 8;
constexpr double characterFont = 38;
constexpr double wordFont = 20;
constexpr double symbolSize = 32;
} // namespace

class SearchKeyboard::Key final : public Control {
    public:
    // Without a title it is the one that deletes.
    void install(bool word, bool deletes) {
        word_ = word;
        if (deletes) {
            image_ = std::make_shared<ImageView>(Image::systemNamed(
                "delete.left", ImageSymbolConfiguration::withPointSize(symbolSize, ImageSymbolWeight::Medium)
            ));
            image_->setContentGravity(lightmorph::ContentGravity::Center);
            image_->setUserInteractionEnabled(false);
            addSubview(image_);
        } else {
            label_ = std::make_shared<Label>();
            label_->setTextAlignment(TextAlignment::Center);
            label_->setUserInteractionEnabled(false);
            addSubview(label_);
        }
        if (word) {
            setBackgroundColor(Color::tertiaryLabel());
            setClipsToBounds(true);
        }
        updateColor(false);
    }

    void setTitle(const std::string &title) {
        label_->setText(title);
    }

    void setScale(double scale) {
        if (label_) {
            label_->setFont(
                word_ ? Font::systemFont(wordFont * scale, FontWeight::Bold)
                      : Font::systemFont(characterFont * scale, FontWeight::Medium)
            );
        }
        radius_ = (word_ ? wordRadius : characterRadius) * scale;
        if (word_) {
            layer()->setCornerRadius(radius_);
        }
    }

    std::optional<FocusEffect> focusEffect() const override {
        const auto size = bounds().size;
        return FocusEffect{{0, 0, size.width, size.height}, radius_};
    }

    protected:
    void focusDidChange(bool focused) override {
        Control::focusDidChange(focused);
        updateColor(focused);
    }

    void layoutSubviews() override {
        Control::layoutSubviews();
        const auto size = bounds().size;
        if (const std::shared_ptr<View> content = label_ ? std::shared_ptr<View>(label_) : image_) {
            content->setFrame({0, 0, size.width, size.height});
        }
    }

    private:
    void updateColor(bool focused) {
        const auto color = focused || word_ ? Color::label() : Color::secondaryLabel();
        if (label_) {
            label_->setTextColor(color);
        } else if (image_) {
            image_->setTintColor(color);
        }
    }

    std::shared_ptr<Label> label_;
    std::shared_ptr<ImageView> image_;
    bool word_ = false;
    double radius_ = characterRadius;
};

std::shared_ptr<SearchKeyboard> SearchKeyboard::create(Handler handler) {
    auto keyboard = std::make_shared<SearchKeyboard>();
    keyboard->handler_ = std::move(handler);
    const size_t count = letters.size() + 3;
    for (size_t index = 0; index < count; ++index) {
        auto key = std::make_shared<Key>();
        key->install(index < 2, index + 1 == count);
        key->addAction(
            [weak = std::weak_ptr(keyboard), index](const auto &) {
                if (const auto keyboard = weak.lock()) {
                    keyboard->press(index);
                }
            },
            ControlEvent::TouchUpInside
        );
        keyboard->addSubview(key);
        keyboard->keys_.push_back(std::move(key));
    }
    keyboard->keys_[1]->setAccessibilityLabel(Localization::text("Space"));
    keyboard->keys_.back()->setAccessibilityLabel(Localization::text("Delete"));
    keyboard->showTitles();
    return keyboard;
}

void SearchKeyboard::press(size_t index) {
    if (index == 0) {
        showsSymbols_ = !showsSymbols_;
        showTitles();
    } else if (index == 1) {
        handler_(" ");
    } else if (index + 1 == keys_.size()) {
        handler_({});
    } else {
        handler_(std::string(1, (showsSymbols_ ? symbols : letters)[index - 2]));
    }
}

void SearchKeyboard::showTitles() {
    keys_[0]->setTitle(showsSymbols_ ? "ABC" : "123");
    keys_[1]->setTitle("SPACE");
    const auto characters = showsSymbols_ ? symbols : letters;
    for (size_t index = 0; index < characters.size(); ++index) {
        keys_[index + 2]->setTitle(std::string(1, characters[index]));
    }
}

void SearchKeyboard::layoutSubviews() {
    View::layoutSubviews();
    const auto size = bounds().size;
    // A narrower one has them all as well.
    const double scale = std::min(1.0, size.width / rowWidth);
    if (scale <= 0) {
        return;
    }
    const double top = (size.height - height * scale) / 2;
    for (size_t index = 0; index < keys_.size(); ++index) {
        const bool word = index < 2;
        const auto &extent = word ? wordSize : characterSize;
        const double x = index == 0   ? firstWord
                         : index == 1 ? secondWord
                                      : firstCharacter + static_cast<double>(index - 2) * characterStep;
        const auto &key = keys_[index];
        key->setScale(scale);
        key->setFrame(
            {x * scale, top + (word ? wordTop * scale : 0), extent.width * scale, extent.height * scale}
        );
    }
}
} // namespace morphglass::detail
