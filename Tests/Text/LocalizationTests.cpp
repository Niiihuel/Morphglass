//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Morphglass/Text/CalendarLocale/CalendarLocale.h"
#include "Morphglass/Text/Localization/Localization.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItem.h"
#include "Morphglass/Views/ColorWell/ColorWell.h"
#include "Morphglass/Views/DatePicker/DatePicker.h"
#include "Morphglass/Views/PageControl/PageControl.h"
#include <iostream>
#include <stdexcept>

using namespace morphglass;
using namespace std::chrono_literals;

namespace {
void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::string cancel() {
    return BarButtonItem::systemItem(BarButtonSystemItem::Cancel, nullptr)->title();
}

void inTheLanguageOfTheApplication() {
    require(Localization::text("Cancel") == "Cancel" && cancel() == "Cancel", "It does not start in English");
    require(Localization::text("%1 of %2", {"3", "12"}) == "3 of 12", "The values have no place");
    require(Localization::text("100% of %2 %", {"a", "b"}) == "100% of b %", "What is not a place is lost");
    require(CalendarLocale::current() == CalendarLocale(), "The dates do not start in English");

    Localization::setLanguage("es-AR");
    require(cancel() == "Cancelar", "A region hides its language");
    require(Localization::text("%1 of %2", {"3", "12"}) == "3 de 12", "The values are not in the words");
    require(Localization::text("Something else") == "Something else", "A text without words is lost");
    const auto pages = std::make_shared<PageControl>();
    pages->setNumberOfPages(4);
    require(pages->accessibilityValue() == "página 1 de 4", "A reader says it in English");
    const auto &dates = std::make_shared<DatePicker>()->locale();
    require(dates.monthAndYear(2026y / 12) == "diciembre de 2026", "The month is not in Spanish");
    require(dates.mediumDate(2026y / 12 / 28) == "28 dic 2026", "The day does not go first");

    // Another language that starts with the same letters.
    Localization::setLanguage("est");
    require(cancel() == "Cancel" && CalendarLocale::current() == CalendarLocale(), "Estonian is not Spanish");
}

void inWordsOfItsOwn() {
    Localization::setLanguage("es");
    Localization::setTranslator([](std::string_view english) {
        return english == "Cancel"     ? std::optional<std::string>("Dejar")
               : english == "%1 of %2" ? std::optional<std::string>("de %2, %1")
                                       : std::nullopt;
    });
    require(cancel() == "Dejar", "The application's do not come first");
    require(Localization::text("%1 of %2", {"3", "12"}) == "de 12, 3", "Its values cannot change places");
    require(Localization::text("Paste") == "Pegar", "The rest are not the library's");
    Localization::setTranslator(nullptr);
    Localization::setLanguage("en");
}
} // namespace

int main() {
    try {
        inTheLanguageOfTheApplication();
        inWordsOfItsOwn();
        std::cout << "Localization tests passed\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
