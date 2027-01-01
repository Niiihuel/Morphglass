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

func press(key: CGKeyCode, _ flags: CGEventFlags = []) {
    for down in [true, false] {
        let event = CGEvent(keyboardEventSource: nil, virtualKey: key, keyDown: down)
        event?.flags = flags
        event?.post(tap: .cghidEventTap)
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

    func preview(_ size: String) -> CGRect? {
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

    // MARK: The notification center's own

    var clock: CGPoint { CGPoint(x: NSScreen.screens[0].frame.width - 60, y: 15) }

    func pressClock() async { await play([.move(clock, 0.2), .wait(0.3), .down, .wait(0.1), .up, .wait(2)], into: folder) }

    // The widgets of the center or of the desktop, with where each is.
    func widgetPlaces() -> [Shown] { widgetElements().filter { $0.role == "AXGroup" && $0.line.contains("widget-local:") } }

    // Those of the center, once each.
    func centerPlaces() -> [CGRect] {
        let column = NSScreen.screens[0].frame.width - 16 - 344
        var result: [CGRect] = []
        for place in widgetPlaces().map(\.frame) where place.minX >= column - 6 && !result.contains(place) { result.append(place) }
        return result.sorted { ($0.minY, $0.minX) < ($1.minY, $1.minX) }
    }

    // Opens the center with these and no others, and edits it. What did not work is done again.
    func fillCenter(_ sizes: [String]) async -> Bool {
        // They would be over the widgets, and hide as these are edited.
        await dismissOthers()
        await pressClock()
        let over = CGPoint(x: NSScreen.screens[0].frame.width - 190, y: 300)
        await play([.move(over, 0.2), .scroll(3000, 0.5), .wait(1)], into: folder)
        guard let edit = widgetElements().first(where: { $0.line.contains("widget-editor-button") }) else { return false }
        await play([.move(middle(edit.frame), 0.3), .down, .wait(0.05), .up, .wait(2.5)], into: folder)
        for _ in 0..<8 {
            guard let old = centerPlaces().first else { break }
            await play([.move(CGPoint(x: old.minX + 8, y: old.minY + 8), 0.2), .wait(0.3), .down, .wait(0.05), .up, .wait(1)], into: folder)
        }
        for _ in 0..<4 where preview(sizes[0]) == nil {
            for _ in 0..<10 { press(key: 51) }
            type("Measures")
            await pause(2.5)
        }
        for (index, size) in sizes.enumerated() {
            lines += ["== before \(size)"] + widgetElements().filter { $0.line.contains("measures") || $0.line.contains("sheet") }.map(\.line)
            await play([.still("fill-\(index)")], into: folder)
            let count = centerPlaces().count
            for _ in 0..<5 where centerPlaces().count == count {
                // One that is under the Dock is brought up first.
                if let from = preview(size), from.midY > 690 || from.midY < 400 {
                    await play([.move(CGPoint(x: 560, y: 560), 0.1), .scroll(from.midY - 560, 0.3), .wait(0.8)], into: folder)
                }
                // Near its left: its middle may be under the center, which a press closes.
                if let from = preview(size), from.midY < 690 { await play([.move(CGPoint(x: from.minX + 14, y: from.midY), 0.2), .wait(0.4), .down, .wait(0.05), .up, .wait(2)], into: folder) }
            }
        }
        return centerPlaces().count > 1
    }

    func endEditing() async {
        if let button = widgetElements().first(where: { $0.line.contains("widget-add-sheet-done") }) {
            await play([.move(middle(button.frame), 0.3), .wait(0.2), .down, .wait(0.05), .up, .wait(1.5)], into: folder)
        }
    }

    // The card that tells how to begin, which moves by itself, and the button that puts it away for good.
    func galleryIntroduction() async {
        await prepareWidgets()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + widgetElements().filter { !$0.role.hasPrefix("AXMenu") && $0.frame.minX > 360 }.map(\.line) }
        guard await openGallery() else { lines = all + ["no gallery"]; return save("galleryintro") }
        let away = CGPoint(x: 560, y: 738)
        await play([.move(away, 0.2), .wait(0.5), .still("galleryintro")], into: folder)
        note("card")
        await record("galleryintro-loop", 16) { await pause(15) }
        await play([.move(CGPoint(x: 470, y: 420), 0.2), .wait(0.8), .still("galleryintro-over")], into: folder)
        note("over")
        await play([.move(CGPoint(x: 384, y: 282), 0.2), .wait(0.8), .still("galleryintro-close")], into: folder)
        // It does not come back, and dark is after light.
        if isDark {
            await record("galleryintro-closes", 4) { await play([.down, .wait(0.05), .up, .wait(2)], into: folder) }
            await play([.still("galleryintro-closed")], into: folder)
            note("closed")
        }
        await endEditing()
        lines = all
        save("galleryintro")
    }

    // How the widgets of the center part for one that is dragged, at each place that the pointer rests.
    func centerDrag() async {
        await prepareWidgets()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + widgetPlaces().map(\.line) }
        lines = []
        let isFilled = await fillCenter(["Small", "Small", "Medium", "Small"])
        all += lines
        guard isFilled else { lines = all + ["no center"]; return save("centerdrag") }
        await play([.still("centerdrag-start")], into: folder)
        note("start")
        let screen = NSScreen.screens[0].frame
        let column = screen.width - 16 - 344
        func drag(_ name: String, _ index: Int, at grab: CGPoint = CGPoint(x: 84, y: 84), through points: [CGPoint]) async {
            let now = centerPlaces()
            guard now.count > index else { all.append("no \(name)"); return }
            // In one go: the button does not stay down from one to another.
            var steps: [Step] = [.move(CGPoint(x: now[index].minX + grab.x, y: now[index].minY + grab.y), 0.2), .wait(0.3), .down, .wait(0.2)]
            for (step, point) in points.enumerated() { steps += [.move(point, 0.25), .wait(0.6), .still("centerdrag-\(name)-\(step)")] }
            await play(steps + [.up, .wait(1), .still("centerdrag-\(name)-dropped")], into: folder)
            note("\(name) dropped")
        }
        let left = column + 82, right = column + 262
        // The first, down the left side and up the right one.
        await drag("down", 0, through: stride(from: 130.0, through: 610, by: 30).map { CGPoint(x: left, y: $0) })
        await drag("across", 0, through: stride(from: left, through: right + 40, by: 20).map { CGPoint(x: $0, y: 126) })
        await drag("medium", 2, through: stride(from: 480.0, through: 120, by: -30).map { CGPoint(x: column + 172, y: $0) })
        // By its corners: whether it is the pointer that says where, or the middle of the widget.
        await drag("top", 0, at: CGPoint(x: 30, y: 30), through: stride(from: 90.0, through: 590, by: 20).map { CGPoint(x: left, y: $0) })
        await drag("end", 0, at: CGPoint(x: 140, y: 140), through: stride(from: 170.0, through: 650, by: 20).map { CGPoint(x: left, y: $0) })
        // In one go, to see how long it takes.
        for (name, index, target) in [("fast", 0, CGPoint(x: column + 172, y: 330)), ("leave", 0, CGPoint(x: 300, y: 250))] {
            let now = centerPlaces()
            guard now.count > index else { continue }
            await record("centerdrag-\(name)", 5) {
                await play([.move(middle(now[index]), 0.1), .wait(0.3), .down, .wait(0.2), .move(target, 0.15), .wait(1.2), .up, .wait(1.2)], into: folder)
            }
            note(name)
        }
        // From the desktop to the center.
        if let one = widgetPlaces().first(where: { $0.frame.maxX < column && $0.line.contains("measures") }) {
            await record("centerdrag-enter", 6) {
                await play([.move(middle(one.frame), 0.1), .wait(0.3), .down, .wait(0.2), .move(CGPoint(x: column + 90, y: 200), 0.5), .wait(1), .still("centerdrag-enter"), .up, .wait(1.2)], into: folder)
            }
            note("enter")
        }
        await endEditing()
        await play([.still("centerdrag-end")], into: folder)
        note("end")
        await play([.move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        lines = all
        save("centerdrag")
    }

    // When the gallery gives way to a widget that is already there, and when it comes back.
    func galleryAside() async {
        await prepareWidgets()
        let isFilled = await fillCenter(["Medium", "Small"])
        guard isFilled, let inside = centerPlaces().first else { lines.append("no center"); return save("galleryaside") }
        let outside = CGPoint(x: 276, y: 126)
        for (name, from) in [("center", middle(inside)), ("desktop", outside)] {
            await record("galleryaside-\(name)", 10) {
                var steps: [Step] = [.move(from, 0.1), .wait(0.3), .down, .wait(0.2)]
                for (step, point) in [CGPoint(x: 460, y: 130), CGPoint(x: 460, y: 200), CGPoint(x: 460, y: 240), CGPoint(x: 460, y: 275), CGPoint(x: 460, y: 340), CGPoint(x: 460, y: 150)].enumerated() {
                    steps += [.move(point, 0.15), .wait(0.8), .still("galleryaside-\(name)-\(step)")]
                }
                await play(steps + [.up, .wait(1.5), .still("galleryaside-\(name)-dropped")], into: folder)
            }
            lines += ["== \(name)"] + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line)
        }
        await endEditing()
        await play([.move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        save("galleryaside")
    }

    // One with more widgets than fit.
    func centerScroll() async {
        await prepareWidgets()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line) }
        lines = []
        let isFilled = await fillCenter(["Large", "Medium", "Large"])
        all += lines
        guard isFilled else { lines = all + ["no center"]; return save("centerscroll") }
        note("editing")
        await play([.still("centerscroll-editing")], into: folder)
        let over = CGPoint(x: NSScreen.screens[0].frame.width - 190, y: 300)
        await play([.move(over, 0.2), .scroll(200, 0.3), .wait(1), .still("centerscroll-editing-200"), .scroll(-200, 0.3), .wait(0.5)], into: folder)
        await endEditing()
        setWallpaper("stripes", Stripes())
        await pause(1.5)
        await play([.still("centerscroll-stripes")], into: folder)
        await play([.move(over, 0.1), .scroll(150, 0.3), .wait(1), .still("centerscroll-stripes-150")], into: folder)
        setWallpaper("gray", Color(.sRGB, white: 0.5))
        await pause(1.5)
        note("at 150")
        await play([.still("centerscroll-150")], into: folder)
        await record("centerscroll-motion", 8) {
            await play([.move(over, 0.1), .scroll(-300, 0.3), .wait(0.8), .scroll(240, 0.3), .wait(0.8), .scroll(1200, 0.5), .wait(1.2), .still("centerscroll-end"), .scroll(-2000, 0.5), .wait(1)], into: folder)
        }
        await play([.scroll(3000, 0.5), .wait(1)], into: folder)
        note("end")
        await play([.still("centerscroll-bottom"), .move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        lines = all
        save("centerscroll")
    }

    // The name of what the pointer rests on in the gallery, and the sizes that only some widgets have.
    func galleryMore() async {
        await prepareWidgets()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + allWindows() + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line) }
        guard await openGallery() else { lines = all + ["no gallery"]; return save("gallerymore") }
        type("Measures")
        await pause(2)
        for size in ["Small", "Large"] {
            guard let from = preview(size) else { continue }
            await record("gallerymore-tip-\(size)", 7) {
                await play([.move(CGPoint(x: from.midX + 11, y: from.midY + 7), 0.1), .wait(3), .still("gallerymore-tip-\(size)"), .move(CGPoint(x: from.midX + 25, y: from.midY + 7), 0.2), .wait(0.8), .still("gallerymore-tip-\(size)-moved"), .move(CGPoint(x: 500, y: 200), 0.1), .wait(0.8)], into: folder)
            }
        }
        for _ in 0..<8 { press(key: 51) }
        type("Weather")
        await pause(2.5)
        note("weather")
        await play([.still("gallerymore-weather")], into: folder)
        func portraits() -> [Shown] { widgetElements().filter { $0.role == "AXGroup" && $0.line.lowercased().contains("portrait") } }
        let sheet = CGPoint(x: 640, y: 560)
        for turn in 0..<6 where portraits().first.map({ $0.frame.midY > 700 }) ?? true {
            await play([.move(sheet, 0.1), .scroll(260, 0.3), .wait(0.8), .still("gallerymore-scrolled-\(turn)")], into: folder)
        }
        note("scrolled")
        if let one = portraits().first {
            await play([.move(CGPoint(x: one.frame.midX, y: min(one.frame.midY, 690)), 0.2), .wait(3), .still("gallerymore-portrait-tip"), .down, .wait(0.05), .up, .wait(2)], into: folder)
            note("added")
        } else {
            all.append("no portrait")
        }
        await endEditing()
        await play([.move(desktopPoint, 0.1), .wait(1), .still("gallerymore-desktop")], into: folder)
        note("desktop")
        if let placed = widgetPlaces().first(where: { $0.frame.height > 400 }) {
            await play([.move(middle(placed.frame), 0.2), .wait(0.3), .secondary, .wait(1), .still("gallerymore-portrait-menu")], into: folder)
            press(key: 53)
        }
        lines = all
        save("gallerymore")
    }
}
