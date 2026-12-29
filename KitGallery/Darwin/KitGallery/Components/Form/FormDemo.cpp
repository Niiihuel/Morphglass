//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Form/FormDemo.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/NavigationItem/NavigationItem.h"
#include "Morphglass/Views/Slider/Slider.h"
#include "Morphglass/Views/TextField/TextField.h"

using namespace morphglass;

namespace {
class FormDemo final : public ViewController {
    public:
    FormDemo() {
        navigationItem()->setLargeTitleDisplayMode(LargeTitleDisplayMode::Never);
    }

    protected:
    void loadView() override {
        auto name = std::make_shared<TextField>();
        name->setPlaceholder("Name");
        auto slider = std::make_shared<Slider>();
        slider->setValue(0.6f);
        setView(
            Form::create({
                {"Profile",
                 {FormRow::content(name),
                  FormRow::toggle("Public", true, [](bool) {}),
                  FormRow::labeled("Volume", std::shared_ptr<View>(slider))},
                 ""},
                {"Pickers",
                 {FormRow::picker("Appearance", {{"Automatic"}, {"Light"}, {"Dark"}}, 0, [](size_t) {}),
                  FormRow::navigationPicker(
                      "City", {{"Buenos Aires"}, {"Córdoba"}, {"Mendoza"}, {"Salta"}}, 1, [](size_t) {}
                  ),
                  FormRow::picker(
                      "", {{"Small"}, {"Medium"}, {"Large"}}, 1, [](size_t) {}, PickerStyle::Segmented
                  )},
                 ""},
            })
        );
    }
};
} // namespace

std::shared_ptr<ViewController> makeFormDemo() {
    return std::make_shared<FormDemo>();
}
