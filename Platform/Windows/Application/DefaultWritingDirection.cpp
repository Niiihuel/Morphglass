//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Source/Application/Internal/DefaultWritingDirection.h"
#include <windows.h>

namespace morphglass::detail {
// The direction of the language the user prefers.
bool defaultWritingDirectionIsRightToLeft() {
    DWORD layout = 0;
    GetLocaleInfoEx(
        LOCALE_NAME_USER_DEFAULT,
        LOCALE_IREADINGLAYOUT | LOCALE_RETURN_NUMBER,
        reinterpret_cast<LPWSTR>(&layout),
        sizeof(layout) / sizeof(WCHAR)
    );
    return layout == 1;
}
} // namespace morphglass::detail
