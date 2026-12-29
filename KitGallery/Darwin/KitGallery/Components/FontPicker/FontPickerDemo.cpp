//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/FontPicker/FontPickerDemo.h"
#include "KitGallery/Darwin/KitGallery/Gallery/Stage/GalleryStage.h"
#include "Morphglass/Controllers/FontPickerViewController/FontPickerViewController.h"
#include "Morphglass/Controllers/Presentation/PopoverPresentationController.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Application/Window.h"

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

    void choose(const std::shared_ptr<View> &source) {
        const auto picker =
            std::make_shared<FontPickerViewController>(FontPickerConfiguration{.includeFaces = true});
        picker->setDelegate(std::static_pointer_cast<Specimen>(View::shared_from_this()));
        picker->setSelectedFont(chosen_);
        picker->setModalPresentationStyle(PresentationStyle::Popover);
        picker->popoverPresentationController()->setSourceView(source);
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

std::shared_ptr<ViewController> makeFontPickerDemo() {
    const auto specimen = Specimen::create();
    const auto choose = [weak = std::weak_ptr(specimen)](const std::shared_ptr<View> &source) {
        if (const auto self = weak.lock()) {
            self->choose(source);
        }
    };
    return makeGalleryStage({GalleryStagePane::column(
        {}, {{specimen, {360, 100}}, {makeStageButton("Choose…", choose), galleryStageButtonSize}}
    )});
}
