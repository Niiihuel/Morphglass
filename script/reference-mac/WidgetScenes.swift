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

extension Recorder {
    // Everything that the applications with a part in the widgets show.
    func widgetElements() -> [Shown] {
        NSWorkspace.shared.runningApplications.filter {
            let name = ($0.bundleIdentifier ?? "").lowercased()
            return name.contains("notificationcenter") || name.contains("widget") || name.contains("chrono")
        }.flatMap { shown(in: AXUIElementCreateApplication($0.processIdentifier)) }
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

    func widgets() async {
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
        let screen = NSScreen.screens[0].frame
        let desk = CGPoint(x: screen.midX, y: screen.height * 0.6)
        await play([.move(desk, 0.1), .down, .wait(0.05), .up, .wait(0.6), .secondary, .wait(1)], into: folder)
        await play([.still("widgets-menu")], into: folder)
        if let finder = NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.finder").first {
            let menu = shown(in: AXUIElementCreateApplication(finder.processIdentifier)).filter { $0.role == "AXMenuItem" && $0.name.contains("Widgets") && $0.frame.width > 0 }
            lines += menu.map(\.line)
            if let item = menu.last { await play([.move(middle(item.frame), 0.2), .wait(0.2), .down, .wait(0.05), .up, .wait(3)], into: folder) }
        }
        await snapshot("widgets-gallery")
        await typeAndAdd()
        press(key: 53)
        await pause(1.5)
        await snapshot("widgets-desktop")
        // The clock of the menu bar opens the notification center.
        await play([.move(CGPoint(x: screen.width - 50, y: 12), 0.2), .wait(0.2), .down, .wait(0.05), .up, .wait(2)], into: folder)
        await snapshot("widgets-center")
        press(key: 53)
        await pause(1)
        save("widgets")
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
