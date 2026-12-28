//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Platform/SDL/Internal/SystemPreferences.h"
#include <memory>
#include <optional>
#if defined(_WIN32)
#include <windows.h>
#elif MORPHGLASS_HAS_DBUS
#include <dbus/dbus.h>
#endif

namespace morphglass::detail {
#if defined(_WIN32)
SystemPreferences systemPreferences() {
    SystemPreferences result;
    BOOL animates = TRUE;
    result.reducesMotion = SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animates, 0) && !animates;
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    result.increasesContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
                               (contrast.dwFlags & HCF_HIGHCONTRASTON);
    // What UISettings.AdvancedEffectsEnabled says, without the Windows Runtime.
    DWORD transparent = 1;
    DWORD size = sizeof(transparent);
    RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"EnableTransparency",
        RRF_RT_REG_DWORD,
        nullptr,
        &transparent,
        &size
    );
    result.reducesTransparency = !transparent;
    return result;
}
#elif MORPHGLASS_HAS_DBUS
namespace {
// The desktop answers at once. One that does not is not waited for, nor asked again.
constexpr int patience = 200;
bool isMute = false;

using Message = std::unique_ptr<DBusMessage, decltype(&dbus_message_unref)>;

// A setting of the desktop that is a number or a truth, from the portal that every desktop has.
std::optional<unsigned> setting(DBusConnection *connection, const char *group, const char *key) {
    const Message call(
        dbus_message_new_method_call(
            "org.freedesktop.portal.Desktop",
            "/org/freedesktop/portal/desktop",
            "org.freedesktop.portal.Settings",
            // ReadOne is newer, and says the same with a variant less.
            "Read"
        ),
        dbus_message_unref
    );
    if (isMute || !call ||
        !dbus_message_append_args(
            call.get(), DBUS_TYPE_STRING, &group, DBUS_TYPE_STRING, &key, DBUS_TYPE_INVALID
        )) {
        return std::nullopt;
    }
    // One that does not run yet is asked for the next time, and not started for this.
    dbus_message_set_auto_start(call.get(), false);
    DBusError error = DBUS_ERROR_INIT;
    const Message answer(
        dbus_connection_send_with_reply_and_block(connection, call.get(), patience, &error),
        dbus_message_unref
    );
    isMute = dbus_error_has_name(&error, DBUS_ERROR_NO_REPLY);
    dbus_error_free(&error);
    DBusMessageIter value;
    if (!answer || !dbus_message_iter_init(answer.get(), &value)) {
        return std::nullopt;
    }
    while (dbus_message_iter_get_arg_type(&value) == DBUS_TYPE_VARIANT) {
        DBusMessageIter inner;
        dbus_message_iter_recurse(&value, &inner);
        value = inner;
    }
    const int type = dbus_message_iter_get_arg_type(&value);
    if (type != DBUS_TYPE_UINT32 && type != DBUS_TYPE_BOOLEAN) {
        return std::nullopt;
    }
    // Both have 32 bits.
    dbus_uint32_t number = 0;
    dbus_message_iter_get_basic(&value, &number);
    return number;
}
} // namespace

SystemPreferences systemPreferences() {
    DBusConnection *connection = dbus_bus_get(DBUS_BUS_SESSION, nullptr);
    if (!connection) {
        return {};
    }
    dbus_connection_set_exit_on_disconnect(connection, false);
    const auto reduced = setting(connection, "org.freedesktop.appearance", "reduced-motion");
    // Those that do not know that one have GNOME's, which others give too.
    SystemPreferences result;
    result.reducesMotion =
        reduced ? *reduced == 1
                : setting(connection, "org.gnome.desktop.interface", "enable-animations").value_or(1) == 0;
    result.increasesContrast = setting(connection, "org.freedesktop.appearance", "contrast").value_or(0) == 1;
    dbus_connection_unref(connection);
    return result;
}
#else
SystemPreferences systemPreferences() {
    return {};
}
#endif
} // namespace morphglass::detail
