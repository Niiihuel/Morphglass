//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

// The Dock itself, with applications whose icons are of one color, so that where each one is can be read from the pictures too.

import AppKit
import SwiftUI

@discardableResult func run(_ path: String, _ arguments: [String]) -> String {
    let process = Process()
    let pipe = Pipe()
    process.executableURL = URL(fileURLWithPath: path)
    process.arguments = arguments
    process.standardOutput = pipe
    process.standardError = pipe
    guard (try? process.run()) != nil else { return "cannot run \(path)" }
    let data = pipe.fileHandleForReading.readDataToEndOfFile()
    process.waitUntilExit()
    return String(decoding: data, as: UTF8.self)
}

// The system's own appearance, which the Dock and the widgets follow.
func setSystemAppearance(dark: Bool) {
    typealias Setter = @convention(c) (Bool) -> Void
    guard let library = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW), let symbol = dlsym(library, "SLSSetAppearanceThemeLegacy") else {
        print(run("/usr/bin/osascript", ["-e", "tell application \"System Events\" to tell appearance preferences to set dark mode to \(dark)"]))
        return
    }
    unsafeBitCast(symbol, to: Setter.self)(dark)
}

func middle(_ rect: CGRect) -> CGPoint { CGPoint(x: rect.midX, y: rect.midY) }

// A picture behind everything, as large as the screen.
@MainActor func setWallpaper(_ name: String, _ content: some View) {
    guard let screen = NSScreen.screens.first else { return }
    let renderer = ImageRenderer(content: content.frame(width: screen.frame.width, height: screen.frame.height))
    renderer.scale = 2
    guard let picture = renderer.cgImage, let data = NSBitmapImageRep(cgImage: picture).representation(using: .png, properties: [:]) else { return }
    // The system keeps the picture of a path that it has seen.
    let file = FileManager.default.temporaryDirectory.appendingPathComponent("\(name)-\(UUID().uuidString).png")
    try? data.write(to: file)
    do { try NSWorkspace.shared.setDesktopImageURL(file, for: screen, options: [:]) } catch { print("wallpaper: \(error)") }
}

struct Stripes: View {
    var body: some View {
        HStack(spacing: 0) {
            ForEach(0..<60, id: \.self) { index in [Color.red, .yellow, .green, .blue, .white, .black][index % 6] }
        }
    }
}

let tileColors: [(String, NSColor)] = [
    ("Red", .init(srgbRed: 1, green: 0, blue: 0, alpha: 1)), ("Green", .init(srgbRed: 0, green: 1, blue: 0, alpha: 1)),
    ("Blue", .init(srgbRed: 0, green: 0, blue: 1, alpha: 1)), ("White", .init(srgbRed: 1, green: 1, blue: 1, alpha: 1)),
    ("Black", .init(srgbRed: 0, green: 0, blue: 0, alpha: 1)), ("Gray", .init(srgbRed: 0.5, green: 0.5, blue: 0.5, alpha: 1)),
]

let tileFolder = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Applications/Tiles")

func tile(_ name: String) -> URL { tileFolder.appendingPathComponent(name + ".app") }

func makeTiles() {
    let files = FileManager.default
    guard !files.fileExists(atPath: tileFolder.path), let program = Bundle.main.url(forResource: "Tile", withExtension: nil) else { return }
    for (name, color) in tileColors {
        let contents = tile(name).appendingPathComponent("Contents")
        let icons = files.temporaryDirectory.appendingPathComponent(name + ".iconset")
        for folder in ["MacOS", "Resources"] { try? files.createDirectory(at: contents.appendingPathComponent(folder), withIntermediateDirectories: true) }
        try? files.createDirectory(at: icons, withIntermediateDirectories: true)
        for side in [16, 32, 128, 256, 512] {
            for scale in [1, 2] {
                let pixels = side * scale
                let picture = NSBitmapImageRep(
                    bitmapDataPlanes: nil, pixelsWide: pixels, pixelsHigh: pixels, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
                    colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0
                )!.retagging(with: .sRGB)!
                NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: picture)
                color.setFill()
                NSRect(x: 0, y: 0, width: pixels, height: pixels).fill()
                NSGraphicsContext.current = nil
                try? picture.representation(using: .png, properties: [:])?.write(to: icons.appendingPathComponent("icon_\(side)x\(side)\(scale == 2 ? "@2x" : "").png"))
            }
        }
        print(run("/usr/bin/iconutil", ["-c", "icns", icons.path, "-o", contents.appendingPathComponent("Resources/Icon.icns").path]))
        try? files.copyItem(at: program, to: contents.appendingPathComponent("MacOS/Tile"))
        let words: NSDictionary = [
            "CFBundleIdentifier": "me.niihuel.tile.\(name.lowercased())", "CFBundleExecutable": "Tile", "CFBundleName": name, "CFBundlePackageType": "APPL",
            "CFBundleIconFile": "Icon", "NSHighResolutionCapable": true,
        ]
        words.write(to: contents.appendingPathComponent("Info.plist"), atomically: true)
        print(run("/usr/bin/codesign", ["-f", "-s", "-", tile(name).path]))
        run("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister", ["-f", tile(name).path])
    }
}

func ask(_ name: String, _ what: String) {
    DistributedNotificationCenter.default().postNotificationName(.init("me.niihuel.reference-mac." + name), object: what, userInfo: nil, deliverImmediately: true)
}

// Reads where the items of the Dock are as often as it answers, while something else goes on.
final class DockSampler: @unchecked Sendable {
    private let lock = NSLock()
    private var ends = false
    private var lines: [String] = []

    init(_ items: [AXUIElement], since began: Double) {
        Thread.detachNewThread { [self] in
            while true {
                lock.lock()
                let over = ends
                lock.unlock()
                if over { break }
                let start = ProcessInfo.processInfo.systemUptime - began
                let pointer = CGEvent(source: nil)?.location ?? .zero
                let frames = items.map { "\(numbers(place(of: $0)))" }.joined(separator: " ")
                let end = ProcessInfo.processInfo.systemUptime - began
                lock.lock()
                lines.append(String(format: "%.4f %.4f pointer %.1f %.1f ", start, end, pointer.x, pointer.y) + frames)
                lock.unlock()
                usleep(3_000)
            }
        }
    }

    func end() -> [String] {
        lock.lock()
        defer { lock.unlock() }
        ends = true
        return lines
    }
}

extension Recorder {
    var isDark: Bool { folder.lastPathComponent == "dark" }

    // Far from the Dock at any side.
    var away: CGPoint { CGPoint(x: 480, y: 250) }

    func dockElement() -> AXUIElement? {
        NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.dock").first.map { AXUIElementCreateApplication($0.processIdentifier) }
    }

    func dockItems() -> [AXUIElement] {
        guard let dock = dockElement(), let lists = attribute(dock, kAXChildrenAttribute as String) as? [AXUIElement] else { return [] }
        return lists.flatMap { attribute($0, kAXChildrenAttribute as String) as? [AXUIElement] ?? [] }
    }

    func dockItem(_ name: String) -> CGRect {
        dockItems().first { words($0, kAXTitleAttribute as String) == name || words($0, kAXSubroleAttribute as String) == name }.map { place(of: $0) } ?? .zero
    }

    func describeDock() -> [String] {
        let items = dockItems().map { item in
            "\(words(item, kAXSubroleAttribute as String)) \(words(item, kAXTitleAttribute as String)) \(numbers(place(of: item))) running \(words(item, "AXIsApplicationRunning")) label \(words(item, "AXStatusLabel"))"
        }
        let lists = dockElement().flatMap { attribute($0, kAXChildrenAttribute as String) as? [AXUIElement] } ?? []
        return lists.map { "list \(numbers(place(of: $0))) \(words($0, kAXOrientationAttribute as String))" } + items + windowsOfTheDock()
    }

    func windowsOfTheDock() -> [String] {
        let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        return windows.filter { ["Dock", "Notification Center", "NotificationCenter", "WidgetKit"].contains($0[kCGWindowOwnerName as String] as? String ?? "") }.map { window in
            "window \(window[kCGWindowOwnerName as String] ?? "") \(window[kCGWindowName as String] ?? "") level \(window[kCGWindowLayer as String] ?? "") alpha \(window[kCGWindowAlpha as String] ?? "") \(window[kCGWindowBounds as String] ?? "")"
                .replacingOccurrences(of: "\n", with: "")
        }
    }

    // Puts the Dock as it is asked for, which it only reads as it starts.
    func setDock(_ settings: [String: Any] = [:], applications: [String] = tileColors.map(\.0), folderAs shows: Int = 0) async {
        let item = { (url: URL) -> [String: Any] in ["tile-data": ["file-data": ["_CFURLString": url.absoluteString, "_CFURLStringType": 15]], "tile-type": "file-tile"] }
        var all: [String: Any] = [
            "persistent-apps": applications.map { item(tile($0)) }, "persistent-others": [], "recent-apps": [], "show-recents": false, "tilesize": 64, "largesize": 128,
            "magnification": false, "orientation": "bottom", "autohide": false, "mineffect": "genie", "minimize-to-application": false, "launchanim": true,
            "show-process-indicators": true, "mru-spaces": false,
        ]
        if shows > 0 {
            let files = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Papers")
            try? FileManager.default.createDirectory(at: files, withIntermediateDirectories: true)
            for index in 1...9 { try? "Paper \(index)".write(to: files.appendingPathComponent("Paper \(index).txt"), atomically: true, encoding: .utf8) }
            all["persistent-others"] = [[
                "tile-data": ["file-data": ["_CFURLString": files.absoluteString, "_CFURLStringType": 15], "file-label": "Papers", "arrangement": 1, "displayas": 1, "showas": shows, "file-type": 2],
                "tile-type": "directory-tile",
            ] as [String: Any]]
        }
        all.merge(settings) { $1 }
        for (key, value) in all { CFPreferencesSetAppValue(key as CFString, value as CFPropertyList, "com.apple.dock" as CFString) }
        CFPreferencesAppSynchronize("com.apple.dock" as CFString)
        run("/usr/bin/killall", ["Dock"])
        for _ in 0..<40 {
            await pause(0.25)
            if dockItems().count >= applications.count { break }
        }
        await pause(1.5)
    }

    func prepareDock() async {
        makeTiles()
        lines = ["trusted \(AXIsProcessTrusted())", sharpen()]
        setSystemAppearance(dark: isDark)
        window.orderOut(nil)
        setWallpaper("gray", Color(.sRGB, white: 0.5))
        await play([.move(away, 0.1), .wait(0.5)], into: folder)
    }

    func open(_ name: String) { run("/usr/bin/open", ["-g", tile(name).path]) }

    // A video, and where the items were meanwhile.
    func recordDock(_ name: String, _ seconds: Int, _ action: () async -> Void) async {
        let items = dockItems()
        var sampler: DockSampler?
        var samples: [String] = []
        await record(name, seconds) {
            sampler = DockSampler(items, since: began)
            await action()
            samples = sampler?.end() ?? []
        }
        try? samples.joined(separator: "\n").write(to: folder.appendingPathComponent(name + "-items.txt"), atomically: true, encoding: .utf8)
    }

    // MARK: Scenes

    func dock() async {
        await prepareDock()
        await setDock()
        open("Red")
        open("White")
        await pause(2)
        ask("Red", "badge 3")
        ask("White", "badge 1,280")
        await pause(1)
        var all = lines + ["at 64"] + describeDock()
        let wallpapers: [(String, AnyView)] = [
            ("gray", AnyView(Color(.sRGB, white: 0.5))), ("black", AnyView(Color.black)), ("white", AnyView(Color.white)), ("stripes", AnyView(Stripes())),
            ("blue", AnyView(Color(.sRGB, red: 0.1, green: 0.3, blue: 0.9))),
            ("half", AnyView(HStack(spacing: 0) { Color.black; Color.white })),
        ]
        for (name, wallpaper) in wallpapers {
            setWallpaper(name, wallpaper)
            await pause(1.5)
            await play([.still("dock-\(name)")], into: folder)
        }
        setWallpaper("gray", Color(.sRGB, white: 0.5))
        for side in isDark ? [] : [16, 32, 48, 80, 96, 128] {
            await setDock(["tilesize": side], folderAs: 1)
            all += ["at \(side)"] + describeDock()
            await play([.still("dock-size-\(side)")], into: folder)
        }
        ask("Red", "quit")
        ask("White", "quit")
        lines = all
        save("dock")
    }

    func dockPointer() async {
        await prepareDock()
        await setDock(folderAs: 1)
        var all = lines + describeDock()
        for name in ["Red", "White", "Papers", "AXTrashDockItem"] {
            let rect = dockItem(name)
            await play([.move(middle(rect), 0.2), .wait(0.6), .still("dockpointer-\(name)-hover"), .down, .wait(0.15), .still("dockpointer-\(name)-press"), .move(away, 0.2), .up, .wait(0.3)], into: folder)
            all += [name] + windowsOfTheDock()
        }
        let from = dockItem("Red"), to = dockItem("Black")
        await recordDock("dockpointer-labels", 4) {
            await play([.move(CGPoint(x: from.midX, y: from.minY - 120), 0.1), .wait(0.3), .move(middle(from), 0.1), .wait(0.5), .move(middle(to), 0.8), .wait(0.4), .move(CGPoint(x: to.midX, y: to.minY - 120), 0.1), .wait(0.6)], into: folder)
        }
        for (small, large) in isDark ? [(48, 96)] : [(48, 96), (64, 128), (32, 128)] {
            await setDock(["tilesize": small, "largesize": large, "magnification": true], folderAs: 1)
            let name = "dockmagnify-\(small)-\(large)"
            all += [name] + describeDock()
            let first = dockItem("Red"), last = dockItem("Black"), green = dockItem("Green")
            let y = first.midY
            let items = dockItems()
            // Still at each place, to know the size of each item by how far the pointer is.
            var x = first.minX - 60
            while x <= last.maxX + 20 {
                await play([.move(CGPoint(x: x, y: y), 0.02), .wait(0.12)], into: folder)
                all.append("pointer \(x) \(y) " + items.map { "\(numbers(place(of: $0)))" }.joined(separator: " "))
                x += small == 48 ? 4 : 16
            }
            for height in stride(from: y + 20, through: first.minY - 140, by: -10) {
                await play([.move(CGPoint(x: green.midX, y: height), 0.02), .wait(0.25)], into: folder)
                all.append("height \(green.midX) \(height) " + items.map { "\(numbers(place(of: $0)))" }.joined(separator: " "))
            }
            await play([.move(away, 0.1), .wait(0.5), .move(middle(green), 0.2), .wait(0.6), .still(name), .move(away, 0.1), .wait(0.5)], into: folder)
            await recordDock(name + "-motion", 6) {
                let above = CGPoint(x: green.midX, y: first.minY - 160)
                await play([.move(above, 0.1), .wait(0.5), .move(middle(green), 0.05), .wait(0.8), .move(above, 0.05), .wait(0.8), .move(middle(green), 0.05), .wait(0.5), .move(middle(last), 0.5), .wait(0.3), .move(away, 0.1), .wait(0.6)], into: folder)
            }
        }
        lines = all
        save("dockpointer")
    }

    func dockMotion() async {
        await prepareDock()
        await setDock()
        await recordDock("dock-launch", 7) {
            await pause(0.3)
            await play([.move(middle(dockItem("Green")), 0.1), .wait(0.1), .down, .wait(0.05), .up, .move(away, 0.1)], into: folder)
            await pause(5)
        }
        for kind in ["informational", "critical"] {
            await recordDock("dock-attention-\(kind)", 5) {
                NSApp.activate(ignoringOtherApps: true)
                await pause(0.3)
                ask("Green", "attention \(kind)")
                await pause(4)
            }
        }
        for effect in ["genie", "scale"] {
            await setDock(["mineffect": effect])
            ask("Green", "window")
            await pause(1)
            await recordDock("dock-minimize-\(effect)", 6) {
                ask("Green", "minimize")
                await pause(2)
                await play([.still("dock-minimized-\(effect)")], into: folder)
                log("minimized\n" + describeDock().joined(separator: "\n"))
                ask("Green", "restore")
                await pause(2)
            }
            ask("Green", "close")
        }
        // One that is not kept there comes and goes with its application.
        await setDock(applications: ["Red", "Blue", "White"])
        await recordDock("dock-come-and-go", 7) {
            ask("Green", "quit")
            await pause(2)
            open("Black")
            await pause(2)
            ask("Black", "quit")
            await pause(1.5)
        }
        await setDock(["autohide": true])
        await recordDock("dock-hide", 6) {
            let bottom = NSScreen.screens[0].frame.height - 1
            await play([.move(CGPoint(x: 500, y: bottom - 200), 0.1), .wait(0.5), .move(CGPoint(x: 500, y: bottom), 0.1), .wait(1.5), .move(CGPoint(x: 500, y: bottom - 300), 0.1), .wait(1.5)], into: folder)
        }
    }

    // Few items, so that every size fits.
    func dockSizes() async {
        await prepareDock()
        var all = lines
        for side in stride(from: 16, through: 128, by: 4) {
            await setDock(["tilesize": side], applications: ["Blue"])
            all += ["at \(side)"] + describeDock()
            await play([.still("docksize-\(side)")], into: folder)
        }
        lines = all
        save("docksizes")
    }

    func dockBounce() async {
        await prepareDock()
        await setDock()
        await recordDock("dockbounce-launch", 9) {
            await pause(0.3)
            await play([.move(middle(dockItem("Gray")), 0.1), .wait(0.1), .down, .wait(0.05), .up, .move(away, 0.1)], into: folder)
            await pause(7)
        }
        open("Green")
        await pause(2)
        for kind in ["informational", "critical"] {
            run("/usr/bin/open", ["-a", "Finder"])
            await pause(1)
            await recordDock("dockbounce-\(kind)", 6) {
                ask("Green", "attention \(kind)")
                await pause(5)
            }
        }
        ask("Green", "quit")
        ask("Gray", "quit")
    }

    func dockMenus() async {
        await prepareDock()
        await setDock(["show-recents": true], folderAs: 1)
        open("Green")
        await pause(2)
        ask("Green", "window")
        await pause(1)
        var all = lines + describeDock()
        for name in ["Red", "Green", "AXSeparatorDockItem", "Papers", "AXTrashDockItem"] {
            let rect = dockItem(name)
            await play([.move(middle(rect), 0.2), .wait(0.4), .secondary, .wait(0.9), .still("dockmenu-\(name)")], into: folder)
            all += [name] + (dockElement().map { shown(in: $0) } ?? []).filter { $0.role.contains("Menu") }.map(\.line)
            await play([.move(away, 0.1), .down, .wait(0.05), .up, .wait(0.5)], into: folder)
        }
        await recordDock("dockmenu-motion", 4) {
            await play([.move(middle(dockItem("Green")), 0.2), .wait(0.4), .secondary, .wait(1), .move(away, 0.1), .down, .wait(0.05), .up, .wait(0.7)], into: folder)
        }
        ask("Green", "quit")
        lines = all
        save("dockmenus")
    }

    func dockStacks() async {
        await prepareDock()
        var all = lines
        for (shows, name) in [(1, "fan"), (2, "grid"), (3, "list")] {
            await setDock(folderAs: shows)
            let press = [Step.move(middle(dockItem("Papers")), 0.2), .wait(0.3), .down, .wait(0.05), .up]
            await play(press + [.wait(1.2), .still("dockstack-\(name)")], into: folder)
            all += [name] + (dockElement().map { shown(in: $0) } ?? []).map(\.line) + windowsOfTheDock()
            await play([.move(away, 0.1), .down, .wait(0.05), .up, .wait(0.8)], into: folder)
            await recordDock("dockstack-\(name)-motion", 5) {
                await play(press + [.wait(1.5), .move(away, 0.1), .down, .wait(0.05), .up, .wait(1)], into: folder)
            }
        }
        lines = all
        save("dockstacks")
    }

    func dockDrag() async {
        await prepareDock()
        await setDock()
        let red = dockItem("Red"), blue = dockItem("Blue"), black = dockItem("Black")
        await recordDock("dock-reorder", 6) {
            await play([.move(middle(red), 0.1), .wait(0.2), .down, .wait(0.1), .move(middle(blue), 0.6), .wait(0.6), .still("dock-reorder"), .move(middle(black), 0.5), .wait(0.5), .up, .wait(1)], into: folder)
        }
        await recordDock("dock-drag-out", 7) {
            await play([.move(middle(dockItem("Green")), 0.1), .wait(0.2), .down, .wait(0.1), .move(CGPoint(x: blue.midX, y: blue.minY - 260), 0.6), .wait(2), .still("dock-drag-out"), .up, .wait(1.5)], into: folder)
        }
        await recordDock("dock-drag-back", 6) {
            await play([.move(middle(dockItem("White")), 0.1), .wait(0.2), .down, .wait(0.1), .move(CGPoint(x: blue.midX, y: blue.minY - 260), 0.5), .wait(0.4), .move(middle(blue), 0.5), .wait(0.5), .up, .wait(1)], into: folder)
        }
        lines = describeDock()
        save("dockdrag")
    }

    // The separator sets the size, and an item leaves once it is far enough.
    func dockResize() async {
        await prepareDock()
        await setDock(["tilesize": 48], applications: ["Blue", "Red"])
        let separator = middle(dockItem("AXSeparatorDockItem"))
        await recordDock("dock-resize", 8) {
            await play([.move(separator, 0.1), .wait(0.5), .still("dock-resize-hover"), .down, .wait(0.1), .move(CGPoint(x: separator.x, y: separator.y - 60), 1.5), .wait(0.3), .move(CGPoint(x: separator.x, y: separator.y + 20), 1.5), .wait(0.3), .move(CGPoint(x: separator.x + 80, y: separator.y + 20), 0.5), .wait(0.3), .up, .wait(0.5)], into: folder)
        }
        await setDock()
        let green = middle(dockItem("Green"))
        for (name, height) in [("remove", 320.0), ("keep", 90.0)] {
            await recordDock("dock-\(name)", 8) {
                await play([.move(green, 0.1), .wait(0.2), .down, .wait(0.1), .move(CGPoint(x: green.x, y: green.y - height), 4), .wait(0.5), .still("dock-\(name)"), .up, .wait(1.5)], into: folder)
            }
        }
        lines = describeDock()
        save("dockresize")
    }

    func dockSides() async {
        await prepareDock()
        var all = lines
        open("Green")
        for side in ["left", "right"] {
            await setDock(["orientation": side, "magnification": true, "largesize": 96], folderAs: 1)
            all += [side] + describeDock()
            await play([.still("dock-\(side)"), .move(middle(dockItem("Blue")), 0.2), .wait(0.6), .still("dock-\(side)-hover"), .secondary, .wait(0.8), .still("dock-\(side)-menu"), .move(CGPoint(x: 500, y: 300), 0.1), .down, .wait(0.05), .up, .wait(0.4)], into: folder)
        }
        ask("Green", "quit")
        await setDock()
        lines = all
        save("docksides")
    }

    // What each key does once the keyboard is in the Dock.
    func dockFocus() async {
        await prepareDock()
        await setDock(["show-recents": true], folderAs: 1)
        open("Green")
        await pause(2)
        var all = lines + describeDock()
        func state(_ name: String) {
            let selected = dockElement().flatMap { attribute($0, kAXChildrenAttribute as String) as? [AXUIElement] }?.first
                .flatMap { attribute($0, kAXSelectedChildrenAttribute as String) as? [AXUIElement] } ?? []
            all += ["\(name): " + selected.map { "\(words($0, kAXTitleAttribute as String)) \(words($0, kAXSubroleAttribute as String)) \(numbers(place(of: $0)))" }.joined(separator: ", ")]
        }
        let steps: [(String, CGKeyCode, CGEventFlags)] = [
            ("focus", 99, [.maskControl, .maskSecondaryFn]), ("right", 124, []), ("right-again", 124, []), ("left", 123, []), ("up-menu", 126, []), ("menu-down", 125, []),
            ("escape-menu", 53, []), ("letter-w", 13, []), ("end", 119, []), ("home", 115, []), ("left-at-start", 123, []), ("down", 125, []), ("option-right", 124, .maskAlternate),
            ("tab", 48, []), ("escape", 53, []),
        ]
        await recordDock("dockfocus-motion", 22) {
            for (name, key, flags) in steps {
                press(key: key, flags)
                await pause(0.7)
                await play([.still("dockfocus-\(name)")], into: folder)
                state(name)
            }
        }
        // The items themselves, where the shortcut is not to be had.
        if let list = dockElement().flatMap({ attribute($0, kAXChildrenAttribute as String) as? [AXUIElement] })?.first {
            let item = dockItems()[2]
            all.append("select \(AXUIElementSetAttributeValue(list, kAXSelectedChildrenAttribute as CFString, [item] as CFArray).rawValue) focus \(AXUIElementSetAttributeValue(item, kAXFocusedAttribute as CFString, kCFBooleanTrue).rawValue)")
            await pause(0.7)
            await play([.still("dockfocus-selected")], into: folder)
            state("selected")
        }
        press(key: 53)
        // Over stripes, and what Return does to one and to a folder.
        setWallpaper("stripes", Stripes())
        await pause(1.5)
        press(key: 99, [.maskControl, .maskSecondaryFn])
        await pause(0.5)
        press(key: 124)
        await pause(0.7)
        await play([.still("dockfocus-stripes")], into: folder)
        press(key: 36)
        await pause(1.5)
        await play([.still("dockfocus-return")], into: folder)
        state("return")
        setWallpaper("gray", Color(.sRGB, white: 0.5))
        press(key: 99, [.maskControl, .maskSecondaryFn])
        await pause(0.5)
        type("Pap")
        await pause(0.7)
        state("letters")
        press(key: 36)
        await pause(1.5)
        await play([.still("dockfocus-stack")], into: folder)
        press(key: 53)
        press(key: 53)
        for name in ["Green", "Red"] { ask(name, "quit") }
        lines = all
        save("dockfocus")
    }

    // Each key on its own, as the keyboard leaves the Dock after some of them.
    func dockKeys() async { await testKeys(isSecond: false) }

    // What the first ones left open: letters with more time, pages from every place, and the ones that move.
    func dockKeysMore() async { await testKeys(isSecond: true) }

    private func testKeys(isSecond: Bool) async {
        await prepareDock()
        var all = lines
        func selected() -> String {
            let found = dockElement().flatMap { attribute($0, kAXChildrenAttribute as String) as? [AXUIElement] }?.first
                .flatMap { attribute($0, kAXSelectedChildrenAttribute as String) as? [AXUIElement] } ?? []
            return found.isEmpty ? "none" : found.map { words($0, kAXTitleAttribute as String) }.joined(separator: ", ")
        }
        func test(_ name: String, _ keys: [(CGKeyCode, CGEventFlags)], every time: Double = 0.45) async {
            press(key: 99, [.maskControl, .maskSecondaryFn])
            await pause(0.5)
            var states = [selected()]
            for (key, flags) in keys {
                press(key: key, flags)
                await pause(time)
                states.append(selected())
            }
            await pause(0.5)
            states.append(selected())
            all.append("key \(name): " + states.joined(separator: " > ") + " front \(NSWorkspace.shared.frontmostApplication?.localizedName ?? "")")
            await play([.still("dockkeys-\(name)")], into: folder)
            for _ in 0..<2 { press(key: 53); await pause(0.25) }
        }
        let fn = CGEventFlags.maskSecondaryFn
        let right = (CGKeyCode(124), CGEventFlags()), left = (CGKeyCode(123), CGEventFlags()), down = (CGKeyCode(125), CGEventFlags()), up = (CGKeyCode(126), CGEventFlags())
        if isSecond {
            await setDock(["show-recents": false, "orientation": "bottom"], folderAs: 1)
            open("Green")
            await pause(1.5)
            func order() { all.append("order: " + describeDock().compactMap { $0.contains("DockItem") ? $0.split(separator: " ").dropFirst().first.map(String.init) : nil }.joined(separator: " ")) }
            let home = (CGKeyCode(115), fn), end = (CGKeyCode(119), fn), pageDown = (CGKeyCode(121), fn), pageUp = (CGKeyCode(116), fn)
            let g = (CGKeyCode(5), CGEventFlags()), b = (CGKeyCode(11), CGEventFlags()), w = (CGKeyCode(13), CGEventFlags()), pa = [(CGKeyCode(35), CGEventFlags()), (CGKeyCode(0), CGEventFlags())]
            order()
            for (name, keys, time) in [("g", [home, g], 1.6), ("b", [home, b], 3), ("bl", [home, b, (37, [])], 1.0), ("bb", [home, b, b], 1.6), ("gw", [home, g, w], 1.6), ("pa", [home] + pa, 0.15),
                                       ("pa-slow", [home] + pa, 1.6), ("w", [home, w], 1.6), ("moved-g", [home, right, g], 1.6)] as [(String, [(CGKeyCode, CGEventFlags)], Double)] {
                await test("letters-\(name)", keys, every: time)
                await pause(1)
            }
            await test("pages-down", [home, pageDown, pageDown, pageDown])
            await test("pages-up", [end, pageUp, pageUp, pageUp, pageUp])
            await test("page-middle", [home, right, right, right, pageUp, end, left, pageUp])
            await test("command-left", [end, (123, .maskCommand), (123, .maskCommand)])
            await test("shift-right", [home, (124, .maskShift)])
            for (name, keys) in [("move-right", [home, right, (124, .maskAlternate)]), ("move-left", [(123, .maskAlternate), (123, .maskAlternate), (123, .maskAlternate)]),
                                 ("move-first", [home, (124, .maskAlternate)]), ("move-over", [end, left, left, (124, .maskAlternate), (124, .maskAlternate)]), ("move-folder", [end, left, (123, .maskAlternate), (124, .maskAlternate)])] as [(String, [(CGKeyCode, CGEventFlags)])] {
                await test(name, keys)
                order()
            }
            await test("menu-slow", [home, right, up], every: 1.5)
            await test("return-menu", [home, right, right, up, (53, [])], every: 1)
        }
        for (edge, name) in isSecond ? [] : [("bottom", "bottom"), ("left", "left")] {
            await setDock(["show-recents": false, "orientation": edge], folderAs: 1)
            open("Green")
            await pause(1.5)
            all += describeDock()
            let next = edge == "bottom" ? right : down, last = edge == "bottom" ? left : up
            await test("\(name)-end", [next, (119, fn)])
            await test("\(name)-home", [next, next, (115, fn)])
            await test("\(name)-before-first", [last])
            await test("\(name)-after-last", [last, next])
            await test("\(name)-across", [next, edge == "bottom" ? down : left])
            await test("\(name)-menu", [next, edge == "bottom" ? up : right])
            guard edge == "bottom" else { continue }
            await test("end-right", [(119, fn), right])
            await test("menu-escape", [right, up, (53, []), right])
            await test("menu-down", [right, up, down, down])
            await test("tab", [right, (48, [])])
            await test("shift-tab", [right, right, (48, .maskShift)])
            await test("option-right", [right, (124, .maskAlternate)])
            await test("command-right", [right, (124, .maskCommand)])
            await test("control-right", [right, (124, .maskControl)])
            await test("page-down", [right, (121, fn)])
            await test("page-up", [right, right, (116, fn)])
            await test("delete", [right, (51, [])])
            await test("letter-b", [(11, [])])
            await test("letters-pa", [(35, []), (0, [])], every: 0.12)
            await test("letters-slow", [(11, []), (5, [])], every: 1.6)
            await test("letter-z", [right, (6, [])])
            await test("escape", [right, (53, [])])
            await test("space", [right, (49, [])])
            ask("Red", "quit")
            await pause(1)
            await test("enter", [right, (76, [])])
            ask("Red", "quit")
            await pause(1)
            await test("return", [right, (36, [])])
            ask("Red", "quit")
            await pause(1)
            await test("command-return", [right, (36, .maskCommand)])
            await test("option-return", [right, (36, .maskAlternate)])
        }
        await setDock(["orientation": "bottom"])
        for name in ["Green", "Red"] { ask(name, "quit") }
        lines = all
        save(isSecond ? "dockkeysmore" : "dockkeys")
    }

    // Applications that are not kept in the Dock, as they open, quit and are dragged.
    func dockRecents() async {
        await prepareDock()
        await setDock(["show-recents": true], applications: ["Red", "Blue"])
        var all = lines + ["start"] + describeDock()
        func drag(_ name: String, _ item: String, to target: CGPoint) async {
            guard dockItems().contains(where: { words($0, kAXTitleAttribute as String) == item }) else { all.append("\(name): no \(item)"); return }
            await recordDock("dockrecents-\(name)", 5) {
                await play([.move(middle(dockItem(item)), 0.1), .wait(0.3), .down, .wait(0.1), .move(target, 1), .wait(0.6), .still("dockrecents-\(name)"), .up, .wait(1.2)], into: folder)
            }
            all += [name] + describeDock()
            await play([.move(away, 0.1)], into: folder)
        }
        for name in ["Green", "White", "Black", "Gray"] {
            open(name)
            await pause(3)
            all += ["open \(name)"] + describeDock()
        }
        await drag("keep", "Gray", to: middle(dockItem("Blue")))
        await drag("within", "Black", to: middle(dockItem("Green")))
        await drag("out", "White", to: CGPoint(x: 512, y: 400))
        // One that runs and is kept, out of the Dock.
        await drag("unkeep-running", "Gray", to: CGPoint(x: 512, y: 400))
        await drag("unkeep-over", "Red", to: middle(dockItem("Green")))
        for name in ["Green", "White", "Black", "Gray"] {
            ask(name, "quit")
            await pause(2.5)
            all += ["quit \(name)"] + describeDock()
        }
        lines = all
        save("dockrecents")
    }

    // How long it waits to come and to leave: one item only, so that it is read often, for pointers that come in several ways.
    func dockHide() async {
        await prepareDock()
        await setDock(["autohide": true])
        let bottom = NSScreen.screens[0].frame.height - 1
        let high = CGPoint(x: 500, y: bottom - 250), edge = CGPoint(x: 500, y: bottom)
        let item = [dockItems()[2]]
        func timed(_ name: String, _ steps: [Step]) async {
            await play([.move(high, 0.1), .wait(1.5)], into: folder)
            var samples: [String] = []
            await record(name, 5) {
                let sampler = DockSampler(item, since: began)
                await play(steps, into: folder)
                samples = sampler.end()
            }
            try? samples.joined(separator: "\n").write(to: folder.appendingPathComponent(name + "-items.txt"), atomically: true, encoding: .utf8)
        }
        for turn in 0..<3 { await timed("dockhide-\(turn)", [.move(edge, 0.05), .wait(1.3), .move(high, 0.05), .wait(1)]) }
        await timed("dockhide-slow", [.move(edge, 1), .wait(1.3), .move(high, 1), .wait(1)])
        // A point over the edge, and beside where the Dock will be.
        await timed("dockhide-near", [.move(CGPoint(x: 500, y: bottom - 2), 0.05), .wait(1), .move(CGPoint(x: 500, y: bottom - 1), 0.02), .wait(1), .move(edge, 0.02), .wait(1)])
        await timed("dockhide-beside", [.move(CGPoint(x: 60, y: bottom), 0.1), .wait(1.3), .move(high, 0.05), .wait(1)])
        // It leaves before it came, and comes back while it leaves.
        await timed("dockhide-brief", [.move(edge, 0.05), .wait(0.1), .move(high, 0.05), .wait(1.5)])
        await timed("dockhide-back", [.move(edge, 0.05), .wait(1.3), .move(high, 0.05), .wait(0.1), .move(edge, 0.05), .wait(1)])
        // How far over the glass it stays.
        await timed("dockhide-over", [.move(edge, 0.05), .wait(1), .move(CGPoint(x: 500, y: bottom - 110), 2), .wait(0.8)])
        await setDock()
    }
}
