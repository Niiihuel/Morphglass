//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

namespace morphglass {
// The words the library writes by itself: "Cancel", "Paste", what a reader says of a button that has only a
// symbol, the names of the months. They are in the application's language and not in the system's, as Apple's
// are in one that the application has, so an application says its own before it makes its views.
class Localization {
    public:
    using Translator = std::function<std::optional<std::string>(std::string_view english)>;

    // The code of a language, "en" until it is set. The library has the words of "es" too; a region, as in
    // "es-AR", changes none of them. For another, the application gives them with a translator.
    static void setLanguage(std::string code);

    static const std::string &language();

    // The language without its region.
    static std::string_view baseLanguage();

    // Gives the words of a language that the library does not have, or others in place of the library's.
    // Without one for a text it returns nullopt. A text can have places for values: "%1 of %2".
    static void setTranslator(Translator translator);

    // An English text in the application's language, or as it is when there are no words for it, with the
    // values in the places of "%1" and "%2".
    static std::string text(std::string_view english, std::initializer_list<std::string_view> values = {});
};
} // namespace morphglass
