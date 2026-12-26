//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Views/Picker/Picker.h"
#include "Source/Animation/ViewAnimation/Internal/ViewAnimationState.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/PickerView/PickerView.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include <algorithm>

namespace morphglass {
class Picker::Wheel final : public PickerViewDataSource, public PickerViewDelegate {
    public:
    explicit Wheel(Picker &owner) : owner_(owner) {}

    int numberOfComponents(PickerView &) override {
        return 1;
    }

    int numberOfRowsInComponent(PickerView &, int) override {
        return static_cast<int>(owner_.options_.size());
    }

    std::string titleForRow(PickerView &, int row, int) override {
        return owner_.options_[static_cast<size_t>(row)].title;
    }

    void didSelectRow(PickerView &, int row, int) override {
        owner_.choose(static_cast<size_t>(row));
    }

    private:
    Picker &owner_;
};

std::shared_ptr<Picker> Picker::create(std::vector<PickerOption> options, PickerStyle style) {
    auto picker = std::make_shared<Picker>();
    picker->options_ = std::move(options);
    picker->style_ = style;
    if (!picker->options_.empty()) {
        picker->selected_ = 0;
    }
    picker->rebuild();
    return picker;
}

Picker::~Picker() = default;

void Picker::setOptions(std::vector<PickerOption> options) {
    options_ = std::move(options);
    if (selected_ && *selected_ >= options_.size()) {
        selected_ = options_.empty() ? std::nullopt : std::optional(options_.size() - 1);
    }
    rebuild();
}

void Picker::setPickerStyle(PickerStyle style) {
    if (style != style_) {
        style_ = style;
        rebuild();
    }
}

void Picker::rebuild() {
    if (content_) {
        content_->removeFromSuperview();
    }
    const auto weak = std::weak_ptr(std::static_pointer_cast<Picker>(shared_from_this()));
    switch (style_) {
        case PickerStyle::Menu:
        case PickerStyle::Palette: {
            auto button = std::make_shared<Button>(ButtonType::System);
            button->setShowsMenuAsPrimaryAction(true);
            button->setPreferredMenuElementOrder(MenuElementOrder::Fixed);
            content_ = button;
            updateMenu();
            break;
        }
        case PickerStyle::Segmented: {
            auto control = std::make_shared<SegmentedControl>();
            std::vector<Segment> segments;
            for (const auto &option : options_) {
                segments.push_back({option.title, option.image});
            }
            control->setSegments(std::move(segments));
            control->setSelectedSegmentIndex(selected_);
            control->addAction(
                [weak](const std::shared_ptr<Control> &sender) {
                    const auto index =
                        std::static_pointer_cast<SegmentedControl>(sender)->selectedSegmentIndex();
                    if (const auto picker = weak.lock(); picker && index) {
                        picker->choose(*index);
                    }
                },
                ControlEvent::ValueChanged
            );
            content_ = control;
            break;
        }
        case PickerStyle::Wheel: {
            wheel_ = std::make_shared<Wheel>(*this);
            auto view = std::make_shared<PickerView>();
            view->setDataSource(wheel_);
            view->setDelegate(wheel_);
            if (!options_.empty()) {
                selected_ = selected_.value_or(0);
                view->selectRow(static_cast<int>(*selected_), 0);
            }
            content_ = view;
            break;
        }
    }
    addSubview(content_);
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}

void Picker::updateMenu() {
    const auto weak = std::weak_ptr(std::static_pointer_cast<Picker>(shared_from_this()));
    std::vector<std::shared_ptr<MenuElement>> elements;
    for (size_t index = 0; index < options_.size(); ++index) {
        auto action = morphglass::Action::create(
            options_[index].title, options_[index].image, {}, [weak, index](morphglass::Action &) {
                if (const auto picker = weak.lock()) {
                    picker->choose(index);
                }
            }
        );
        action->setState(index == selected_ ? MenuElementState::On : MenuElementState::Off);
        elements.push_back(std::move(action));
    }
    const auto button = std::static_pointer_cast<Button>(content_);
    ButtonConfiguration configuration;
    if (selected_) {
        const auto &option = options_[*selected_];
        if (style_ == PickerStyle::Palette && option.image) {
            configuration.image = option.image;
        } else {
            configuration.title = option.title;
        }
    }
    if (!configuration.image) {
        if (const auto chevrons = Image::systemNamed("chevron.up.chevron.down")) {
            configuration.image = chevrons->withConfiguration(
                ImageSymbolConfiguration::withPointSize(
                    13, ImageSymbolWeight::Medium, ImageSymbolScale::Medium
                )
            );
        }
        configuration.imagePlacement = ButtonImagePlacement::Trailing;
        configuration.imagePadding = 5;
    }
    configuration.contentInsets = {4, 0, 4, 0};
    button->setConfiguration(std::move(configuration));
    const bool palette = style_ == PickerStyle::Palette;
    auto options = MenuOptions::SingleSelection;
    if (palette) {
        options = options | MenuOptions::DisplayAsPalette | MenuOptions::DisplayInline;
    }
    auto menu = Menu::create({}, nullptr, {}, options, std::move(elements));
    // A palette is a line within a menu.
    button->setMenu(palette ? Menu::create({std::move(menu)}) : std::move(menu));
}

void Picker::choose(size_t index) {
    if (selected_ == index) {
        return;
    }
    const auto lifetime = shared_from_this();
    setSelectedIndex(index, true);
    sendActionsForEvents(ControlEvent::ValueChanged, nullptr);
}

void Picker::setSelectedIndex(std::optional<size_t> index, bool animated) {
    if (index && *index >= options_.size()) {
        index.reset();
    }
    if (style_ == PickerStyle::Wheel && !index) {
        return;
    }
    selected_ = index;
    switch (style_) {
        case PickerStyle::Menu:
        case PickerStyle::Palette:
            updateMenu();
            invalidateIntrinsicContentSize();
            setNeedsLayout();
            break;
        case PickerStyle::Segmented:
            if (const auto control = std::static_pointer_cast<SegmentedControl>(content_);
                control->selectedSegmentIndex() != index) {
                control->setSelectedSegmentIndex(index, animated);
            }
            break;
        case PickerStyle::Wheel:
            if (const auto view = std::static_pointer_cast<PickerView>(content_);
                view->selectedRowInComponent(0) != static_cast<int>(*index)) {
                view->selectRow(static_cast<int>(*index), 0, animated);
            }
            break;
    }
}

lightmorph::Size Picker::sizeThatFits(lightmorph::Size size) const {
    return content_ ? content_->sizeThatFits(size) : lightmorph::Size{};
}

void Picker::layoutSubviews() {
    Control::layoutSubviews();
    if (content_) {
        // The view lays itself out during its own animations, so it goes by where they end.
        const auto size = detail::ViewAnimationState::finalBounds(*this).size;
        content_->setFrame({0, 0, size.width, size.height});
    }
}

void Picker::subviewIntrinsicContentSizeDidChange(View &) {
    invalidateIntrinsicContentSize();
    setNeedsLayout();
}
} // namespace morphglass
