// Opens the system's own applications, in light and dark, and keeps what they look like and where each of their parts
// is, for the applications of a desktop made with this kit to match them. run.sh beside it runs it.

import AppKit
import CoreText

let output = URL(fileURLWithPath: CommandLine.arguments[1])
let samples = URL(fileURLWithPath: CommandLine.arguments[2])
let only = CommandLine.arguments.count > 3 ? Set(CommandLine.arguments[3].split(separator: ",").map(String.init)) : []
var folder = output

func wait(_ seconds: Double) { RunLoop.current.run(until: Date(timeIntervalSinceNow: seconds)) }

@discardableResult func run(_ path: String, _ arguments: String...) -> String {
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

// MARK: - The display

func addDisplay() -> CGVirtualDisplay? {
    let descriptor = CGVirtualDisplayDescriptor()
    descriptor.queue = .main
    descriptor.name = "Reference"
    descriptor.maxPixelsWide = 2880
    descriptor.maxPixelsHigh = 1800
    descriptor.sizeInMillimeters = CGSize(width: 344, height: 215)
    descriptor.productID = 1
    descriptor.vendorID = 0x1234
    descriptor.serialNum = 1
    guard let display = CGVirtualDisplay(descriptor: descriptor) else { return nil }
    let settings = CGVirtualDisplaySettings()
    settings.hiDPI = 1
    settings.modes = [CGVirtualDisplayMode(width: 1440, height: 900, refreshRate: 60)]
    guard display.apply(settings) else { return nil }
    wait(2)
    let options = [kCGDisplayShowDuplicateLowResolutionModes as String: true] as CFDictionary
    let modes = CGDisplayCopyAllDisplayModes(display.displayID, options) as? [CGDisplayMode] ?? []
    print("virtual", modes.map { "\($0.width)x\($0.height) of \($0.pixelWidth)" })
    if let sharp = modes.first(where: { $0.width == 1440 && $0.pixelWidth == 2880 }) { CGDisplaySetDisplayMode(display.displayID, sharp, nil) }
    // The first one is where its origin is.
    let old = CGMainDisplayID()
    var configuration: CGDisplayConfigRef?
    CGBeginDisplayConfiguration(&configuration)
    CGConfigureDisplayOrigin(configuration, display.displayID, 0, 0)
    CGConfigureDisplayOrigin(configuration, old, 1440, 0)
    print("configured", CGCompleteDisplayConfiguration(configuration, .forSession).rawValue)
    wait(2)
    return display
}

// MARK: - Hands

let keys: [String: CGKeyCode] = [
    "1": 18, "2": 19, "3": 20, "4": 21, "5": 23, "a": 0, "f": 3, "i": 34, "n": 45, "q": 12, "t": 17, "w": 13, "s": 1, "space": 49, "escape": 53, "return": 36, "right": 124, "down": 125, "delete": 51,
]

func press(_ key: String, _ flags: CGEventFlags = []) {
    for down in [true, false] {
        let event = CGEvent(keyboardEventSource: nil, virtualKey: keys[key]!, keyDown: down)
        event?.flags = flags
        event?.post(tap: .cghidEventTap)
        usleep(40_000)
    }
}

func type(_ text: String) {
    for character in text {
        for down in [true, false] {
            let event = CGEvent(keyboardEventSource: nil, virtualKey: 0, keyDown: down)
            let units = Array(String(character).utf16)
            event?.keyboardSetUnicodeString(stringLength: units.count, unicodeString: units)
            event?.post(tap: .cghidEventTap)
            usleep(25_000)
        }
    }
}

func move(_ point: CGPoint) {
    let start = CGEvent(source: nil)?.location ?? .zero
    for index in 1...12 {
        let part = CGFloat(index) / 12
        let at = CGPoint(x: start.x + (point.x - start.x) * part, y: start.y + (point.y - start.y) * part)
        CGEvent(mouseEventSource: nil, mouseType: .mouseMoved, mouseCursorPosition: at, mouseButton: .left)?.post(tap: .cghidEventTap)
        usleep(12_000)
    }
}

func click(_ point: CGPoint, secondary: Bool = false) {
    move(point)
    for type in secondary ? [CGEventType.rightMouseDown, .rightMouseUp] : [.leftMouseDown, .leftMouseUp] {
        let event = CGEvent(mouseEventSource: nil, mouseType: type, mouseCursorPosition: point, mouseButton: secondary ? .right : .left)
        event?.setIntegerValueField(.mouseEventClickState, value: 1)
        event?.post(tap: .cghidEventTap)
        usleep(60_000)
    }
}

// MARK: - What an application shows

func attribute(_ element: AXUIElement, _ name: String) -> CFTypeRef? {
    var result: CFTypeRef?
    return AXUIElementCopyAttributeValue(element, name as CFString, &result) == .success ? result : nil
}

func words(_ element: AXUIElement, _ name: String) -> String {
    guard let found = attribute(element, name) else { return "" }
    return String(((found as? String) ?? (found as? NSNumber)?.stringValue ?? "").prefix(80)).replacingOccurrences(of: "\n", with: "⏎")
}

func place(of element: AXUIElement) -> CGRect {
    var origin = CGPoint.zero
    var size = CGSize.zero
    if let found = attribute(element, kAXPositionAttribute) { AXValueGetValue(found as! AXValue, .cgPoint, &origin) }
    if let found = attribute(element, kAXSizeAttribute) { AXValueGetValue(found as! AXValue, .cgSize, &size) }
    return CGRect(origin: origin, size: size)
}

struct Part {
    var element: AXUIElement
    var role: String
    var name: String
    var frame: CGRect
    var line: String
}

func parts(in element: AXUIElement, from origin: CGPoint, _ depth: Int = 0) -> [Part] {
    guard depth < 22 else { return [] }
    let role = words(element, kAXRoleAttribute)
    let name = [kAXTitleAttribute, kAXDescriptionAttribute, "AXIdentifier", kAXSubroleAttribute].map { words(element, $0) }.filter { !$0.isEmpty }.joined(separator: " | ")
    let frame = place(of: element)
    let at = [frame.minX - origin.x, frame.minY - origin.y, frame.width, frame.height].map { String(format: "%g", (Double($0) * 100).rounded() / 100) }.joined(separator: " ")
    let value = words(element, kAXValueAttribute)
    var result = [Part(element: element, role: role, name: name, frame: frame, line: String(repeating: "  ", count: depth) + "\(role) [\(at)] \(name)\(value.isEmpty ? "" : " = \(value)")")]
    for child in (attribute(element, kAXChildrenAttribute) as? [AXUIElement] ?? []).prefix(60) { result += parts(in: child, from: origin, depth + 1) }
    return result
}

final class App {
    let identifier: String
    init(_ identifier: String) { self.identifier = identifier }

    var process: NSRunningApplication? { NSRunningApplication.runningApplications(withBundleIdentifier: identifier).first }

    var element: AXUIElement? { process.map { AXUIElementCreateApplication($0.processIdentifier) } }

    var windows: [AXUIElement] { element.flatMap { attribute($0, kAXWindowsAttribute) as? [AXUIElement] } ?? [] }

    var front: AXUIElement? { element.flatMap { attribute($0, kAXFocusedWindowAttribute) }.map { $0 as! AXUIElement } ?? windows.first }

    func open(_ files: String..., seconds: Double = 3) {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/open")
        process.arguments = ["-b", identifier] + files
        try? process.run()
        process.waitUntilExit()
        wait(seconds)
        self.process?.activate()
        wait(0.5)
    }

    // Nil keeps its own size.
    func put(_ size: CGSize?) {
        guard let front else { return print("\(identifier) has no window") }
        print("\(identifier) opens at \(place(of: front))")
        if var size { AXUIElementSetAttributeValue(front, kAXSizeAttribute as CFString, AXValueCreate(.cgSize, &size)!) }
        var origin = CGPoint(x: 200, y: 90)
        AXUIElementSetAttributeValue(front, kAXPositionAttribute as CFString, AXValueCreate(.cgPoint, &origin)!)
        wait(0.8)
    }

    func part(_ role: String, _ name: String) -> Part? {
        guard let front else { return nil }
        return parts(in: front, from: .zero).first { $0.role == role && $0.name.contains(name) }
    }

    func quit() {
        process?.terminate()
        wait(1)
        process?.forceTerminate()
        wait(0.3)
    }

    // The screen, each window alone, and where its parts are.
    func keep(_ name: String, rest: Bool = true) {
        if rest { move(CGPoint(x: 1300, y: 860)) }
        wait(0.5)
        run("/usr/sbin/screencapture", "-x", "-m", folder.appendingPathComponent(name + "-screen.png").path)
        guard let process else { return print("\(name): it does not run") }
        let all = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        var lines = [String]()
        for (index, window) in all.filter({ $0[kCGWindowOwnerPID as String] as? Int32 == process.processIdentifier }).enumerated() {
            let bounds = (window[kCGWindowBounds as String] as? NSDictionary).flatMap { CGRect(dictionaryRepresentation: $0) } ?? .zero
            lines.append("# window \(index) layer \(window[kCGWindowLayer as String] ?? "") \(bounds) \(window[kCGWindowName as String] ?? "")")
            guard index < 3, bounds.width > 60, bounds.height > 30 else { continue }
            run("/usr/sbin/screencapture", "-x", "-o", "-l\(window[kCGWindowNumber as String] as? Int ?? 0)", folder.appendingPathComponent("\(name)-\(index).png").path)
        }
        for window in windows.prefix(3) { lines += parts(in: window, from: place(of: window).origin).map(\.line) }
        try? lines.joined(separator: "\n").write(to: folder.appendingPathComponent(name + ".txt"), atomically: true, encoding: .utf8)
        print("kept \(name), \(lines.count) parts")
    }
}

// MARK: - Scenes

func sample(_ name: String) -> String { samples.appendingPathComponent(name).path }

func finder() {
    let app = App("com.apple.finder")
    press("w", [.maskCommand, .maskAlternate])
    wait(0.5)
    app.open(samples.path)
    app.put(CGSize(width: 920, height: 560))
    for (key, name) in [("1", "icons"), ("2", "list"), ("3", "columns"), ("4", "gallery")] {
        press(key, .maskCommand)
        wait(1.2)
        if key == "3" || key == "4" { press("right"); wait(1.2) }
        app.keep("finder-\(name)")
    }
    press("1", .maskCommand)
    wait(1)
    if let item = app.part("AXImage", "Dunes") ?? app.part("AXTextField", "Dunes") {
        click(CGPoint(x: item.frame.midX, y: item.frame.midY))
        wait(0.5)
        app.keep("finder-selected")
        press("space")
        wait(1.5)
        app.keep("finder-quicklook")
        press("space")
        wait(0.8)
        press("i", .maskCommand)
        wait(1.5)
        app.keep("finder-info")
        press("w", .maskCommand)
        wait(0.6)
        click(CGPoint(x: item.frame.midX, y: item.frame.midY), secondary: true)
        wait(1)
        app.keep("finder-menu", rest: false)
        press("escape")
    }
    for name in ["Group", "Share", "Action", "View", "Search"] {
        guard let button = app.part("AXButton", name) ?? app.part("AXMenuButton", name) ?? app.part("AXPopUpButton", name) else { continue }
        move(CGPoint(x: button.frame.midX, y: button.frame.midY))
        app.keep("finder-hover-\(name)", rest: false)
        break
    }
    press("t", .maskCommand)
    wait(1)
    app.keep("finder-tabs")
    press("w", .maskCommand)
    press("f", .maskCommand)
    wait(1)
    app.keep("finder-search")
    press("escape")
    press("w", [.maskCommand, .maskAlternate])
    wait(0.5)
}

func preview() {
    let app = App("com.apple.Preview")
    app.open(sample("Snow.jpg"))
    app.keep("preview-own")
    app.put(CGSize(width: 1000, height: 660))
    app.keep("preview-picture")
    press("a", [.maskCommand, .maskShift])
    wait(1.2)
    app.keep("preview-markup")
    app.quit()
    app.open(sample("Dunes.jpg"), sample("Lake.jpg"), sample("Snow.jpg"))
    app.put(CGSize(width: 1000, height: 660))
    app.keep("preview-several")
    press("i", .maskCommand)
    wait(1.2)
    app.keep("preview-info")
    app.quit()
    app.open(sample("pages.pdf"))
    app.put(CGSize(width: 900, height: 720))
    press("2", [.maskCommand, .maskAlternate])
    wait(1)
    app.keep("preview-pdf")
    app.quit()
}

func quicktime() {
    let app = App("com.apple.QuickTimePlayerX")
    app.open(sample("film.mp4"), seconds: 4)
    app.put(nil)
    guard let front = app.front else { return }
    let frame = place(of: front)
    move(CGPoint(x: frame.midX, y: frame.midY))
    wait(0.4)
    app.keep("quicktime-controls", rest: false)
    move(CGPoint(x: frame.midX, y: frame.minY + 14))
    app.keep("quicktime-title", rest: false)
    move(CGPoint(x: frame.midX, y: frame.maxY + 60))
    wait(4)
    app.keep("quicktime-away")
    app.quit()
}

func calculator() {
    let app = App("com.apple.calculator")
    app.open()
    for (key, name) in [("1", "basic"), ("2", "scientific"), ("3", "programmer")] {
        press(key, .maskCommand)
        wait(1.2)
        app.put(nil)
        press("escape")
        app.keep("calculator-\(name)")
        if key == "1" {
            type("1280*72")
            wait(0.5)
            app.keep("calculator-typing")
            type("0=")
            wait(0.5)
            app.keep("calculator-result")
            press("escape")
            if let seven = app.part("AXButton", "7") {
                move(CGPoint(x: seven.frame.midX, y: seven.frame.midY))
                app.keep("calculator-hover", rest: false)
            }
            press("s", [.maskCommand, .maskControl])
            wait(1)
            app.keep("calculator-history")
            press("s", [.maskCommand, .maskControl])
            wait(0.6)
        }
    }
    press("1", .maskCommand)
    wait(0.5)
    app.quit()
}

func textedit() {
    let app = App("com.apple.TextEdit")
    app.open(sample("trip.txt"))
    app.keep("textedit-own")
    app.put(CGSize(width: 680, height: 520))
    app.keep("textedit-plain")
    press("f", .maskCommand)
    wait(0.8)
    app.keep("textedit-find")
    press("escape")
    app.quit()
    app.open()
    press("n", .maskCommand)
    wait(1)
    app.put(CGSize(width: 680, height: 520))
    type("Weekend trip")
    app.keep("textedit-rich")
    press("a", .maskCommand)
    press("delete")
    app.quit()
}

func activity() {
    let app = App("com.apple.ActivityMonitor")
    app.open()
    app.keep("activity-own")
    app.put(CGSize(width: 960, height: 640))
    wait(3)
    for name in ["CPU", "Memory", "Energy", "Disk", "Network"] {
        if let tab = app.part("AXRadioButton", name) {
            AXUIElementPerformAction(tab.element, kAXPressAction as CFString)
            click(CGPoint(x: tab.frame.midX, y: tab.frame.midY))
            wait(1.5)
        } else {
            print("no tab \(name)")
        }
        app.keep("activity-\(name.lowercased())")
    }
    app.quit()
}

// A scroll of the wheel where the pointer is, in points.
func scroll(_ distance: Int32) {
    CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1, wheel1: -distance, wheel2: 0, wheel3: 0)?.post(tap: .cghidEventTap)
    wait(0.5)
}

// Each page of the sidebar, as far down as it goes, and those that General has.
func settings() {
    let app = App("com.apple.systempreferences")
    run("/usr/bin/open", "x-apple.systempreferences:com.apple.systempreferences.GeneralSettings")
    wait(5)
    app.put(nil)
    app.keep("settings-own")
    app.put(CGSize(width: 740, height: 790))
    func simple(_ text: String) -> String { String(text.lowercased().map { $0.isLetter || $0.isNumber ? $0 : "-" }) }
    func list() -> [Part] {
        guard let front = app.front else { return [] }
        return parts(in: front, from: .zero).filter { $0.role == "AXButton" && $0.name.contains("| com.apple.settings.") && $0.frame.maxX < 440 && !$0.name.contains("FOLLOWUP") }
    }
    func keepPage(_ name: String) {
        app.keep("settings-\(name)")
        move(CGPoint(x: 700, y: 600))
        for step in 1...2 {
            let before = app.front.map { parts(in: $0, from: .zero).map(\.line).joined() }
            scroll(560)
            guard before != app.front.map({ parts(in: $0, from: .zero).map(\.line).joined() }) else { break }
            app.keep("settings-\(name)-down\(step)", rest: false)
        }
        scroll(-3000)
    }
    var seen = Set<String>()
    for pass in 0..<4 {
        for name in list().map(\.name) where !seen.contains(name) {
            guard let row = list().first(where: { $0.name == name }), row.frame.minY > 190, row.frame.maxY < 870 else { continue }
            seen.insert(name)
            click(CGPoint(x: row.frame.midX, y: row.frame.midY))
            wait(2)
            keepPage(simple(String(name.split(separator: "|")[0]).trimmingCharacters(in: .whitespaces)))
        }
        if pass == 0 { app.keep("settings-sidebar") }
        move(CGPoint(x: 300, y: 600))
        scroll(420)
        app.keep("settings-sidebar-down\(pass)", rest: false)
    }
    for (name, page) in [("about", "com.apple.SystemProfiler.AboutExtension"), ("update", "com.apple.Software-Update-Settings.extension"), ("storage", "com.apple.settings.Storage"), ("login-items", "com.apple.LoginItems-Settings.extension"), ("language", "com.apple.Localization-Settings.extension"), ("date", "com.apple.Date-Time-Settings.extension"), ("sharing", "com.apple.Sharing-Settings.extension")] {
        run("/usr/bin/open", "x-apple.systempreferences:\(page)")
        wait(name == "storage" ? 8 : 3)
        keepPage("general-\(name)")
    }
    if let field = app.part("AXTextField", "Search") {
        click(CGPoint(x: field.frame.midX, y: field.frame.midY))
        type("sound")
        wait(1.5)
        app.keep("settings-search")
    }
    app.quit()
}

// How the color of the desktop's picture goes into windows: one of a color each time, then two halves, with the
// window over the one and the other.
// The space bar over a picture, a text and a film, and what there is to know of a picture.
func quicklook() {
    let app = App("com.apple.finder")
    press("w", [.maskCommand, .maskAlternate]); wait(0.5); app.open(samples.path); app.put(CGSize(width: 920, height: 560))
    wait(1.5)
    press("2", .maskCommand)
    wait(1)
    for name in ["Dunes", "trip", "film", "Lake"] {
        // In the list a name is a value.
        let all = app.front.map { parts(in: $0, from: .zero) } ?? []
        guard let item = all.first(where: { ["AXTextField", "AXStaticText"].contains($0.role) && $0.line.contains(name + ".") }) else {
            print("no \(name)"); all.prefix(80).forEach { print($0.line) }; continue
        }
        click(CGPoint(x: item.frame.minX + 12, y: item.frame.midY))
        wait(0.6)
        press("space")
        wait(1.8)
        app.keep("quicklook-\(name)")
        press("space")
        wait(0.8)
        if name == "Dunes" || name == "trip" {
            press("i", .maskCommand)
            wait(2)
            app.keep("info-\(name)")
            press("w", .maskCommand)
            wait(0.6)
        }
    }
}

// Each icon at the right of the menu bar, all of them brought there first, with what it opens.
func menus() {
    let settings = App("com.apple.systempreferences")
    func all() -> [Part] { settings.front.map { parts(in: $0, from: .zero) } ?? [] }
    run("/usr/bin/open", "x-apple.systempreferences:com.apple.ControlCenter-Settings.extension")
    wait(5)
    settings.put(CGSize(width: 740, height: 790))
    for step in 0..<3 {
        for box in all() where box.role == "AXCheckBox" && !box.line.contains("AXSwitch") && box.line.hasSuffix("= 0") {
            print("box \(box.line)", AXUIElementPerformAction(box.element, kAXPressAction as CFString).rawValue)
            wait(0.4)
        }
        for choice in all() where choice.role == "AXPopUpButton" && choice.line.contains("When Active") {
            AXUIElementPerformAction(choice.element, kAXPressAction as CFString)
            wait(0.7)
            let items = parts(in: choice.element, from: .zero).filter { $0.role == "AXMenuItem" }
            print("choices", items.map(\.name))
            if let always = items.first(where: { $0.name.contains("Always") }) { AXUIElementPerformAction(always.element, kAXPressAction as CFString) } else { press("escape") }
            wait(0.5)
        }
        settings.keep("menus-settings\(step)")
        move(CGPoint(x: 700, y: 600))
        scroll(560)
    }
    settings.quit()
    wait(1)
    func keepScreen(_ name: String) {
        wait(0.4)
        run("/usr/sbin/screencapture", "-x", "-m", folder.appendingPathComponent(name + "-screen.png").path)
        let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        var lines = [String]()
        for window in windows {
            let bounds = (window[kCGWindowBounds as String] as? NSDictionary).flatMap { CGRect(dictionaryRepresentation: $0) } ?? .zero
            let layer = window[kCGWindowLayer as String] as? Int ?? 0
            guard layer > 20, bounds.height > 50, bounds.width > 100, bounds.width < 1000, let owner = window[kCGWindowOwnerPID as String] as? Int32 else { continue }
            lines.append("# \(window[kCGWindowOwnerName as String] ?? "") layer \(layer) \(bounds)")
            run("/usr/sbin/screencapture", "-x", "-o", "-l\(window[kCGWindowNumber as String] as? Int ?? 0)", folder.appendingPathComponent("\(name)-\(lines.count).png").path)
            for element in attribute(AXUIElementCreateApplication(owner), kAXWindowsAttribute) as? [AXUIElement] ?? [] { lines += parts(in: element, from: place(of: element).origin).map(\.line) }
        }
        try? lines.joined(separator: "\n").write(to: folder.appendingPathComponent(name + ".txt"), atomically: true, encoding: .utf8)
        print("kept \(name), \(lines.count) parts")
    }
    move(CGPoint(x: 500, y: 700))
    keepScreen("menus-bar")
    // The icons of the Control Center are not told to accessibility: these are their places in the picture of the bar.
    let places: [(String, CGFloat)] = [
        ("controls", 1274), ("user", 1206), ("wifi", 1171), ("bluetooth", 1135), ("sound", 1100), ("playing", 1066), ("mirroring", 1025),
        ("display", 982), ("focus", 945), ("airdrop", 910), ("timer", 865), ("weather", 764), ("clock", 1361),
    ]
    for (name, x) in places {
        click(CGPoint(x: x, y: 15))
        wait(2)
        keepScreen("menus-\(name)")
        if name == "controls" {
            move(CGPoint(x: 1240, y: 300))
            keepScreen("menus-controls-over")
        }
        press("escape")
        wait(0.8)
        click(CGPoint(x: 500, y: 700))
        wait(0.8)
    }
}

func tint() {
    let app = App("com.apple.TextEdit")
    let colors: [(String, [CGFloat])] = [("black", [0, 0, 0]), ("gray", [0.5, 0.5, 0.5]), ("white", [1, 1, 1]), ("red", [1, 0, 0]), ("green", [0, 1, 0]), ("blue", [0, 0, 1]), ("teal", [0.1, 0.4, 0.5]), ("halves", [])]
    app.open(sample("trip.txt"))
    for (name, color) in colors {
        let space = CGColorSpace(name: CGColorSpace.sRGB)!
        let context = CGContext(data: nil, width: 2880, height: 1800, bitsPerComponent: 8, bytesPerRow: 0, space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        for (index, part) in (color.isEmpty ? [[1, 0, 0], [0, 0, 1]] : [color]).enumerated() {
            context.setFillColor(CGColor(colorSpace: space, components: part + [1])!)
            context.fill(CGRect(x: index * 1440, y: 0, width: 2880, height: 1800))
        }
        let file = samples.deletingLastPathComponent().appendingPathComponent("tint-\(name).png")
        try? NSBitmapImageRep(cgImage: context.makeImage()!).representation(using: .png, properties: [:])?.write(to: file)
        for screen in NSScreen.screens { try? NSWorkspace.shared.setDesktopImageURL(file, for: screen, options: [:]) }
        wait(2.5)
        app.put(CGSize(width: 500, height: 360))
        app.keep("tint-\(name)")
        guard name == "halves", let front = app.front else { continue }
        for x in [470, 860] {
            var origin = CGPoint(x: x, y: 90)
            AXUIElementSetAttributeValue(front, kAXPositionAttribute as CFString, AXValueCreate(.cgPoint, &origin)!)
            wait(2)
            app.keep("tint-halves-\(x)")
        }
    }
    app.quit()
    let settings = App("com.apple.systempreferences")
    run("/usr/bin/open", "x-apple.systempreferences:com.apple.systempreferences.GeneralSettings")
    wait(4)
    settings.put(nil)
    settings.keep("tint-settings")
    settings.quit()
    for screen in NSScreen.screens { try? NSWorkspace.shared.setDesktopImageURL(samples.appendingPathComponent("Lake.jpg"), for: screen, options: [:]) }
    wait(2)
}

func disks() {
    let app = App("com.apple.DiskUtility")
    app.open(seconds: 5)
    app.put(nil)
    app.keep("disks")
    app.quit()
}

func screenshots() {
    press("5", [.maskCommand, .maskShift])
    wait(2)
    App("com.apple.screencaptureui").keep("screenshot-bar")
    press("escape")
    wait(1)
}

// All of the applications, which open in the window of Spotlight, and its bar. Accessibility does not find it, so it is
// looked for among the windows of the screen.
func launcher() {
    func found() -> (number: Int, owner: Int32, frame: CGRect)? {
        let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
        // The name of its program is not the one that is expected: it is what is over the others where it opens.
        for window in windows where window[kCGWindowLayer as String] as? Int ?? 0 > 0 {
            let frame = (window[kCGWindowBounds as String] as? NSDictionary).flatMap { CGRect(dictionaryRepresentation: $0) } ?? .zero
            if frame.width > 300, frame.width < 1000, frame.height > 30, frame.height < 800, frame.contains(CGPoint(x: 720, y: 185)) { return (window[kCGWindowNumber as String] as? Int ?? 0, window[kCGWindowOwnerPID as String] as? Int32 ?? 0, frame) }
        }
        return nil
    }
    func keep(_ name: String, rest: Bool = true) {
        if rest { move(CGPoint(x: 1380, y: 700)) }
        wait(0.6)
        run("/usr/sbin/screencapture", "-x", "-m", folder.appendingPathComponent("launcher-\(name)-screen.png").path)
        guard let window = found() else {
            let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
            return print("\(name): no window among", windows.map { "\($0[kCGWindowOwnerName as String] ?? "") \($0[kCGWindowLayer as String] ?? "") \(($0[kCGWindowBounds as String] as? [String: Any])?.values.map { "\($0)" } ?? [])" })
        }
        run("/usr/sbin/screencapture", "-x", "-o", "-l\(window.number)", folder.appendingPathComponent("launcher-\(name).png").path)
        let element = AXUIElementCreateApplication(window.owner)
        let lines = ["# \(window.frame)"] + (attribute(element, kAXWindowsAttribute) as? [AXUIElement] ?? []).flatMap { parts(in: $0, from: place(of: $0).origin).map(\.line) }
        try? lines.joined(separator: "\n").write(to: folder.appendingPathComponent("launcher-\(name).txt"), atomically: true, encoding: .utf8)
        print("kept \(name) \(window.frame), \(lines.count) parts")
    }
    func open(_ seconds: Double = 2.5) { run("/usr/bin/open", "/System/Applications/Apps.app"); wait(seconds) }
    func shut() {
        for _ in 0..<3 where found() != nil { press("escape"); wait(0.8) }
        if found() != nil { click(CGPoint(x: 60, y: 700)); wait(0.8) }
    }
    func film(_ name: String, _ seconds: Int, _ act: () -> Void) {
        let film = Process()
        film.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
        film.arguments = ["-v", "-V", "\(seconds)", "-x", "-m", folder.appendingPathComponent("launcher-\(name).mov").path]
        try? film.run()
        wait(2)
        act()
        film.waitUntilExit()
    }
    // What it tells the first time, as the applications go back to the search.
    open(8)
    keep("first")
    press("escape")
    wait(2)
    keep("welcome")
    click(CGPoint(x: 720, y: 555))
    wait(2)
    keep("bar-first")
    shut()
    // The icons take long the first time.
    open(12)
    keep("grid")
    let window = found()?.frame ?? CGRect(x: 298, y: 161.5, width: 844, height: 577.5)
    let middle = CGPoint(x: window.midX, y: 480)
    let more = CGPoint(x: 1109, y: 189)
    move(CGPoint(x: 598, y: 430))
    keep("over", rest: false)
    move(CGPoint(x: 437, y: 243))
    keep("kind-over", rest: false)
    move(more)
    keep("more-over", rest: false)
    move(middle)
    scroll(60)
    wait(3)
    keep("scrolled", rest: false)
    scroll(4000)
    wait(4)
    keep("end", rest: false)
    scroll(-5000)
    click(CGPoint(x: 711, y: 430), secondary: true)
    wait(1)
    keep("secondary", rest: false)
    press("escape")
    shut()

    open(4)
    press("down")
    keep("selected")
    press("right")
    keep("selected-next")
    press("down")
    keep("selected-below")
    shut()

    open(4)
    click(CGPoint(x: 355, y: 243))
    wait(3)
    keep("kind")
    shut()

    open(4)
    click(more)
    wait(1)
    keep("more", rest: false)
    press("down"); press("down"); press("return")
    wait(4)
    keep("list")
    move(CGPoint(x: 600, y: 430))
    keep("list-over", rest: false)
    press("down")
    keep("list-selected")
    // As it was, for the other appearance.
    click(more)
    wait(1)
    press("down"); press("return")
    wait(2)
    keep("again")
    shut()

    open(4)
    type("ca")
    wait(3)
    keep("typed")
    press("a", .maskCommand)
    type("zzqx")
    wait(3)
    keep("nothing")
    shut()

    press("space", .maskCommand)
    wait(2)
    keep("bar")
    move(CGPoint(x: 720, y: 189))
    wait(1)
    keep("bar-over", rest: false)
    type("cal")
    wait(3)
    keep("bar-typed")
    press("down")
    keep("bar-next")
    shut()

    film("grid", 6) { open(1.5); press("escape"); wait(0.8); press("escape") }
    shut()
    film("bar", 7) { press("space", .maskCommand); wait(1); type("cal"); wait(1.2); press("escape"); wait(0.8); press("escape") }
    shut()
}

// MARK: - All of them

func makePages() {
    var page = CGRect(x: 0, y: 0, width: 595, height: 842)
    guard let context = CGContext(samples.appendingPathComponent("pages.pdf") as CFURL, mediaBox: &page, nil) else { return }
    for number in 1...4 {
        context.beginPDFPage(nil)
        for (index, size) in ([28.0] + Array(repeating: 13.0, count: 24)).enumerated() {
            let text = index == 0 ? "Chapter \(number)" : "The first light on the peaks, and the fog over the water of the lake."
            let line = CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: [.font: NSFont.systemFont(ofSize: size)]))
            context.textPosition = CGPoint(x: 72, y: 750 - Double(index) * 26)
            CTLineDraw(line, context)
        }
        context.endPDFPage()
    }
    context.closePDF()
}

func setAppearance(dark: Bool) {
    typealias Setter = @convention(c) (Bool) -> Void
    guard let library = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW), let symbol = dlsym(library, "SLSSetAppearanceThemeLegacy") else { return print("no appearance") }
    unsafeBitCast(symbol, to: Setter.self)(dark)
}

@main struct Apps {
    static func main() {
        setvbuf(stdout, nil, _IONBF, 0)
        _ = NSApplication.shared
        print("trusted", AXIsProcessTrusted())
        let display = addDisplay()
        print("display", display != nil, NSScreen.screens.map { "\($0.frame) at \($0.backingScaleFactor)" })
        makePages()
        for screen in NSScreen.screens { try? NSWorkspace.shared.setDesktopImageURL(samples.appendingPathComponent("Lake.jpg"), for: screen, options: [:]) }
        let scenes: [(String, () -> Void)] = [
            ("calculator", calculator), ("quicktime", quicktime), ("preview", preview), ("textedit", textedit), ("activity", activity), ("finder", finder), ("settings", settings), ("tint", tint), ("quicklook", quicklook), ("menus", menus), ("disks", disks), ("screenshots", screenshots), ("launcher", launcher),
        ]
        for dark in [false, true] {
            setAppearance(dark: dark)
            folder = output.appendingPathComponent(dark ? "dark" : "light")
            try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            wait(2)
            for (name, scene) in scenes where only.isEmpty || only.contains(name) {
                print("== \(name) \(dark ? "dark" : "light")")
                scene()
            }
        }
        withExtendedLifetime(display) {}
    }
}
