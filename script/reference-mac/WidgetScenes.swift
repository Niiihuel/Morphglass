//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

// The widgets of the desktop and of the notification center, with their gallery. Ours, of Widgets.swift, writes the sizes that it is given.

import AppKit
import SwiftUI

func type(_ text: String) {
    for character in text {
        var units = Array(String(character).utf16)
        for down in [true, false] {
            let event = CGEvent(keyboardEventSource: nil, virtualKey: 0, keyDown: down)
            event?.keyboardSetUnicodeString(stringLength: units.count, unicodeString: &units)
            event?.post(tap: .cghidEventTap)
            usleep(20_000)
        }
    }
}

func press(key: CGKeyCode) {
    for down in [true, false] {
        CGEvent(keyboardEventSource: nil, virtualKey: key, keyDown: down)?.post(tap: .cghidEventTap)
        usleep(30_000)
    }
}

@MainActor var desktopPoint = CGPoint.zero

extension Recorder {
    // Everything that the applications with a part in the widgets show.
    func widgetElements() -> [Shown] {
        NSWorkspace.shared.runningApplications.filter {
            let name = ($0.bundleIdentifier ?? "").lowercased()
            return name.contains("notificationcenter") || name.contains("widget") || name.contains("chrono")
        }.flatMap { application -> [Shown] in
            let element = AXUIElementCreateApplication(application.processIdentifier)
            let all = shown(in: element)
            // What is not among its children, as in those that only have panels.
            return [Shown(depth: 0, role: "", name: "", frame: .zero, line: "# \(application.bundleIdentifier ?? "") \(application.processIdentifier)")] + all
                + (attribute(element, kAXWindowsAttribute as String) as? [AXUIElement] ?? []).flatMap { shown(in: $0, 1) }
        }
    }

    func windowFrames(of owner: String, level: Int? = nil) -> [CGRect] {
        let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        return windows.filter { $0[kCGWindowOwnerName as String] as? String == owner && (level == nil || $0[kCGWindowLayer as String] as? Int == level) }.compactMap {
            ($0[kCGWindowBounds as String] as? NSDictionary).flatMap { CGRect(dictionaryRepresentation: $0) }
        }
    }

    func allWindows() -> [String] {
        let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        return windows.map { window in
            let bounds = window[kCGWindowBounds as String] as? [String: Double] ?? [:]
            return "window \(window[kCGWindowOwnerName as String] ?? "") | \(window[kCGWindowName as String] ?? "") level \(window[kCGWindowLayer as String] ?? "") alpha \(window[kCGWindowAlpha as String] ?? "") \(bounds["X"] ?? 0) \(bounds["Y"] ?? 0) \(bounds["Width"] ?? 0) \(bounds["Height"] ?? 0)"
        }
    }

    func snapshot(_ name: String) async {
        await play([.still(name)], into: folder)
        lines += ["== \(name)"] + allWindows() + widgetElements().map(\.line)
    }

    func prepareWidgets() async {
        lines = ["trusted \(AXIsProcessTrusted())", sharpen()]
        setSystemAppearance(dark: isDark)
        window.orderOut(nil)
        setWallpaper("gray", Color(.sRGB, white: 0.5))
        let home = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Applications/Measures.app")
        lines.append(run("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister", ["-f", home.path]))
        lines.append(run("/usr/bin/pluginkit", ["-a", home.appendingPathComponent("Contents/PlugIns/Widgets.appex").path]))
        lines.append(run("/usr/bin/open", ["-g", home.path]))
        await pause(3)
        lines.append(run("/usr/bin/pluginkit", ["-m", "-A", "-p", "com.apple.widgetkit-extension"]))
        lines.append(run("/usr/bin/defaults", ["read", "com.apple.WindowManager"]))
        // GitHub's machines turn off what shows the gallery and the notification center.
        let service = "gui/\(getuid())/com.apple.notificationcenterui.agent"
        let agent = "/System/Library/LaunchAgents/com.apple.notificationcenterui.plist"
        for words in [["enable", service], ["bootstrap", "gui/\(getuid())", agent], ["kickstart", "-p", service]] {
            lines.append("launchctl \(words[0]): " + run("/bin/launchctl", words))
        }
        await pause(4)
        if NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.notificationcenterui").isEmpty {
            lines.append("open: " + run("/usr/bin/open", ["-g", "/System/Library/CoreServices/NotificationCenter.app"]))
            await pause(4)
        }
        lines.append("center: " + run("/usr/bin/pgrep", ["-lf", "NotificationCenter"]))
        lines.append(run("/bin/launchctl", ["print-disabled", "gui/\(getuid())"]))
        let screen = NSScreen.screens[0].frame
        let desk = CGPoint(x: screen.midX, y: screen.height * 0.4)
        run("/usr/bin/defaults", ["write", "com.apple.WindowManager", "EnableStandardClickToShowDesktop", "-bool", "false"])
        desktopPoint = desk
        NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.finder").first?.activate()
    }

    func widgets() async {
        await prepareWidgets()
        let screen = NSScreen.screens[0].frame
        await play([.move(desktopPoint, 0.1), .wait(0.5), .secondary, .wait(1)], into: folder)
        // "Edit Widgets…" in the menu, whose items no one else can read.
        guard let menu = windowFrames(of: "Finder", level: 101).first else { return save("widgets") }
        await play([.move(CGPoint(x: menu.minX + 60, y: menu.minY + 100), 0.2), .wait(0.3), .still("widgets-menu"), .down, .wait(0.05), .up, .wait(1.5), .still("widgets-opening"), .wait(3)], into: folder)
        await snapshot("widgets-gallery")
        await typeAndAdd()
        await snapshot("widgets-editing")
        press(key: 53)
        await pause(1.5)
        press(key: 53)
        await pause(1.5)
        await snapshot("widgets-desktop")
        // The clock of the menu bar opens the notification center.
        await play([.move(CGPoint(x: screen.width - 60, y: 15), 0.3), .wait(0.5), .down, .wait(0.1), .up, .wait(1.5), .still("widgets-center-opening"), .wait(3)], into: folder)
        await snapshot("widgets-center")
        press(key: 53)
        await pause(1)
        save("widgets")
    }

    func openGallery() async -> Bool {
        NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.finder").first?.activate()
        await play([.move(desktopPoint, 0.1), .wait(0.5), .secondary, .wait(1)], into: folder)
        guard let menu = windowFrames(of: "Finder", level: 101).first else { return false }
        await play([.move(CGPoint(x: menu.minX + 60, y: menu.minY + 100), 0.2), .wait(0.3), .down, .wait(0.05), .up, .wait(2.5)], into: folder)
        return widgetElements().contains { $0.line.contains("widget-add-sheet-done") }
    }

    private func preview(_ size: String) -> CGRect? {
        widgetElements().first { $0.role == "AXGroup" && $0.line.contains("measures:system\(size)") }?.frame
    }

    // Ours on the desktop, by size.
    private func placed() -> [CGRect] {
        widgetElements().filter { $0.role == "AXGroup" && $0.line.contains("widget-local:me.niihuel.measures") }.map(\.frame)
    }

    // What a person does with them on the desktop.
    func widgetsDesk() async {
        await prepareWidgets()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + allWindows() + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line) }
        func done() async {
            if let button = widgetElements().first(where: { $0.line.contains("widget-add-sheet-done") }) {
                await play([.move(middle(button.frame), 0.3), .wait(0.2), .down, .wait(0.05), .up, .wait(1.5)], into: folder)
            }
        }
        await record("desk-open", 5) { if !(await openGallery()) { log("no gallery") } }
        type("Measures")
        await pause(2)
        // Each goes to another place, and the first to one between two cells.
        for (size, place) in [("Small", CGPoint(x: 470, y: 150)), ("Medium", CGPoint(x: 650, y: 150)), ("Small", CGPoint(x: 940, y: 130))] {
            guard let from = preview(size) else { all.append("no \(size)"); continue }
            await record("desk-add-\(size)-\(Int(place.x))", 6) {
                await play([.move(middle(from), 0.2), .wait(0.4), .still("desk-hover-\(size)"), .down, .wait(0.2), .move(place, 1), .wait(0.6), .still("desk-drag-\(size)-\(Int(place.x))"), .up, .wait(1.5)], into: folder)
            }
            note("added \(size) at \(place)")
        }
        await play([.still("desk-editing")], into: folder)
        await record("desk-done", 4) { await done() }
        await play([.move(desktopPoint, 0.1), .wait(0.5), .still("desk-rest")], into: folder)
        note("rest")
        if let first = placed().first {
            await play([.move(middle(first), 0.2), .wait(0.8), .still("desk-widget-hover"), .secondary, .wait(1), .still("desk-widget-menu")], into: folder)
            note("menu")
            press(key: 53)
            await pause(0.8)
            // By hand, without the gallery: near the others, then over one.
            await record("desk-move", 8) {
                let other = placed().last ?? first
                await play([.move(middle(first), 0.2), .wait(0.3), .down, .wait(0.2), .move(CGPoint(x: first.midX + 40, y: first.midY + 200), 1), .wait(0.6), .still("desk-move-near"), .move(CGPoint(x: other.midX - 30, y: other.midY + 190), 0.8), .wait(0.6), .still("desk-move-other"), .up, .wait(1.5)], into: folder)
            }
            note("moved")
            await play([.still("desk-moved")], into: folder)
            if let now = placed().first, let over = placed().last, now != over {
                await record("desk-over", 6) {
                    await play([.move(middle(now), 0.2), .wait(0.3), .down, .wait(0.2), .move(middle(over), 1), .wait(0.8), .still("desk-over"), .up, .wait(1.5)], into: folder)
                }
                note("over")
            }
        }
        await play([.move(desktopPoint, 0.1)], into: folder)
        await record("desk-entry", 24) { await pause(22) }
        // Behind an application they fade.
        window.makeKeyAndOrderFront(nil)
        await record("desk-fade", 5) {
            NSApp.activate(ignoringOtherApps: true)
            await pause(2)
            NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.finder").first?.activate()
            await pause(1.5)
        }
        NSApp.activate(ignoringOtherApps: true)
        await pause(1.5)
        await play([.still("desk-behind")], into: folder)
        for look in [0, 1, 2] {
            run("/usr/bin/defaults", ["write", "com.apple.widgets", "widgetAppearance", "-int", "\(look)"])
            await pause(2)
            await play([.still("desk-appearance-\(look)")], into: folder)
        }
        window.orderOut(nil)
        NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.finder").first?.activate()
        await pause(1)
        for (name, wallpaper) in [("stripes", AnyView(Stripes())), ("gray", AnyView(Color(.sRGB, white: 0.5)))] {
            setWallpaper(name, wallpaper)
            await pause(1.5)
            await play([.still("desk-full-\(name)")], into: folder)
        }
        // The style of icons and widgets of the system.
        for style in ["ClearAutomatic", "TintedAutomatic", "RegularAutomatic"] {
            run("/usr/bin/defaults", ["write", "-g", "AppleIconAppearanceTheme", style])
            DistributedNotificationCenter.default().postNotificationName(.init("AppleIconAppearanceThemeChangedNotification"), object: nil, userInfo: nil, deliverImmediately: true)
            await pause(3)
            await play([.still("desk-style-\(style)")], into: folder)
        }
        run("/usr/bin/defaults", ["delete", "-g", "AppleIconAppearanceTheme"])
        // Each size in the gallery, then one leaves with its button.
        if await openGallery() {
            setWallpaper("stripes", Stripes())
            await pause(1.5)
            await play([.still("desk-gallery-stripes")], into: folder)
            setWallpaper("gray", Color(.sRGB, white: 0.5))
            if let button = widgetElements().first(where: { $0.role == "AXButton" && $0.name == "Remove" }) {
                await record("desk-remove", 5) {
                    await play([.move(middle(button.frame), 0.3), .wait(0.6), .still("desk-remove-hover"), .down, .wait(0.05), .up, .wait(1.5)], into: folder)
                }
                note("removed")
            }
            await done()
        }
        // The notification center, and its own widgets.
        let clock = CGPoint(x: NSScreen.screens[0].frame.width - 60, y: 15)
        await record("desk-center", 6) { await play([.move(clock, 0.2), .wait(0.3), .down, .wait(0.1), .up, .wait(2), .down, .wait(0.1), .up, .wait(1.5)], into: folder) }
        await play([.down, .wait(0.1), .up, .wait(2)], into: folder)
        if let edit = widgetElements().first(where: { $0.line.contains("widget-editor-button") }) {
            await play([.move(middle(edit.frame), 0.3), .down, .wait(0.05), .up, .wait(2.5), .still("desk-center-editing")], into: folder)
            type("Measures")
            await pause(2)
            for size in ["Small", "Medium"] {
                if let from = preview(size) { await play([.move(middle(from), 0.2), .wait(0.3), .down, .wait(0.05), .up, .wait(1.5)], into: folder) }
            }
            await play([.still("desk-center-added")], into: folder)
            note("center editing")
            await done()
            await play([.still("desk-center-widgets")], into: folder)
            note("center")
        }
        press(key: 53)
        await pause(1)
        // Dark has a desktop of its own to fill.
        for _ in 0..<4 {
            guard let one = placed().first else { break }
            await play([.move(middle(one), 0.1), .wait(0.3), .secondary, .wait(0.8)], into: folder)
            guard let menu = windowFrames(of: "Notification Center", level: 101).first else { break }
            await play([.move(CGPoint(x: menu.minX + 50, y: menu.maxY - 17), 0.2), .wait(0.2), .down, .wait(0.05), .up, .wait(1)], into: folder)
        }
        note("end")
        lines = all
        save("widgetsdesk")
    }

    // What widgets look like over other colors, and what a press does to them.
    func widgetsLook() async {
        await prepareWidgets()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + allWindows() + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line) }
        func press(_ name: String, _ matches: (Shown) -> Bool, _ seconds: Int) async {
            guard let found = widgetElements().first(where: matches) else { all.append("no \(name)"); return }
            await record("look-\(name)", seconds) {
                await play([.move(middle(found.frame), 0.3), .wait(0.5), .still("look-\(name)-hover"), .down, .wait(0.05), .up, .wait(Double(seconds) - 2)], into: folder)
            }
            note(name)
            await play([.still("look-\(name)-after")], into: folder)
        }
        let finder = { NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.finder").first?.activate() }
        let wallpapers: [(String, AnyView)] = [
            ("black", AnyView(Color.black)), ("white", AnyView(Color.white)), ("blue", AnyView(Color(.sRGB, red: 0.1, green: 0.3, blue: 0.9))),
            ("stripes", AnyView(Stripes())), ("gray", AnyView(Color(.sRGB, white: 0.5))),
        ]
        if await openGallery() {
            type("Measures")
            await pause(2)
            await press("add", { $0.role == "AXGroup" && $0.line.contains("measures:systemSmall") }, 4)
            await press("add-large", { $0.role == "AXGroup" && $0.line.contains("measures:systemLarge") }, 4)
            for (name, wallpaper) in wallpapers {
                setWallpaper(name, wallpaper)
                await pause(1.5)
                await play([.still("look-gallery-\(name)")], into: folder)
            }
            await press("remove", { $0.role == "AXButton" && $0.name == "Remove" && $0.frame.minX > 300 }, 4)
            await press("done", { $0.line.contains("widget-add-sheet-done") }, 4)
        } else {
            all.append("no gallery")
        }
        // A small window of ours, away from them, is enough to dim them.
        let frame = window.frame
        window.setFrame(NSRect(x: 780, y: 90, width: 200, height: 100), display: true)
        window.makeKeyAndOrderFront(nil)
        for (name, wallpaper) in wallpapers {
            setWallpaper(name, wallpaper)
            NSApp.activate(ignoringOtherApps: true)
            await pause(1.5)
            await play([.still("look-behind-\(name)")], into: folder)
        }
        window.orderOut(nil)
        window.setFrame(frame, display: false)
        finder()
        await pause(1)
        // One with something to choose.
        if let weather = widgetElements().first(where: { $0.role == "AXGroup" && $0.line.contains("widget-local:com.apple.weather") }) {
            await play([.move(middle(weather.frame), 0.2), .wait(0.5), .secondary, .wait(1), .still("look-weather-menu")], into: folder)
            if let menu = windowFrames(of: "Notification Center", level: 101).first {
                await record("look-configure", 5) {
                    await play([.move(CGPoint(x: menu.minX + 50, y: menu.minY + 17), 0.2), .wait(0.3), .down, .wait(0.05), .up, .wait(3)], into: folder)
                }
                note("configure")
                await play([.still("look-configure-after")], into: folder)
                await press("configured", { $0.role == "AXButton" && $0.name == "Done" }, 4)
            } else {
                all.append("no menu")
            }
        }
        setWallpaper("stripes", Stripes())
        let clock = CGPoint(x: NSScreen.screens[0].frame.width - 60, y: 15)
        await play([.move(clock, 0.2), .wait(0.3), .down, .wait(0.1), .up, .wait(2), .still("look-center-stripes")], into: folder)
        await press("center-edit", { $0.line.contains("widget-editor-button") }, 4)
        type("Measures")
        await pause(2)
        await press("center-medium", { $0.role == "AXGroup" && $0.line.contains("measures:systemMedium") }, 4)
        await press("center-small", { $0.role == "AXGroup" && $0.line.contains("measures:systemSmall") }, 4)
        await press("center-done", { $0.line.contains("widget-add-sheet-done") }, 4)
        setWallpaper("gray", Color(.sRGB, white: 0.5))
        await pause(1.5)
        await play([.still("look-center-gray")], into: folder)
        await play([.move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        lines = all
        save("widgetslook")
    }

    // Looks for ours in the gallery and presses each size of it.
    private func typeAndAdd() async {
        if let field = widgetElements().first(where: { $0.role == "AXTextField" || $0.role == "AXSearchField" }) {
            await play([.move(middle(field.frame), 0.2), .down, .wait(0.05), .up, .wait(0.4)], into: folder)
        }
        type("Measures")
        await pause(2)
        await snapshot("widgets-search")
        for (index, found) in widgetElements().filter({ $0.name.contains("Measures") && $0.frame.width > 60 }).prefix(6).enumerated() {
            lines.append("press \(found.line)")
            await play([.move(middle(found.frame), 0.2), .wait(0.5), .still("widgets-hover-\(index)"), .down, .wait(0.05), .up, .wait(1.5)], into: folder)
            await snapshot("widgets-added-\(index)")
        }
    }
}
