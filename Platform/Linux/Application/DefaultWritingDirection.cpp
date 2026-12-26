//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Application/Internal/DefaultWritingDirection.h"
#include <pango/pango.h>

namespace morphglass::detail {
// The direction of the language the user prefers (LANGUAGE, LC_ALL, LC_MESSAGES or LANG).
bool defaultWritingDirectionIsRightToLeft() {
    PangoLanguage *language = pango_language_from_string(g_get_language_names()[0]);
    int count = 0;
    const PangoScript *scripts = pango_language_get_scripts(language, &count);
    if (!scripts || count == 0) {
        return false;
    }
    switch (scripts[0]) {
        case PANGO_SCRIPT_ARABIC:
        case PANGO_SCRIPT_HEBREW:
        case PANGO_SCRIPT_SYRIAC:
        case PANGO_SCRIPT_THAANA:
        case PANGO_SCRIPT_NKO:
            return true;
        default:
            return false;
    }
}
} // namespace morphglass::detail
