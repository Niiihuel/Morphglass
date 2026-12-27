# Created by niihuel on 2026/12/27.
# Copyright (c) 2026 niihuel. All rights reserved.

"""Operates KitGallery through AT-SPI, as Orca does: `ScreenReaderTests.py path/to/KitGallery`.

It runs in a D-Bus session of its own, away from the user's. Needs at-spi2-core and PyGObject; without them it is
skipped.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import time

SKIPPED = 77


def run_in_own_session():
    if not shutil.which("dbus-run-session"):
        return SKIPPED
    with tempfile.TemporaryDirectory() as directory:
        environment = {
            key: value
            for key, value in os.environ.items()
            if key not in ("DISPLAY", "WAYLAND_DISPLAY", "AT_SPI_BUS_ADDRESS", "DBUS_SESSION_BUS_ADDRESS")
        }
        environment.update(
            XDG_RUNTIME_DIR=directory,
            XDG_CONFIG_HOME=directory,
            GSETTINGS_BACKEND="memory",
            # The other implementation needs systemd in the session.
            ATSPI_DBUS_IMPLEMENTATION="dbus-daemon",
        )
        command = ["dbus-run-session", "--", sys.executable, __file__, "--in-session", *sys.argv[1:]]
        return subprocess.run(command, env=environment).returncode


def wait_for(what, find, timeout=5):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        found = find()
        if found:
            return found
        time.sleep(0.05)
    raise AssertionError(f"There is no {what}")


def operate(gallery):
    try:
        import gi

        gi.require_version("Atspi", "2.0")
        from gi.repository import Atspi, Gio, GLib
    except (ImportError, ValueError) as error:
        print(f"Skipped: {error}")
        return SKIPPED

    # What a screen reader does as it starts.
    try:
        Gio.bus_get_sync(Gio.BusType.SESSION).call_sync(
            "org.a11y.Bus",
            "/org/a11y/bus",
            "org.freedesktop.DBus.Properties",
            "Set",
            GLib.Variant("(ssv)", ("org.a11y.Status", "IsEnabled", GLib.Variant("b", True))),
            None,
            Gio.DBusCallFlags.NONE,
            10000,
            None,
        )
    except GLib.Error as error:
        print(f"Skipped: {error}")
        return SKIPPED
    Atspi.init()

    def nodes(node):
        yield node
        for index in range(node.get_child_count()):
            child = node.get_child_at_index(index)
            if child:
                yield from nodes(child)

    def find(role, name=None):
        desktop = Atspi.get_desktop(0)
        desktop.clear_cache()
        try:
            for node in nodes(desktop):
                if node.get_role_name() == role and name in (None, node.get_name()):
                    return node
        except GLib.Error:
            pass  # It changed meanwhile.
        return None

    def get(role, name=None):
        return wait_for(f"{role} named {name}", lambda: find(role, name))

    def has(node, state):
        node.clear_cache()
        return node.get_state_set().contains(state)

    def click(node):
        assert node.get_action_iface().do_action(0), f"{node.get_name()} cannot be clicked"

    application = subprocess.Popen([gallery, "Text Field"])
    try:
        get("frame", "Morphglass Gallery")
        get("heading", "Text Field")
        field = get("entry", "Name")
        assert field.get_component_iface().grab_focus(), "A field takes the focus"
        wait_for("field with the focus", lambda: has(field, Atspi.StateType.FOCUSED))
        text = Atspi.Text.get_text(get("entry", "Tinted"), 0, -1)
        assert text == "Always with a clear button", f"A field gives its text, not {text!r}"
        click(get("button", "Clear Text"))
        wait_for("field without text", lambda: Atspi.Text.get_character_count(get("entry", "Tinted")) == 0)

        # A row of the sidebar, and the page it opens.
        click(get("list item", "Form"))
        get("heading", "Form")
        toggle = get("toggle button", "Public")
        assert has(toggle, Atspi.StateType.PRESSED), "It is on"
        click(toggle)
        wait_for("switch that is off", lambda: not has(toggle, Atspi.StateType.PRESSED))
        value = get("slider", "Volume").get_value_iface()
        assert value.set_current_value(value.get_maximum_value()), "A slider takes a value"
        wait_for(
            "slider at its end",
            lambda: get("slider", "Volume").get_value_iface().get_current_value() == value.get_maximum_value(),
        )
    finally:
        application.terminate()
        application.wait()
    print("PASS")
    return 0


if __name__ == "__main__":
    sys.exit(operate(sys.argv[2]) if sys.argv[1] == "--in-session" else run_in_own_session())
