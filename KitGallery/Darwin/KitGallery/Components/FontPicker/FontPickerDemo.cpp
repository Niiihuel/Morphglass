//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/FontPicker/FontPickerDemo.h"
#include "Morphglass/Controllers/FontPickerViewController/FontPickerViewController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Application/Window.h"
#include <algorithm>

using namespace morphglass;

namespace {
// The text whose font is chosen, with the name of the font below.
class Specimen final : public View, public FontPickerViewControllerDelegate {
    public:
    static std::shared_ptr<Specimen> create() {
        auto view = std::make_shared<Specimen>();
        view->text_ = std::make_shared<Label>();
        view->text_->setText("The quick brown fox");
        view->text_->setAdjustsFontSizeToFitWidth(true);
        view->name_ = std::make_shared<Label>();
        view->name_->setTextColor(Color::secondaryLabel());
        view->name_->setFont(Font::systemFont(13));
        for (const auto &label : {view->text_, view->name_}) {
            label->setTextAlignment(TextAlignment::Center);
            view->addSubview(label);
        }
        view->show(Font::systemFont(Font::labelFontSize));
        return view;
    }

    void fontPickerViewControllerDidPickFont(FontPickerViewController &picker) override {
        chosen_ = picker.selectedFont();
        show(*chosen_);
        picker.dismiss();
    }

    // From the source in a popover, or in a sheet without one.
    void choose(FontPickerConfiguration configuration, const std::shared_ptr<View> &source) {
        const auto picker = std::make_shared<FontPickerViewController>(std::move(configuration));
        picker->setDelegate(std::static_pointer_cast<Specimen>(View::shared_from_this()));
        picker->setSelectedFont(chosen_);
        if (source) {
            picker->setModalPresentationStyle(PresentationStyle::Popover);
            picker->popoverPresentationController()->setSourceView(source);
        }
        window()->rootViewController()->present(picker, true);
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        text_->setFrame({0, 12, size.width, 60});
        name_->setFrame({0, 80, size.width, 20});
    }

    private:
    void show(const Font &font) {
        text_->setFont(font.withSize(36));
        name_->setText(font.familyName());
    }

    std::shared_ptr<Label> text_;
    std::shared_ptr<Label> name_;
    std::optional<Font> chosen_;
};
} // namespace

std::vector<GallerySection> fontPickerDemoSections() {
    const auto specimen = Specimen::create();
    const auto weak = std::weak_ptr(specimen);
    const auto sheet = [weak](std::string title, FontPickerConfiguration configuration) {
        return GalleryRow::action(std::move(title), [weak, configuration] {
            if (const auto self = weak.lock()) {
                self->choose(configuration, nullptr);
            }
        });
    };
    auto button = std::make_shared<Button>(ButtonType::System);
    button->setTitle("Choose…");
    button->addAction(
        [weak](const std::shared_ptr<Control> &sender) {
            if (const auto self = weak.lock()) {
                self->choose({.includeFaces = true}, sender);
            }
        },
        ControlEvent::TouchUpInside
    );
    return {
        {"Text", {GalleryRow::card(specimen, 112)}, ""},
        {"Picker",
         {sheet("Families", {}),
          sheet("Families and Faces", {.includeFaces = true}),
          sheet("Names in the System Font", {.includeFaces = true, .displayUsingSystemFont = true}),
          sheet(
              "Only Families with a Bold Italic",
              {.filter =
                   [](const std::string &family) {
                       return std::ranges::any_of(Font::faces(family), [](const FontFace &face) {
                           return face.italic && face.weight == FontWeight::Bold;
                       });
                   }}
          ),
          GalleryRow::value("In a Popover", button)},
         "The picker lists the fonts of the platform. A browser only tells which of the well-known ones it "
         "has."}
    };
}
