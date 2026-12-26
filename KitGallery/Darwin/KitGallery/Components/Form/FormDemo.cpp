//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "KitGallery/Darwin/KitGallery/Components/Form/FormDemo.h"
#include "Morphglass/Controllers/ViewController.h"
#include "Morphglass/Views/Form/Form.h"
#include "Morphglass/Views/Label/Label.h"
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
        result_ = std::make_shared<Label>();
        result_->setText("Nothing changed yet");
        result_->setTextColor(Color::secondaryLabel());
        const auto say = [weak = std::weak_ptr(result_)](std::string what) {
            if (const auto label = weak.lock()) {
                label->setText(std::move(what));
            }
        };
        const auto chosen = [say](std::string what, std::vector<PickerOption> options) {
            return [say, what, options](size_t index) { say(what + ": " + options[index].title); };
        };
        const std::vector<PickerOption> appearances{{"Automatic"}, {"Light"}, {"Dark"}};
        const std::vector<PickerOption> sizes{{"Small"}, {"Medium"}, {"Large"}};
        const std::vector<PickerOption> places{
            {"Home", Image::systemNamed("house")},
            {"Favorites", Image::systemNamed("star")},
            {"Archive", Image::systemNamed("archivebox")},
            {"Mail", Image::systemNamed("envelope")}
        };
        std::vector<PickerOption> cities;
        for (const char *city : {"Buenos Aires", "Córdoba", "Mendoza", "Rosario", "Salta", "Ushuaia"}) {
            cities.push_back({city});
        }
        setView(
            Form::create({
                {"Profile",
                 {FormRow::content(name),
                  FormRow::toggle("Public", true, [say](bool on) { say(on ? "Public: on" : "Public: off"); }),
                  FormRow::labeled("Volume", std::shared_ptr<View>(slider)),
                  FormRow::labeled("Version", "26.2"),
                  FormRow::disclosure(
                      "Advanced",
                      {FormRow::toggle(
                           "Analytics",
                           false,
                           [say](bool on) { say(on ? "Analytics: on" : "Analytics: off"); }
                       ),
                       FormRow::labeled("Build", "26C101")},
                      false,
                      [say](bool open) { say(open ? "Advanced: open" : "Advanced: closed"); }
                  )},
                 "Any view may be in a row."},
                {"Pickers",
                 {FormRow::picker("Appearance", appearances, 0, chosen("Appearance", appearances)),
                  FormRow::picker("Place", places, 1, chosen("Place", places), PickerStyle::Palette),
                  FormRow::navigationPicker("City", cities, 2, chosen("City", cities)),
                  FormRow::picker("", sizes, 1, chosen("Size", sizes), PickerStyle::Segmented)},
                 "In a menu, in a palette, on a screen of its own and in segments."},
                {"Inline Picker", FormRow::inlinePicker(sizes, 1, chosen("Size", sizes)), ""},
                {"Wheel", {FormRow::picker("", cities, 2, chosen("City", cities), PickerStyle::Wheel)}, ""},
                {"",
                 {FormRow::content(result_),
                  FormRow::button("Save", [say] { say("Saved"); }),
                  FormRow::button(
                      "Delete Profile", [say] { say("Deleted"); }, true
                  )},
                 ""},
            })
        );
    }

    private:
    std::shared_ptr<Label> result_;
};
} // namespace

std::shared_ptr<ViewController> makeFormDemo() {
    return std::make_shared<FormDemo>();
}
