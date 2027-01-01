//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Shows AppKit's own table, collection view and popover, drags their items with the mouse and records what they look
// like, so that this kit's match them on the desktop. script/reference-mac/run.sh runs it.

import AppKit
import AVKit
import MediaPlayer
import SwiftUI

func pause(_ seconds: Double) async {
    try? await Task.sleep(nanoseconds: UInt64(seconds * 1e9))
}

func numbers(_ rect: CGRect) -> [Double] {
    [rect.minX, rect.minY, rect.width, rect.height].map { (Double($0) * 100).rounded() / 100 }
}

func capture(_ arguments: [String]) -> Process {
    let process = Process()
    process.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
    process.arguments = ["-x"] + arguments
    try? process.run()
    return process
}

// MARK: - Mouse

enum Step {
    case move(CGPoint, Double)
    case down
    case up
    // A press of the other button.
    case secondary
    case wait(Double)
    case still(String)
    // Of the wheel, in points, over a time.
    case scroll(Double, Double)
}

// In the coordinates of the screen, from its top left. Not on the main thread, which follows the drag.
func play(_ steps: [Step], into folder: URL) async {
    await withCheckedContinuation { (done: CheckedContinuation<Void, Never>) in
        Thread.detachNewThread {
            // Where the last steps left it.
            var at = CGEvent(source: nil)?.location ?? .zero
            var pressed = false
            func post(_ type: CGEventType) {
                let event = CGEvent(mouseEventSource: nil, mouseType: type, mouseCursorPosition: at, mouseButton: .left)
                event?.setIntegerValueField(.mouseEventClickState, value: 1)
                event?.post(tap: .cghidEventTap)
            }
            for step in steps {
                switch step {
                case let .move(target, duration):
                    let start = at
                    let count = max(1, Int(duration * 60))
                    for index in 1...count {
                        let part = CGFloat(index) / CGFloat(count)
                        at = CGPoint(x: start.x + (target.x - start.x) * part, y: start.y + (target.y - start.y) * part)
                        post(pressed ? .leftMouseDragged : .mouseMoved)
                        usleep(16_667)
                    }
                case let .scroll(distance, duration):
                    let count = max(1, Int(duration * 60))
                    for _ in 0..<count {
                        let event = CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1, wheel1: Int32(-distance / Double(count)), wheel2: 0, wheel3: 0)
                        event?.location = at
                        event?.post(tap: .cghidEventTap)
                        usleep(16_667)
                    }
                case .down:
                    pressed = true
                    post(.leftMouseDown)
                case .up:
                    pressed = false
                    post(.leftMouseUp)
                case .secondary:
                    for type in [CGEventType.rightMouseDown, .rightMouseUp] {
                        CGEvent(mouseEventSource: nil, mouseType: type, mouseCursorPosition: at, mouseButton: .right)?.post(tap: .cghidEventTap)
                        usleep(50_000)
                    }
                case let .wait(seconds):
                    usleep(UInt32(seconds * 1e6))
                case let .still(name):
                    capture([folder.appendingPathComponent(name + ".png").path]).waitUntilExit()
                }
            }
            done.resume()
        }
    }
}

// MARK: - What another application shows

func attribute(_ element: AXUIElement, _ name: String) -> CFTypeRef? {
    var result: CFTypeRef?
    return AXUIElementCopyAttributeValue(element, name as CFString, &result) == .success ? result : nil
}

func words(_ element: AXUIElement, _ name: String) -> String {
    guard let found = attribute(element, name) else { return "" }
    return (found as? String) ?? (found as? NSNumber)?.stringValue ?? ""
}

func place(of element: AXUIElement) -> CGRect {
    var origin = CGPoint.zero
    var size = CGSize.zero
    if let found = attribute(element, kAXPositionAttribute as String) { AXValueGetValue(found as! AXValue, .cgPoint, &origin) }
    if let found = attribute(element, kAXSizeAttribute as String) { AXValueGetValue(found as! AXValue, .cgSize, &size) }
    return CGRect(origin: origin, size: size)
}

struct Shown {
    var depth: Int
    var role: String
    var name: String
    var frame: CGRect
    var line: String
}

func shown(in element: AXUIElement, _ depth: Int = 0) -> [Shown] {
    guard depth < 16 else { return [] }
    let role = words(element, kAXRoleAttribute as String)
    let name = [kAXTitleAttribute, kAXDescriptionAttribute, "AXIdentifier"].map { words(element, $0 as String) }.joined(separator: " | ")
    let frame = place(of: element)
    let line = String(repeating: "  ", count: depth) + "\(role) \(numbers(frame)) \(name) value \(words(element, kAXValueAttribute as String))"
    var result = [Shown(depth: depth, role: role, name: name, frame: frame, line: line)]
    let children = attribute(element, kAXChildrenAttribute as String) as? [AXUIElement] ?? []
    for child in children { result += shown(in: child, depth + 1) }
    return result
}

// Two pixels in a point, if the display has them. What it has comes back in words.
func sharpen() -> String {
    let display = CGMainDisplayID()
    let options = [kCGDisplayShowDuplicateLowResolutionModes as String: true] as CFDictionary
    let modes = CGDisplayCopyAllDisplayModes(display, options) as? [CGDisplayMode] ?? []
    let sharp = modes.filter { $0.pixelWidth == 2 * $0.width && $0.width >= 900 }.min { $0.width < $1.width }
    if let sharp { CGDisplaySetDisplayMode(display, sharp, nil) }
    return modes.map { "\($0.width)x\($0.height) of \($0.pixelWidth)x\($0.pixelHeight)" }.joined(separator: ", ")
}

// A song without a sound, that the system shows as what plays.
final class Song {
    var player: AVAudioPlayer?

    func play() {
        let count = 8000 * 60
        var data = Data("RIFF".utf8)
        func add(_ value: UInt32) { withUnsafeBytes(of: value.littleEndian) { data.append(contentsOf: $0) } }
        func add(short value: UInt16) { withUnsafeBytes(of: value.littleEndian) { data.append(contentsOf: $0) } }
        add(UInt32(36 + count))
        data.append(Data("WAVEfmt ".utf8))
        add(16)
        add(short: 1)
        add(short: 1)
        add(8000)
        add(8000)
        add(short: 1)
        add(short: 8)
        data.append(Data("data".utf8))
        add(UInt32(count))
        data.append(Data(repeating: 128, count: count))
        player = try? AVAudioPlayer(data: data)
        player?.numberOfLoops = -1
        player?.play()
        let picture = NSImage(size: NSSize(width: 300, height: 300), flipped: false) { rect in
            NSGradient(starting: .systemOrange, ending: .systemPurple)?.draw(in: rect, angle: 45)
            return true
        }
        let commands = MPRemoteCommandCenter.shared()
        for command in [commands.playCommand, commands.pauseCommand, commands.togglePlayPauseCommand, commands.nextTrackCommand, commands.previousTrackCommand] {
            command.isEnabled = true
            command.addTarget { _ in .success }
        }
        let center = MPNowPlayingInfoCenter.default()
        center.nowPlayingInfo = [
            MPMediaItemPropertyTitle: "Midnight Train", MPMediaItemPropertyArtist: "The Examples", MPMediaItemPropertyAlbumTitle: "References",
            MPMediaItemPropertyPlaybackDuration: 240.0, MPNowPlayingInfoPropertyElapsedPlaybackTime: 60.0, MPNowPlayingInfoPropertyPlaybackRate: 1.0,
            MPMediaItemPropertyArtwork: MPMediaItemArtwork(boundsSize: NSSize(width: 300, height: 300)) { _ in picture },
        ]
        center.playbackState = .playing
    }
}

// MARK: - Table

final class Cell: NSTableCellView {
    init(_ text: String, tall: Bool) {
        super.init(frame: .zero)
        let label = NSTextField(labelWithString: text)
        let image = NSImageView(image: NSImage(systemSymbolName: tall ? "star.fill" : "folder", accessibilityDescription: nil)!)
        if tall { label.font = .boldSystemFont(ofSize: 20) }
        for view in [image, label] {
            view.translatesAutoresizingMaskIntoConstraints = false
            addSubview(view)
            view.centerYAnchor.constraint(equalTo: centerYAnchor).isActive = true
        }
        image.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 4).isActive = true
        label.leadingAnchor.constraint(equalTo: image.trailingAnchor, constant: 6).isActive = true
        textField = label
        imageView = image
    }

    required init?(coder: NSCoder) { nil }
}

@MainActor final class Table: NSObject, NSTableViewDataSource, NSTableViewDelegate {
    let view = NSTableView()
    let scroll = NSScrollView()
    var rows: [String]
    let tall: Bool
    // Changes what is dragged into its own cell, and lets it land.
    var adapts = false
    // What it answers while something is over it.
    var operation = NSDragOperation.move
    // Lets what is dropped land, as said before the drop.
    var lands = false
    var log: (String) -> Void = { _ in }
    static var moved: (table: Table, row: Int)?

    init(_ rows: [String], style: NSTableView.Style, feedback: NSTableView.DraggingDestinationFeedbackStyle, tall: Bool = false) {
        self.rows = rows
        self.tall = tall
        super.init()
        let column = NSTableColumn(identifier: .init("name"))
        column.width = 240
        view.addTableColumn(column)
        view.headerView = nil
        view.style = style
        if tall { view.rowHeight = 60 }
        view.dataSource = self
        view.delegate = self
        view.registerForDraggedTypes([.string])
        view.setDraggingSourceOperationMask([.move, .copy], forLocal: true)
        view.draggingDestinationFeedbackStyle = feedback
        scroll.documentView = view
        scroll.hasVerticalScroller = false
        scroll.borderType = .noBorder
    }

    func numberOfRows(in tableView: NSTableView) -> Int { rows.count }

    func tableView(_ tableView: NSTableView, viewFor column: NSTableColumn?, row: Int) -> NSView? {
        Cell(rows[row], tall: tall)
    }

    func tableView(_ tableView: NSTableView, pasteboardWriterForRow row: Int) -> (any NSPasteboardWriting)? {
        rows[row] as NSString
    }

    func tableView(
        _ tableView: NSTableView, draggingSession session: NSDraggingSession, willBeginAt point: NSPoint,
        forRowIndexes indexes: IndexSet
    ) {
        Table.moved = (self, indexes.first ?? 0)
        log("rows \(Array(indexes))")
        log("begins formation \(session.draggingFormation.rawValue) returns \(session.animatesToStartingPositionsOnCancelOrFail)")
        session.enumerateDraggingItems(options: [], for: view, classes: [NSPasteboardItem.self], searchOptions: [:]) { item, index, _ in
            self.log("item \(index) frame \(numbers(item.draggingFrame)) components " + (item.imageComponents ?? []).map {
                "\($0.key.rawValue) \(numbers($0.frame)) \(type(of: $0.contents as Any))"
            }.joined(separator: ", "))
        }
    }

    func tableView(
        _ tableView: NSTableView, validateDrop info: any NSDraggingInfo, proposedRow row: Int,
        proposedDropOperation dropOperation: NSTableView.DropOperation
    ) -> NSDragOperation {
        if lands { info.animatesToDestination = true }
        return operation
    }

    func tableView(_ tableView: NSTableView, updateDraggingItemsForDrag info: any NSDraggingInfo) {
        guard adapts else { return }
        log("updates items")
        let cell = Cell("Dragged", tall: tall)
        cell.frame = NSRect(x: 0, y: 0, width: 240, height: view.rowHeight)
        cell.layoutSubtreeIfNeeded()
        info.enumerateDraggingItems(options: [], for: view, classes: [NSPasteboardItem.self], searchOptions: [:]) { item, _, _ in
            item.draggingFrame = NSRect(origin: item.draggingFrame.origin, size: cell.frame.size)
            item.imageComponentsProvider = { cell.draggingImageComponents }
        }
    }

    func tableView(
        _ tableView: NSTableView, acceptDrop info: any NSDraggingInfo, row: Int,
        dropOperation: NSTableView.DropOperation
    ) -> Bool {
        guard let moved = Table.moved else { return false }
        log("accepts row \(row) operation \(dropOperation.rawValue) lands \(info.animatesToDestination)")
        let text = moved.table.rows.remove(at: moved.row)
        if moved.table === self {
            let to = min(row > moved.row ? row - 1 : row, rows.count)
            rows.insert(text, at: to)
            view.beginUpdates()
            view.moveRow(at: moved.row, to: to)
            view.endUpdates()
            land(info, to)
        } else {
            moved.table.view.removeRows(at: [moved.row], withAnimation: .effectFade)
            let to = min(row, rows.count)
            rows.insert(text, at: to)
            view.insertRows(at: [to], withAnimation: .effectGap)
            land(info, to)
        }
        return true
    }

    private func land(_ info: any NSDraggingInfo, _ row: Int) {
        guard adapts else { return }
        info.animatesToDestination = true
        info.enumerateDraggingItems(options: [], for: view, classes: [NSPasteboardItem.self], searchOptions: [:]) { item, _, _ in
            item.draggingFrame = self.view.frameOfCell(atColumn: 0, row: row)
        }
    }

    func tableView(_ tableView: NSTableView, draggingSession: NSDraggingSession, endedAt point: NSPoint, operation: NSDragOperation) {
        log("ends operation \(operation.rawValue)")
    }
}

// MARK: - Collection view

final class Tile: NSCollectionViewItem {
    override func loadView() {
        let box = NSBox()
        box.boxType = .custom
        box.cornerRadius = 10
        box.borderWidth = 0
        box.fillColor = .systemTeal
        view = box
    }
}

@MainActor final class Grid: NSObject, NSCollectionViewDataSource, NSCollectionViewDelegate {
    let view = NSCollectionView()
    let scroll = NSScrollView()

    override init() {
        super.init()
        let layout = NSCollectionViewFlowLayout()
        layout.itemSize = NSSize(width: 90, height: 70)
        layout.minimumInteritemSpacing = 14
        layout.minimumLineSpacing = 14
        layout.sectionInset = NSEdgeInsets(top: 14, left: 14, bottom: 14, right: 14)
        view.collectionViewLayout = layout
        view.register(Tile.self, forItemWithIdentifier: .init("tile"))
        view.dataSource = self
        view.delegate = self
        view.isSelectable = true
        view.registerForDraggedTypes([.string])
        view.setDraggingSourceOperationMask(.move, forLocal: true)
        scroll.documentView = view
    }

    func collectionView(_ collectionView: NSCollectionView, numberOfItemsInSection section: Int) -> Int { 9 }

    func collectionView(_ collectionView: NSCollectionView, itemForRepresentedObjectAt path: IndexPath) -> NSCollectionViewItem {
        collectionView.makeItem(withIdentifier: .init("tile"), for: path)
    }

    func collectionView(_ collectionView: NSCollectionView, pasteboardWriterForItemAt path: IndexPath) -> (any NSPasteboardWriting)? {
        "\(path.item)" as NSString
    }

    func collectionView(
        _ collectionView: NSCollectionView, validateDrop info: any NSDraggingInfo,
        proposedIndexPath path: AutoreleasingUnsafeMutablePointer<NSIndexPath>,
        dropOperation: UnsafeMutablePointer<NSCollectionView.DropOperation>
    ) -> NSDragOperation { .move }

    func collectionView(
        _ collectionView: NSCollectionView, acceptDrop info: any NSDraggingInfo, indexPath: IndexPath,
        dropOperation: NSCollectionView.DropOperation
    ) -> Bool { true }
}

// MARK: - Outline

final class Node: NSObject {
    let name: String
    let children: [Node]
    init(_ name: String, _ children: [Node] = []) {
        self.name = name
        self.children = children
    }
}

@MainActor final class Outline: NSObject, NSOutlineViewDataSource, NSOutlineViewDelegate {
    let view = NSOutlineView()
    let scroll = NSScrollView()
    let roots = [
        Node("Documents", [Node("Letters", [Node("Mother")]), Node("Invoices", [Node("March")]), Node("Notes")]),
        Node("Pictures", [Node("Beach")]), Node("Music", [Node("Songs")]), Node("Trash"),
    ]

    init(_ style: NSTableView.Style) {
        super.init()
        let column = NSTableColumn(identifier: .init("name"))
        column.width = 240
        view.addTableColumn(column)
        view.outlineTableColumn = column
        view.headerView = nil
        view.style = style
        view.dataSource = self
        view.delegate = self
        scroll.documentView = view
        scroll.hasVerticalScroller = false
    }

    func outlineView(_ outlineView: NSOutlineView, numberOfChildrenOfItem item: Any?) -> Int {
        (item as? Node)?.children.count ?? roots.count
    }

    func outlineView(_ outlineView: NSOutlineView, child index: Int, ofItem item: Any?) -> Any {
        (item as? Node)?.children[index] ?? roots[index]
    }

    func outlineView(_ outlineView: NSOutlineView, isItemExpandable item: Any) -> Bool {
        !((item as? Node)?.children.isEmpty ?? true)
    }

    func outlineView(_ outlineView: NSOutlineView, viewFor column: NSTableColumn?, item: Any) -> NSView? {
        Cell((item as? Node)?.name ?? "", tall: false)
    }
}

final class Disclosure: ObservableObject {
    @Published var network = false
    @Published var advanced = false
}

struct DisclosureScene: View {
    @ObservedObject var state: Disclosure
    @State var on = true

    var groups: some View {
        Group {
            DisclosureGroup("Network", isExpanded: $state.network) {
                Toggle("Wi-Fi", isOn: $on)
                Toggle("Bluetooth", isOn: $on)
                DisclosureGroup("Advanced", isExpanded: $state.advanced) { Text("Proxy") }
            }
            DisclosureGroup("About This Kit") { Text("Version") }
        }
    }

    var body: some View {
        HStack(alignment: .top, spacing: 20) {
            GroupBox("Settings") { VStack(alignment: .leading) { groups }.padding(4) }.frame(width: 270)
            Form { Section("Settings") { groups } }.formStyle(.grouped).frame(width: 300)
        }
        .frame(width: 640, height: 400, alignment: .top)
    }
}

final class AlertState: ObservableObject {
    @Published var shown = false
    var fields = 1
}

struct AlertView: View {
    @ObservedObject var state: AlertState
    @State var name = ""
    @State var password = ""

    var body: some View {
        Color.orange.opacity(0.4).alert("Sign In", isPresented: $state.shown) {
            TextField("Name", text: $name)
            if state.fields > 1 { SecureField("Password", text: $password) }
            Button("Cancel", role: .cancel) {}
            Button("Continue") {}
        } message: {
            Text("Enter your account.")
        }
    }
}

struct SplitScene: View {
    @State var selection: String? = "Drafts"

    var body: some View {
        NavigationSplitView {
            List(["Inbox", "Drafts", "Sent", "Archive"], id: \.self, selection: $selection) { Label($0, systemImage: "folder") }
        } content: {
            List(0..<12) { Text("Message \($0)") }
        } detail: {
            LinearGradient(colors: [.orange, .purple], startPoint: .top, endPoint: .bottom)
                .toolbar { Button("Add", systemImage: "plus") {} }
        }
    }
}

// MARK: - Recorder

@MainActor final class Recorder: NSObject, NSApplicationDelegate, NSToolbarDelegate {
    let output = URL(fileURLWithPath: CommandLine.arguments[1])
    let wanted = Set(CommandLine.arguments.dropFirst(2).flatMap { $0.split(separator: ",").map(String.init) })
    let window = NSWindow(
        contentRect: NSRect(x: 60, y: 60, width: 640, height: 420), styleMask: [.titled, .closable], backing: .buffered,
        defer: false
    )
    var folder = URL(fileURLWithPath: "/")
    var lines: [String] = []
    var began = 0.0

    func applicationDidFinishLaunching(_ notification: Notification) {
        Task {
            print("may post events: \(CGPreflightPostEventAccess()), may capture: \(CGPreflightScreenCaptureAccess())")
            print("screen \(NSScreen.main.map { "\($0.frame.size) at \($0.backingScaleFactor)" } ?? "none")")
            window.isReleasedWhenClosed = false
            for (name, appearance) in [("light", NSAppearance.Name.aqua), ("dark", .darkAqua)] {
                folder = output.appendingPathComponent(name)
                try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
                NSApp.appearance = NSAppearance(named: appearance)
                let scenes: [(String, () async -> Void)] = [
                    ("outlines", outlines), ("disclosures", disclosures), ("splits", splits), ("more", more), ("tables", tables),
                    ("grid", grid), ("popover", popover), ("fields", fields), ("scrolling", scrolling), ("sampler", sampler),
                    ("clicks", clicks), ("rings", rings), ("alerts", alerts), ("glass", glass),
                    ("player", player), ("overflow", overflow), ("menus", menus),
                    ("charts", charts), ("chartpointer", chartPointer), ("switches", switches), ("controlcenter", controlCenter),
                    ("dock", dock), ("dockpointer", dockPointer), ("dockmotion", dockMotion), ("dockmenus", dockMenus),
                    ("dockstacks", dockStacks), ("dockdrag", dockDrag), ("docksides", dockSides), ("docksizes", dockSizes), ("dockbounce", dockBounce), ("dockresize", dockResize), ("widgets", widgets), ("widgetsdesk", widgetsDesk), ("widgetslook", widgetsLook),
                    ("dockfocus", dockFocus), ("dockkeys", dockKeys), ("dockkeysmore", dockKeysMore), ("galleryintro", galleryIntroduction), ("bannerleave", bannerLeave), ("clearmenu", clearMenu), ("dockrecents", dockRecents), ("dockhide", dockHide), ("centerdrag", centerDrag), ("galleryaside", galleryAside), ("centerscroll", centerScroll),
                    ("gallerymore", galleryMore), ("tips", tips), ("notifications", notifications), ("bannertimes", bannerTimes), ("notificationsglass", notificationsGlass),
                ]
                for (name, scene) in scenes where wanted.isEmpty || wanted.contains(name) { await scene() }
            }
            NSApp.terminate(nil)
        }
    }

    func toolbarDefaultItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        [.toggleSidebar, .sidebarTrackingSeparator, .flexibleSpace, .showColors, .inspectorTrackingSeparator, .toggleInspector]
    }

    func toolbarAllowedItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        toolbarDefaultItemIdentifiers(toolbar)
    }

    func log(_ line: String) {
        lines.append(String(format: "%.3f ", ProcessInfo.processInfo.systemUptime - began) + line)
    }

    func show(_ views: [(NSView, NSRect)]) async {
        let content = NSView()
        window.contentView = content
        for (view, frame) in views {
            view.frame = frame
            content.addSubview(view)
        }
        NSApp.activate(ignoringOtherApps: true)
        window.makeKeyAndOrderFront(nil)
        await pause(0.7)
    }

    // From the top left of the screen, like the mouse's events.
    func onScreen(_ view: NSView, _ rect: NSRect) -> CGRect {
        let frame = (view.window ?? window).convertToScreen(view.convert(rect, to: nil))
        return CGRect(x: frame.minX, y: (NSScreen.screens.first?.frame.height ?? 0) - frame.maxY, width: frame.width, height: frame.height)
    }

    func describe(_ view: NSView, _ depth: Int = 0) -> [String] {
        var line = String(repeating: "  ", count: depth) + "\(type(of: view)) \(numbers(onScreen(view, view.bounds)))"
        if view.isHidden { line += " hidden" }
        if view.alphaValue != 1 { line += " alpha \(view.alphaValue)" }
        if let layer = view.layer {
            if layer.cornerRadius != 0 { line += " radius \(layer.cornerRadius)" }
            if let color = layer.backgroundColor { line += " background \(color)" }
            for sublayer in layer.sublayers ?? [] where !(sublayer.delegate is NSView) {
                line += "\n" + String(repeating: "  ", count: depth + 1) + "layer \(type(of: sublayer)) \(numbers(sublayer.frame)) \(sublayer.name ?? "")"
            }
        }
        return [line] + view.subviews.flatMap { describe($0, depth + 1) }
    }

    // Records the screen, and at each frame the windows that carry what is dragged and where the rows are.
    func record(_ name: String, _ seconds: Int, rows table: NSTableView? = nil, extra: NSWindow? = nil, _ action: () async -> Void) async {
        lines = []
        let video = capture(["-v", "-V", "\(seconds + 2)", folder.appendingPathComponent(name + ".mov").path])
        await pause(1.5)
        began = ProcessInfo.processInfo.systemUptime
        let timer = Timer(timeInterval: 1.0 / 120, repeats: true) { [weak self] _ in
            MainActor.assumeIsolated {
                guard let self else { return }
                let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
                for window in windows {
                    let level = window[kCGWindowLayer as String] as? Int ?? 0
                    guard level >= 100, level < 3000 else { continue }
                    let bounds = window[kCGWindowBounds as String] as? [String: Double] ?? [:]
                    self.log("window level \(level) alpha \(window[kCGWindowAlpha as String] ?? "") \(bounds["X"] ?? 0) \(bounds["Y"] ?? 0) \(bounds["Width"] ?? 0) \(bounds["Height"] ?? 0)")
                }
                if let extra { self.log("popover alpha \(extra.alphaValue) \(numbers(extra.frame))") }
                guard let table else { return }
                let rows = table.subviews.compactMap { $0 as? NSTableRowView }.map { row -> String in
                    let layer = row.layer?.presentation() ?? row.layer
                    return "\(numbers(layer?.frame ?? row.frame)) \(layer?.opacity ?? Float(row.alphaValue))"
                }
                self.log("rows " + rows.joined(separator: " "))
            }
        }
        RunLoop.main.add(timer, forMode: .common)
        await action()
        timer.invalidate()
        save(name)
        video.waitUntilExit()
    }

    func save(_ name: String) {
        try? lines.joined(separator: "\n").write(to: folder.appendingPathComponent(name + ".txt"), atomically: true, encoding: .utf8)
    }

    // MARK: Scenes

    func tables() async {
        let names = ["Inbox", "Drafts", "Sent", "Archive", "Junk", "Trash"]
        let styles: [(String, NSTableView.Style, NSTableView.DraggingDestinationFeedbackStyle)] = [
            ("inset", .inset, .regular), ("plain", .plain, .regular), ("source", .sourceList, .sourceList), ("gap", .inset, .gap),
        ]
        for (name, style, feedback) in styles {
            let left = Table(names, style: style, feedback: feedback)
            let right = Table(["One", "Two", "Three"], style: style, feedback: feedback, tall: true)
            right.adapts = true
            for table in [left, right] { table.log = { [unowned self] in log($0) } }
            await show([
                (left.scroll, NSRect(x: 20, y: 40, width: 280, height: 340)),
                (right.scroll, NSRect(x: 330, y: 40, width: 280, height: 340)),
            ])
            let row = { (table: Table, index: Int, part: CGFloat) -> CGPoint in
                let rect = self.onScreen(table.view, table.view.rect(ofRow: index))
                return CGPoint(x: rect.minX + 60, y: rect.minY + rect.height * part)
            }
            lines = describe(window.contentView!)
            save("table-\(name)")
            await record("reorder-\(name)", 6, rows: left.view) {
                await play([
                    .move(row(left, 1, 0.5), 0.1), .wait(0.2), .down, .wait(0.1), .move(row(left, 3, 0.95), 0.5), .wait(0.5),
                    .still("reorder-\(name)-between"), .move(row(left, 4, 0.5), 0.2), .wait(0.5), .still("reorder-\(name)-on"),
                    .move(row(left, 3, 0.95), 0.2), .wait(0.4),
                ], into: folder)
                log("hierarchy\n" + describe(left.scroll).joined(separator: "\n"))
                await play([.move(row(left, 3, 0.95), 0.01), .up, .wait(1.2)], into: folder)
            }
            await record("across-\(name)", 6, rows: right.view) {
                await play([
                    .move(row(left, 0, 0.5), 0.1), .wait(0.2), .down, .wait(0.1), .move(row(right, 1, 0.05), 0.6), .wait(0.6),
                    .still("across-\(name)-between"), .up, .wait(1.4),
                ], into: folder)
            }
            await record("cancel-\(name)", 5, rows: left.view) {
                await play([
                    .move(row(left, 0, 0.5), 0.1), .wait(0.2), .down, .wait(0.1), .move(CGPoint(x: 900, y: 80), 0.5), .wait(0.4),
                    .still("cancel-\(name)"), .up, .wait(1.4),
                ], into: folder)
            }
        }
    }

    // A press on the triangle of the first row, twice, and a second time before the first ends.
    func outlines() async {
        for (name, style) in [("inset", NSTableView.Style.inset), ("source", .sourceList)] {
            let outline = Outline(style)
            await show([(outline.scroll, NSRect(x: 20, y: 40, width: 280, height: 340))])
            let place = onScreen(outline.view, outline.view.frameOfOutlineCell(atRow: 0))
            let triangle = CGPoint(x: place.midX, y: place.midY)
            capture([folder.appendingPathComponent("outline-\(name)-closed.png").path]).waitUntilExit()
            await record("outline-\(name)", 6, rows: outline.view) {
                await play([
                    .move(triangle, 0.1), .wait(0.2), .down, .up, .wait(1.2), .still("outline-\(name)-open"), .down, .up, .wait(1.2),
                    .down, .up, .wait(0.12), .down, .up, .wait(1),
                ], into: folder)
            }
            lines = describe(outline.scroll)
            save("outline-\(name)-views")
        }
    }

    private func showChart(_ page: some View) async -> NSView {
        window.setFrame(NSRect(x: 60, y: 20, width: 393, height: 740), display: true)
        let host = NSHostingView(rootView: page)
        await show([(host, NSRect(x: 0, y: 0, width: 393, height: 700))])
        return host
    }

    func charts() async {
        for (name, page) in chartPages {
            _ = await showChart(page)
            capture([folder.appendingPathComponent("chart-\(name).png").path]).waitUntilExit()
        }
        guard folder.lastPathComponent == "light" else { return }
        let host = NSHostingView(rootView: AnyView(EmptyView()))
        await show([(host, NSRect(x: 0, y: 0, width: 393, height: 700))])
        let numbers = measureCharts { view in
            host.rootView = view
            host.layoutSubtreeIfNeeded()
        }
        try? JSONSerialization.data(withJSONObject: numbers, options: [.sortedKeys]).write(to: folder.appendingPathComponent("chart-numbers.json"))
    }

    func chartPointer() async {
        let model = ChartModel()
        let host = await showChart(SelectingChart(model: model))
        let place = { (x: CGFloat, y: CGFloat) -> CGPoint in
            let rect = self.onScreen(host, host.bounds)
            return CGPoint(x: rect.minX + x, y: rect.minY + 8 + y)
        }
        await record("chart-pointer", 12) {
            model.note("event", "over the bars")
            await play([.move(place(60, 100), 0.05), .wait(0.3), .move(place(260, 100), 1), .wait(0.4), .still("chart-hovered")], into: folder)
            model.note("event", "drag over the bars")
            await play([.down, .move(place(150, 120), 0.5), .up, .wait(0.4)], into: folder)
            model.note("event", "over the line")
            await play([.move(place(100, 324), 0.2), .wait(0.4)], into: folder)
            model.note("event", "drag over the line")
            await play([.down, .move(place(240, 324), 0.6), .wait(0.3), .still("chart-range"), .up, .wait(0.6)], into: folder)
            model.note("event", "over the sectors")
            await play([.move(place(255, 520), 0.2), .wait(0.4), .move(place(150, 560), 0.4), .wait(0.4)], into: folder)
            model.note("event", "click on a sector")
            await play([.down, .wait(0.05), .up, .wait(0.4), .move(place(380, 690), 0.3), .wait(0.3)], into: folder)
        }
        try? JSONSerialization.data(withJSONObject: model.log).write(to: folder.appendingPathComponent("chart-pointer-log.json"))
    }

    // The symbol of Control Center in every weight, to know its sizes.
    func switches() async {
        lines = [sharpen()]
        await pause(1)
        var views: [(NSView, NSRect)] = []
        let weights: [(String, NSFont.Weight)] = [("light", .light), ("regular", .regular), ("medium", .medium), ("semibold", .semibold), ("bold", .bold)]
        for (index, (name, weight)) in weights.enumerated() {
            let configuration = NSImage.SymbolConfiguration(pointSize: 100, weight: weight, scale: .medium)
            guard let image = NSImage(systemSymbolName: "switch.2", accessibilityDescription: nil)?.withSymbolConfiguration(configuration) else { continue }
            lines.append("\(name) size \(image.size) alignment \(numbers(image.alignmentRect))")
            let view = NSImageView(image: image)
            view.imageScaling = .scaleNone
            views.append((view, NSRect(x: 10 + CGFloat(index % 3) * 205, y: 210 - CGFloat(index / 3) * 200, width: 200, height: 190)))
        }
        await show(views)
        lines += views.map { "\(numbers(onScreen($0.0, $0.0.bounds)))" }
        capture([folder.appendingPathComponent("switches.png").path]).waitUntilExit()
        save("switches")
    }

    // Control Center itself: what it has and where, over a plain color and over stripes, and each control under the pointer and pressed.
    func controlCenter() async {
        lines = ["trusted \(AXIsProcessTrusted())", sharpen()]
        await pause(1)
        let song = Song()
        song.play()
        guard let center = NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.controlcenter").first else { return save("controlcenter") }
        let application = AXUIElementCreateApplication(center.processIdentifier)
        let screen = NSScreen.screens[0].frame
        let backing = NSWindow(contentRect: screen, styleMask: .borderless, backing: .buffered, defer: false)
        backing.isReleasedWhenClosed = false
        let plain = AnyView(Color(white: 0.5))
        let stripes = AnyView(VStack(spacing: 0) {
            ForEach(0..<40, id: \.self) { index in [Color.red, .yellow, .green, .blue, .white, .black][index % 6] }
        })
        backing.contentView = NSHostingView(rootView: plain)
        backing.makeKeyAndOrderFront(nil)
        await pause(1)

        let bar = attribute(application, "AXExtrasMenuBar").map { shown(in: $0 as! AXUIElement) } ?? []
        lines += ["bar"] + bar.map(\.line)
        let icon = bar.first { $0.name.lowercased().contains("controlcenter") || $0.name.contains("Control Center") }?.frame
            ?? CGRect(x: screen.width - 200, y: 4, width: 24, height: 22)
        let middle = { (rect: CGRect) in CGPoint(x: rect.midX, y: rect.midY) }
        let away = CGPoint(x: 200, y: screen.height - 200)
        let panel = { () -> [Shown] in
            (attribute(application, kAXWindowsAttribute as String) as? [AXUIElement] ?? []).flatMap { shown(in: $0) }
        }
        let open = [Step.move(middle(icon), 0.2), .wait(0.2), .down, .wait(0.05), .up, .wait(1)]
        let close = [Step.move(away, 0.2), .down, .wait(0.05), .up, .wait(0.8)]

        let kept = lines
        await record("controlcenter-motion", 7) { await play(open + [.wait(0.6)] + close, into: folder) }
        lines = kept
        await play(open + [.move(away, 0.2), .wait(0.4), .still("controlcenter-plain")], into: folder)
        let all = panel()
        lines += ["panel"] + all.map(\.line)
        await play(close, into: folder)
        backing.contentView = NSHostingView(rootView: stripes)
        await play([.wait(0.4)] + open + [.move(away, 0.2), .wait(0.4), .still("controlcenter-stripes")] + close, into: folder)
        backing.contentView = NSHostingView(rootView: plain)

        var places: [CGRect] = []
        for control in all where ["AXCheckBox", "AXButton", "AXSlider", "AXMenuButton", "AXPopUpButton", "AXDisclosureTriangle"].contains(control.role) {
            if control.frame.width > 16, !places.contains(control.frame), places.count < 12 { places.append(control.frame) }
        }
        for (index, rect) in places.enumerated() {
            lines.append("pressed \(index) \(numbers(rect))")
            await play(open + [
                .move(middle(rect), 0.2), .wait(0.4), .still("controlcenter-\(index)-hover"), .down, .wait(0.3), .still("controlcenter-\(index)-press"),
                .up, .wait(1), .still("controlcenter-\(index)-after"),
            ], into: folder)
            lines += panel().map(\.line)
            await play(close + close, into: folder)
        }

        // An application's own popover under its icon in the bar.
        let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
        item.button?.image = NSImage(systemSymbolName: "star", accessibilityDescription: nil)
        await pause(0.6)
        if let button = item.button {
            let popover = NSPopover()
            popover.contentViewController = NSViewController()
            popover.contentViewController?.view = NSView(frame: NSRect(x: 0, y: 0, width: 240, height: 120))
            popover.show(relativeTo: button.bounds, of: button, preferredEdge: .minY)
            await pause(1)
            lines.append("status \(numbers(onScreen(button, button.bounds))) popover \(numbers(popover.contentViewController?.view.window?.frame ?? .zero))")
            capture([folder.appendingPathComponent("controlcenter-status.png").path]).waitUntilExit()
            popover.close()
        }
        NSStatusBar.system.removeStatusItem(item)
        song.player?.stop()
        backing.orderOut(nil)
        save("controlcenter")
    }

    func disclosures() async {
        let state = Disclosure()
        await show([(NSHostingView(rootView: DisclosureScene(state: state)), NSRect(x: 0, y: 0, width: 640, height: 400))])
        capture([folder.appendingPathComponent("disclosure-closed.png").path]).waitUntilExit()
        await record("disclosure", 6) {
            withAnimation { state.network = true }
            await pause(1.2)
            capture([folder.appendingPathComponent("disclosure-open.png").path]).waitUntilExit()
            withAnimation { state.network = false }
            await pause(1.2)
            withAnimation { state.network = true }
            await pause(0.12)
            withAnimation { state.network = false }
            await pause(1)
        }
    }

    func splits() async {
        window.orderOut(nil)
        // AppKit's own, with a sidebar, an inspector and a toolbar.
        let split = NSSplitViewController()
        let page = { (color: NSColor) -> NSViewController in
            let controller = NSViewController()
            let box = NSBox()
            box.boxType = .custom
            box.borderWidth = 0
            box.fillColor = color
            controller.view = box
            return controller
        }
        let outline = Outline(.sourceList)
        let list = NSViewController()
        list.view = outline.scroll
        let sidebar = NSSplitViewItem(sidebarWithViewController: list)
        let inspector = NSSplitViewItem(inspectorWithViewController: page(.clear))
        split.addSplitViewItem(sidebar)
        split.addSplitViewItem(NSSplitViewItem(viewController: page(.systemOrange)))
        split.addSplitViewItem(inspector)
        for (name, controller) in [
            ("appkit", split as NSViewController), ("swiftui", NSHostingController(rootView: SplitScene())),
        ] {
            let other = NSWindow(
                contentRect: NSRect(x: 40, y: 60, width: 940, height: 560),
                styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView], backing: .buffered, defer: false
            )
            other.isReleasedWhenClosed = false
            other.title = "Split"
            other.contentViewController = controller
            if name == "appkit" {
                let toolbar = NSToolbar(identifier: "split")
                toolbar.delegate = self
                other.toolbar = toolbar
            }
            other.setContentSize(NSSize(width: 940, height: 560))
            other.makeKeyAndOrderFront(nil)
            await pause(1.2)
            capture([folder.appendingPathComponent("split-\(name).png").path]).waitUntilExit()
            if let view = other.contentView?.superview {
                lines = describe(view)
                save("split-\(name)-views")
            }
            await record("split-\(name)", 7) {
                let toggle = #selector(NSSplitViewController.toggleSidebar(_:))
                NSApp.sendAction(toggle, to: nil, from: nil)
                await pause(1.2)
                capture([folder.appendingPathComponent("split-\(name)-hidden.png").path]).waitUntilExit()
                NSApp.sendAction(toggle, to: nil, from: nil)
                await pause(1.2)
                if name == "appkit" {
                    inspector.animator().isCollapsed = true
                    await pause(1)
                    // Pulls the divider to both ends.
                    let x = 40 + sidebar.viewController.view.convert(sidebar.viewController.view.bounds, to: nil).maxX
                    await play([
                        .move(CGPoint(x: x, y: 400), 0.1), .wait(0.1), .down, .move(CGPoint(x: x + 260, y: 400), 0.5), .wait(0.2),
                        .move(CGPoint(x: 60, y: 400), 0.7), .wait(0.2), .up, .wait(0.6),
                    ], into: folder)
                }
            }
            other.close()
            await pause(0.3)
        }
    }

    // What lands, several rows at once, and copies.
    func more() async {
        let left = Table(["Inbox", "Drafts", "Sent", "Archive", "Junk", "Trash"], style: .inset, feedback: .regular)
        let right = Table(["One", "Two", "Three"], style: .inset, feedback: .regular, tall: true)
        right.adapts = true
        right.lands = true
        for table in [left, right] { table.log = { [unowned self] in log($0) } }
        await show([
            (left.scroll, NSRect(x: 20, y: 40, width: 280, height: 340)),
            (right.scroll, NSRect(x: 330, y: 40, width: 280, height: 340)),
        ])
        let row = { (table: Table, index: Int, part: CGFloat) -> CGPoint in
            let rect = self.onScreen(table.view, table.view.rect(ofRow: index))
            return CGPoint(x: rect.minX + 60, y: rect.minY + rect.height * part)
        }
        await record("land", 6, rows: right.view) {
            await play([
                .move(row(left, 0, 0.5), 0.1), .wait(0.2), .down, .wait(0.1), .move(row(right, 1, 0.05), 0.5), .wait(1),
                .move(row(right, 2, 0.5), 0.2), .move(row(right, 2, 0.05), 0.2), .wait(0.3), .up, .wait(1.4),
            ], into: folder)
        }
        left.lands = true
        await record("land-reorder", 5, rows: left.view) {
            await play([
                .move(row(left, 0, 0.5), 0.1), .wait(0.2), .down, .wait(0.1), .move(row(left, 4, 0.05), 0.5), .wait(0.4), .up,
                .wait(1.4),
            ], into: folder)
        }
        left.view.allowsMultipleSelection = true
        left.view.selectRowIndexes([0, 1, 3], byExtendingSelection: false)
        left.operation = .copy
        await record("several", 6, rows: left.view) {
            await play([
                .move(row(left, 1, 0.5), 0.1), .wait(0.2), .down, .wait(0.1), .move(row(left, 4, 1), 0.5), .wait(0.6),
                .still("several"), .move(row(right, 1, 0.05), 0.5), .wait(0.8), .still("several-across"),
                .move(CGPoint(x: 900, y: 400), 0.4), .wait(0.2), .up, .wait(1.2),
            ], into: folder)
        }
    }

    func grid() async {
        let grid = Grid()
        grid.scroll.hasVerticalScroller = false
        await show([(grid.scroll, NSRect(x: 20, y: 40, width: 340, height: 340))])
        let place = { (item: Int, part: CGFloat) -> CGPoint in
            let rect = self.onScreen(grid.view, grid.view.layoutAttributesForItem(at: IndexPath(item: item, section: 0))?.frame ?? .zero)
            return CGPoint(x: rect.minX + rect.width * part, y: rect.midY)
        }
        await record("grid", 8) {
            await play([
                .move(place(0, 0.5), 0.1), .wait(0.2), .down, .wait(0.1), .move(place(4, 1.07), 0.6), .wait(0.6), .still("grid-between"),
                .move(place(4, 0.5), 0.2), .wait(0.5), .still("grid-on"), .move(place(4, 0.05), 0.2), .wait(0.5), .still("grid-before"),
                .move(place(6, 1.07), 0.2), .wait(0.5), .still("grid-last"),
            ], into: folder)
            log("hierarchy\n" + describe(grid.scroll).joined(separator: "\n"))
            log("pointer \(place(4, 0.5)) item 4 \(onScreen(grid.view, grid.view.layoutAttributesForItem(at: IndexPath(item: 4, section: 0))?.frame ?? .zero))")
            await play([.move(place(4, 0.5), 0.01), .up, .wait(1)], into: folder)
        }
    }

    // Apple's player over a stream of its own, which has subtitles and other languages: each style at rest, with the
    // pointer on it, and what every button of the floating one opens.
    func player() async {
        let stream = URL(string: "https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_ts/master.m3u8")!
        for (name, style) in [("inline", AVPlayerViewControlsStyle.inline), ("floating", .floating), ("minimal", .minimal)] {
            let view = AVPlayerView()
            view.controlsStyle = style
            view.showsFullScreenToggleButton = true
            view.allowsPictureInPicturePlayback = true
            let player = AVPlayer(url: stream)
            view.player = player
            await player.seek(to: CMTime(seconds: 60, preferredTimescale: 600))
            await show([(view, NSRect(x: 0, y: 0, width: 640, height: 360))])
            await pause(6)
            let area = onScreen(view, view.bounds)
            let middle = CGPoint(x: area.midX, y: area.midY + 40)
            await play([.move(CGPoint(x: 5, y: 400), 0.1), .wait(3), .still("player-\(name)-rest")], into: folder)
            await play([.move(middle, 0.3), .move(CGPoint(x: middle.x + 8, y: middle.y), 0.2), .wait(0.5), .still("player-\(name)")], into: folder)
            lines = describe(window.contentView!)
            save("player-\(name)")
            func buttons(_ view: NSView) -> [NSView] {
                (view is NSButton && !view.isHiddenOrHasHiddenAncestor ? [view] : []) + view.subviews.flatMap(buttons)
            }
            if style != .minimal {
                for (index, button) in buttons(view).enumerated() where index < 12 {
                    let spot = onScreen(button, button.bounds)
                    guard spot.width > 0, area.intersects(spot) else { continue }
                    let at = CGPoint(x: spot.midX, y: spot.midY)
                    // Escape closes what opened, and leaves the full screen.
                    await play([.move(at, 0.2), .wait(0.3), .down, .wait(0.05), .up, .wait(1.2), .still("player-\(name)-button\(index)")], into: folder)
                    for down in [true, false] { CGEvent(keyboardEventSource: nil, virtualKey: 53, keyDown: down)?.post(tap: .cghidEventTap) }
                    await pause(1.2)
                }
            }
            player.pause()
            view.player = nil
        }
    }

    func popover() async {
        let button = NSButton(title: "Show", target: nil, action: nil)
        await show([(button, NSRect(x: 270, y: 340, width: 90, height: 30))])
        let popover = NSPopover()
        popover.behavior = .applicationDefined
        let content = NSViewController()
        content.view = NSView(frame: NSRect(x: 0, y: 0, width: 240, height: 120))
        popover.contentViewController = content
        popover.contentSize = NSSize(width: 240, height: 120)
        popover.show(relativeTo: button.bounds, of: button, preferredEdge: .minY)
        await pause(1)
        capture([folder.appendingPathComponent("popover.png").path]).waitUntilExit()
        await record("popover-size", 4, extra: content.view.window) {
            popover.contentSize = NSSize(width: 240, height: 240)
            await pause(1.2)
            popover.contentSize = NSSize(width: 240, height: 120)
            await pause(1.2)
            popover.close()
            await pause(0.8)
        }
        await record("popover-show", 3) {
            popover.show(relativeTo: button.bounds, of: button, preferredEdge: .minY)
            await pause(1.2)
        }
        popover.close()
        await pause(0.6)
    }

    // A menu taller than the screen and popovers whose list does not fit: how each tells that there is more.
    func overflow() async {
        let button = NSPopUpButton(frame: .zero, pullsDown: true)
        button.addItems(withTitles: ["Show"] + (1...90).map { "Item \($0)" })
        await show([(button, NSRect(x: 270, y: 340, width: 120, height: 30))])
        let place = onScreen(button, button.bounds)
        let screen = NSScreen.screens[0].frame
        let inside = CGPoint(x: place.minX + 40, y: place.maxY + 100)
        // Where the menu ended when it was first recorded.
        let menuBottom = 702.0
        await record("overflow-menu", 15) {
            await play([
                .move(CGPoint(x: place.midX, y: place.midY), 0.1), .wait(0.2), .down, .wait(0.05), .up, .wait(0.8), .still("overflow-menu-top"),
                .move(CGPoint(x: inside.x, y: menuBottom - 12), 0.2), .wait(1.5), .still("overflow-menu-hover"),
                .move(CGPoint(x: inside.x, y: menuBottom - 3), 0.1), .wait(0.5),
                .move(inside, 0.2), .wait(0.2), .scroll(200, 0.5), .wait(0.6), .still("overflow-menu-middle"),
                .move(CGPoint(x: inside.x, y: screen.height - 8), 0.3), .wait(1), .still("overflow-menu-arrow"),
                .move(inside, 0.2), .scroll(4000, 0.5), .wait(0.6), .still("overflow-menu-end"),
                .move(CGPoint(x: place.minX - 100, y: place.maxY + 100), 0.1), .down, .wait(0.05), .up, .wait(0.4),
            ], into: folder)
        }
        let table = Table((1...40).map { "Row \($0)" }, style: .inset, feedback: .regular)
        let plain = NSViewController()
        plain.view = table.scroll
        let rows = ForEach(1...40, id: \.self) { Text("Row \($0)") }
        let contents: [(String, NSViewController)] = [
            ("table", plain),
            ("list", NSHostingController(rootView: List { rows }.frame(width: 260, height: 300))),
            ("sidebar", NSHostingController(rootView: List { rows }.listStyle(.sidebar).frame(width: 260, height: 300))),
            ("scroll", NSHostingController(rootView: ScrollView { LazyVStack(alignment: .leading, spacing: 12) { rows }.padding() }.frame(width: 260, height: 300))),
            ("bars", NSHostingController(rootView: List { rows }
                .safeAreaBar(edge: .top) { Text("Header").font(.headline).padding(10) }
                .safeAreaBar(edge: .bottom) { Text("Footer").padding(10) }
                .frame(width: 260, height: 300))),
        ]
        for (name, controller) in contents {
            let popover = NSPopover()
            popover.behavior = .applicationDefined
            popover.contentViewController = controller
            popover.contentSize = NSSize(width: 260, height: 300)
            popover.show(relativeTo: button.bounds, of: button, preferredEdge: .minY)
            await pause(0.8)
            lines = describe(controller.view)
            save("overflow-\(name)")
            let over = onScreen(controller.view, controller.view.bounds)
            await play([
                .still("overflow-\(name)-top"), .move(CGPoint(x: over.midX, y: over.midY), 0.1), .scroll(207, 0.4), .wait(0.2),
                .still("overflow-\(name)-scrolling"), .wait(1.5), .still("overflow-\(name)-middle"),
                .scroll(4000, 0.4), .wait(2), .still("overflow-\(name)-end"),
            ], into: folder)
            popover.close()
            await pause(0.4)
        }
    }

    // The borders of a field, and the ring of the one being written in.
    func fields() async {
        var views: [(NSView, NSRect)] = []
        for column in 0..<2 {
            for (index, kind) in ["bordered", "square", "rounded", "plain", "search"].enumerated() {
                let field = kind == "search" ? NSSearchField() : NSTextField()
                field.placeholderString = kind
                if column == 1 { field.stringValue = "Text" }
                switch kind {
                case "bordered": field.isBezeled = false; field.isBordered = true
                case "square": field.isBezeled = true; field.bezelStyle = .squareBezel
                case "rounded": field.isBezeled = true; field.bezelStyle = .roundedBezel
                case "plain": field.isBezeled = false; field.isBordered = false
                default: break
                }
                views.append((field, NSRect(x: 20 + 310 * Double(column), y: 340 - 60 * Double(index), width: 280, height: field.fittingSize.height)))
            }
        }
        await show(views)
        lines = describe(window.contentView!)
        save("fields")
        for index in 0..<5 {
            window.makeFirstResponder(views[index].0)
            await pause(0.8)
            capture([folder.appendingPathComponent("fields-\(index).png").path]).waitUntilExit()
        }
        window.makeFirstResponder(nil)
    }

    // Everything that a row of a menu may have.
    func menus() async {
        func item(_ title: String, _ key: String = "", image: String? = nil) -> NSMenuItem {
            let item = NSMenuItem(title: title, action: nil, keyEquivalent: key)
            item.isEnabled = true
            item.image = image.flatMap { NSImage(systemSymbolName: $0, accessibilityDescription: nil) }
            return item
        }
        let submenu = NSMenuItem(title: "Share", action: nil, keyEquivalent: "")
        submenu.submenu = NSMenu()
        submenu.submenu?.items = [item("Messages"), item("Mail"), item("Copy Link")]
        let checked = item("Small")
        checked.state = .on
        let disabled = item("Disabled")
        disabled.isEnabled = false
        let subtitled = item("With a subtitle")
        subtitled.subtitle = "The subtitle"
        let contents: [(String, [NSMenuItem])] = [
            ("plain", [item("Cut"), item("Copy"), .separator(), item("Remove from Control Center")]),
            ("images", [item("Cut", image: "scissors"), item("Copy", image: "doc.on.doc"), .separator(), item("Trash", image: "trash")]),
            ("mixed", [
                item("Cut", "x"), item("Copy", "c", image: "doc.on.doc"), disabled, .separator(), .sectionHeader(title: "Size"), checked, item("Medium"),
                item("Large"), .separator(), subtitled, submenu,
            ]),
        ]
        for (name, items) in contents {
            let button = NSPopUpButton(frame: .zero, pullsDown: true)
            button.menu?.autoenablesItems = false
            button.menu?.items = [item("Show")] + items
            await show([(button, NSRect(x: 60, y: 340, width: 90, height: 30))])
            let place = onScreen(button, button.bounds)
            let first = CGPoint(x: place.minX + 40, y: place.maxY + 20)
            await record("menus-\(name)", 6) {
                await play([
                    .move(CGPoint(x: place.midX, y: place.midY), 0.1), .wait(0.2), .down, .wait(0.05), .up, .wait(0.8), .still("menus-\(name)-open"),
                    .move(first, 0.2), .wait(0.4), .still("menus-\(name)-over"),
                ], into: folder)
                if name == "mixed" {
                    // The last row, whose menu opens beside it.
                    await play([.move(CGPoint(x: first.x, y: first.y + 236), 0.3), .wait(1), .still("menus-\(name)-submenu")], into: folder)
                }
                await play([.move(CGPoint(x: place.minX + 400, y: place.minY), 0.1), .down, .wait(0.05), .up, .wait(0.4)], into: folder)
            }
        }
    }

    // The wheel over a content that has a menu or a popover open.
    func scrolling() async {
        final class Tall: NSView { override var isFlipped: Bool { true } }
        let names: [(String, NSPopover.Behavior?)] = [
            ("menu", nil), ("transient", .transient), ("semitransient", .semitransient), ("defined", .applicationDefined),
        ]
        for (name, behavior) in names {
            let content = Tall(frame: NSRect(x: 0, y: 0, width: 600, height: 2000))
            for index in 0..<60 {
                let label = NSTextField(labelWithString: "Row \(index + 1)")
                label.frame = NSRect(x: 20, y: 32 * Double(index) + 6, width: 200, height: 20)
                content.addSubview(label)
            }
            let button = NSPopUpButton(frame: NSRect(x: 300, y: 120, width: 160, height: 26), pullsDown: false)
            button.addItems(withTitles: ["One", "Two", "Three"])
            content.addSubview(button)
            let scroll = NSScrollView()
            scroll.documentView = content
            scroll.hasVerticalScroller = true
            await show([(scroll, NSRect(x: 0, y: 0, width: 640, height: 420))])
            let popover = NSPopover()
            if let behavior {
                popover.behavior = behavior
                let controller = NSViewController()
                controller.view = NSView(frame: NSRect(x: 0, y: 0, width: 200, height: 100))
                popover.contentViewController = controller
                popover.contentSize = NSSize(width: 200, height: 100)
            }
            let timer = Timer(timeInterval: 1.0 / 60, repeats: true) { [weak self] _ in
                MainActor.assumeIsolated {
                    let frame = popover.contentViewController?.view.window?.frame ?? .zero
                    self?.log("offset \(scroll.contentView.bounds.minY) shown \(popover.isShown) at \(numbers(frame))")
                }
            }
            RunLoop.main.add(timer, forMode: .common)
            let place = onScreen(button, button.bounds)
            let away = CGPoint(x: place.minX - 180, y: place.midY + 120)
            await record("scrolling-\(name)", 7) {
                if behavior == nil {
                    await play([.move(CGPoint(x: place.midX, y: place.midY), 0.1), .wait(0.2), .down, .wait(0.05), .up, .wait(0.8)], into: folder)
                } else {
                    popover.show(relativeTo: button.bounds, of: button, preferredEdge: .maxX)
                    await pause(1)
                }
                log("scroll outside")
                await play([
                    .move(away, 0.2), .wait(0.2), .still("scrolling-\(name)-open"), .scroll(60, 0.5), .wait(0.6), .still("scrolling-\(name)-after"),
                ], into: folder)
                log("scroll over it")
                await play([.move(CGPoint(x: place.midX + 40, y: place.midY + 10), 0.2), .wait(0.2), .scroll(60, 0.5), .wait(0.6), .still("scrolling-\(name)-over")], into: folder)
                log("click outside")
                await play([.move(away, 0.1), .down, .wait(0.05), .up, .wait(0.6)], into: folder)
            }
            timer.invalidate()
            popover.close()
            await pause(0.4)
        }
    }

    // A click on what is behind a menu or a popover, and a source that scrolls out of sight.
    func clicks() async {
        final class Tall: NSView { override var isFlipped: Bool { true } }
        final class Target: NSObject {
            var clicked: () -> Void = {}
            @objc func click() { clicked() }
        }
        for (name, behavior) in [("menu", NSPopover.Behavior?.none), ("transient", .transient), ("semitransient", .semitransient)] {
            let content = Tall(frame: NSRect(x: 0, y: 0, width: 600, height: 3000))
            for index in 0..<90 {
                let label = NSTextField(labelWithString: "Row \(index + 1)")
                label.frame = NSRect(x: 20, y: 32 * Double(index) + 6, width: 60, height: 20)
                content.addSubview(label)
            }
            let source = NSPopUpButton(frame: NSRect(x: 300, y: 120, width: 160, height: 26), pullsDown: false)
            source.addItems(withTitles: ["One", "Two", "Three"])
            let target = Target()
            target.clicked = { [weak self] in self?.log("the button behind was clicked") }
            let behind = NSButton(title: "Behind", target: target, action: #selector(Target.click))
            behind.frame = NSRect(x: 100, y: 240, width: 100, height: 26)
            for view in [source, behind] { content.addSubview(view) }
            let scroll = NSScrollView()
            scroll.documentView = content
            await show([(scroll, NSRect(x: 0, y: 0, width: 640, height: 420))])
            let popover = NSPopover()
            popover.behavior = behavior ?? .transient
            let controller = NSViewController()
            controller.view = NSView(frame: NSRect(x: 0, y: 0, width: 160, height: 100))
            popover.contentViewController = controller
            let timer = Timer(timeInterval: 1.0 / 60, repeats: true) { [weak self] _ in
                MainActor.assumeIsolated {
                    let frame = popover.contentViewController?.view.window?.frame ?? .zero
                    self?.log("offset \(scroll.contentView.bounds.minY) shown \(popover.isShown) at \(numbers(frame))")
                }
            }
            RunLoop.main.add(timer, forMode: .common)
            let place = onScreen(source, source.bounds)
            let other = onScreen(behind, behind.bounds)
            await record("clicks-\(name)", 8) {
                if behavior == nil {
                    await play([.move(CGPoint(x: place.midX, y: place.midY), 0.1), .wait(0.2), .down, .wait(0.05), .up, .wait(0.8)], into: folder)
                } else {
                    popover.show(relativeTo: source.bounds, of: source, preferredEdge: .maxX)
                    await pause(0.8)
                }
                log("press on the button behind")
                await play([.move(CGPoint(x: other.midX, y: other.midY), 0.2), .wait(0.2), .down, .wait(0.4), .still("clicks-\(name)-pressed")], into: folder)
                log("release")
                await play([.move(CGPoint(x: other.midX, y: other.midY), 0.01), .up, .wait(0.6)], into: folder)
                guard behavior != nil else { return }
                popover.show(relativeTo: source.bounds, of: source, preferredEdge: .maxX)
                await pause(0.8)
                log("scroll far away")
                await play([.move(CGPoint(x: other.midX, y: other.midY), 0.1), .scroll(400, 1.5), .wait(0.6), .still("clicks-\(name)-away")], into: folder)
                log("scroll back")
                await play([.scroll(-400, 1.5), .wait(0.6), .still("clicks-\(name)-back")], into: folder)
            }
            timer.invalidate()
            popover.close()
            await pause(0.4)
        }
    }

    // The ring around the controls that take the keyboard, over what they are drawn on.
    // Glass of several sizes over bands of color, and what the system is set to.
    func glass() async {
        let workspace = NSWorkspace.shared
        lines = [
            "reduce transparency \(workspace.accessibilityDisplayShouldReduceTransparency)",
            "reduce motion \(workspace.accessibilityDisplayShouldReduceMotion)",
            "increase contrast \(workspace.accessibilityDisplayShouldIncreaseContrast)",
            "accent \(NSColor.controlAccentColor.usingColorSpace(.sRGB)!) blue \(NSColor.systemBlue.usingColorSpace(.sRGB)!)",
        ]
        let named: [(String, NSColor)] = [
            ("label", .labelColor), ("secondaryLabel", .secondaryLabelColor), ("tertiaryLabel", .tertiaryLabelColor),
            ("quaternaryLabel", .quaternaryLabelColor), ("quinaryLabel", .quinaryLabel), ("text", .textColor), ("placeholder", .placeholderTextColor),
            ("link", .linkColor), ("separator", .separatorColor), ("grid", .gridColor), ("header", .headerTextColor),
            ("window", .windowBackgroundColor), ("control", .controlBackgroundColor), ("underPage", .underPageBackgroundColor),
            ("textBackground", .textBackgroundColor), ("controlColor", .controlColor), ("disabledControlText", .disabledControlTextColor),
            ("selectedContent", .selectedContentBackgroundColor), ("unemphasizedSelectedContent", .unemphasizedSelectedContentBackgroundColor),
            ("selectedText", .selectedTextBackgroundColor), ("focus", .keyboardFocusIndicatorColor), ("fill", .systemFill),
            ("secondaryFill", .secondarySystemFill), ("tertiaryFill", .tertiarySystemFill), ("quaternaryFill", .quaternarySystemFill),
            ("quinaryFill", .quinarySystemFill), ("red", .systemRed), ("green", .systemGreen), ("orange", .systemOrange), ("gray", .systemGray),
            ("blue", .systemBlue), ("accent", .controlAccentColor), ("yellow", .systemYellow), ("teal", .systemTeal), ("pink", .systemPink),
        ]
        NSApp.effectiveAppearance.performAsCurrentDrawingAppearance {
            for (name, color) in named {
                guard let rgb = color.usingColorSpace(.sRGB) else { continue }
                let parts = [rgb.redComponent, rgb.greenComponent, rgb.blueComponent].map { Int(($0 * 255).rounded()) }
                lines.append("color \(name) \(parts) \(String(format: "%.3f", rgb.alphaComponent))")
            }
        }
        for domain in ["-g", "com.apple.universalaccess", "com.apple.Accessibility", "com.apple.WindowManager"] {
            let process = Process(), pipe = Pipe()
            process.executableURL = URL(fileURLWithPath: "/usr/bin/defaults")
            process.arguments = ["read", domain]
            process.standardOutput = pipe
            process.standardError = pipe
            try? process.run()
            let data = pipe.fileHandleForReading.readDataToEndOfFile()
            lines.append("== \(domain)\n" + (String(data: data, encoding: .utf8) ?? ""))
        }
        save("glass-settings")
        let colors: [NSColor] = [.systemRed, .systemGreen, .systemBlue, .systemOrange, .black, .white, .systemGray]
        var views: [(NSView, NSRect)] = colors.enumerated().map { index, color in
            let band = NSBox(frame: .zero)
            band.boxType = .custom
            band.borderWidth = 0
            band.fillColor = color
            return (band, NSRect(x: 0, y: 420 - 60 * Double(index + 1), width: 640, height: 60))
        }
        for (column, style) in [NSGlassEffectView.Style.regular, .clear].enumerated() {
            let x = 20 + 310 * Double(column)
            for (offset, width) in [(0.0, 24.0), (34, 44), (88, 80), (178, 110)] {
                let glass = NSGlassEffectView()
                glass.style = style
                glass.cornerRadius = min(width / 2, 26)
                glass.contentView = NSView()
                views.append((glass, NSRect(x: x + offset, y: 20, width: width, height: 380)))
            }
        }
        await show(views)
        await pause(0.5)
        capture([folder.appendingPathComponent("glass.png").path]).waitUntilExit()
    }

    // Attached to their window, and one on its own, over bands of color.
    func alerts() async {
        let kinds: [(String, String, String, [String], Int)] = [
            ("one", "Title", "A message of one line.", ["OK"], 0),
            ("two", "Delete Photo?", "It will be removed from every device.", ["Delete", "Cancel"], 0),
            ("three", "Save Changes?", "They will be lost if you do not save them, and there is no way to bring them back.", ["Save", "Discard", "Cancel"], 0),
            ("wide", "Allow Access?", "Two long titles do not fit side by side.", ["Allow While Using the App", "Do Not Allow This Time"], 0),
            ("title", "Title Only", "", ["OK"], 0),
            ("fields", "Sign In", "Enter your account.", ["Continue", "Cancel"], 2),
            ("short-two", "Delete It?", "Only one line.", ["Delete", "Cancel"], 0),
            ("title-two", "Delete It?", "", ["Continue", "Cancel"], 0),
            ("long-one", "Title", "A message that needs two lines of the alert.", ["OK"], 0),
            ("short-three", "Save It?", "Only one line.", ["Save", "Discard", "Cancel"], 0),
            ("long-title", "A Title That Needs Two Lines of the Alert", "Only one line.", ["OK"], 0),
        ]
        let colors: [NSColor] = [.systemRed, .systemGreen, .systemBlue, .systemOrange]
        await show((0..<11).map { index in
            let band = NSBox(frame: .zero)
            band.boxType = .custom
            band.borderWidth = 0
            band.fillColor = colors[index % 4]
            return (band, NSRect(x: 0, y: 8 + 38 * Double(index), width: 320, height: 26))
        })
        func make(_ kind: (String, String, String, [String], Int)) -> NSAlert {
            let alert = NSAlert()
            alert.messageText = kind.1
            alert.informativeText = kind.2
            for title in kind.3 {
                let button = alert.addButton(withTitle: title)
                button.hasDestructiveAction = title == "Delete" || title == "Discard"
            }
            if kind.4 > 0 {
                let stack = NSStackView(frame: NSRect(x: 0, y: 0, width: 230, height: 56))
                stack.orientation = .vertical
                for name in ["Name", "Password"] {
                    let field = name == "Name" ? NSTextField() : NSSecureTextField()
                    field.placeholderString = name
                    field.widthAnchor.constraint(equalToConstant: 230).isActive = true
                    stack.addArrangedSubview(field)
                }
                alert.accessoryView = stack
            }
            return alert
        }
        for kind in kinds {
            let alert = make(kind)
            alert.beginSheetModal(for: window) { _ in }
            await pause(1)
            capture([folder.appendingPathComponent("alert-\(kind.0).png").path]).waitUntilExit()
            lines = ["window \(numbers(alert.window.frame)) of \(numbers(window.frame))"] + describe(alert.window.contentView!.superview!)
            save("alert-\(kind.0)")
            window.endSheet(alert.window)
            await pause(0.7)
        }
        let film = make(kinds[1])
        await record("alert-present", 2, extra: film.window) {
            film.beginSheetModal(for: window) { _ in }
            await pause(1)
        }
        await record("alert-dismiss", 2, extra: film.window) {
            film.buttons[1].performClick(nil)
            await pause(1)
        }
        // SwiftUI's, which has fields of its own.
        let state = AlertState()
        await show([(NSHostingView(rootView: AlertView(state: state)), NSRect(x: 0, y: 0, width: 640, height: 420))])
        for (index, count) in [1, 2].enumerated() {
            state.fields = count
            await record("alert-swiftui-\(count)-present", 2) {
                state.shown = true
                await pause(1)
            }
            capture([folder.appendingPathComponent("alert-swiftui-\(count).png").path]).waitUntilExit()
            if let sheet = window.attachedSheet ?? NSApp.windows.first(where: { $0.isVisible && $0 !== window }) {
                lines = ["window \(numbers(sheet.frame)) of \(numbers(window.frame))"] + describe(sheet.contentView!.superview!)
                save("alert-swiftui-\(count)")
            }
            await record("alert-swiftui-\(count)-dismiss", 2) {
                state.shown = false
                await pause(1)
            }
            if index == 0 { await pause(0.5) }
        }
        // Its loop of events does not let the main queue go on unless it starts out of it.
        let free = make(kinds[1])
        RunLoop.main.perform { free.runModal() }
        await pause(1.2)
        capture([folder.appendingPathComponent("alert-free.png").path]).waitUntilExit()
        lines = ["window \(numbers(free.window.frame))"] + describe(free.window.contentView!.superview!)
        save("alert-free")
        free.buttons[1].performClick(nil)
        await pause(0.7)
    }

    func rings() async {
        UserDefaults.standard.set(2, forKey: "AppleKeyboardUIMode")
        let segments = NSSegmentedControl(labels: ["One", "Two"], trackingMode: .selectOne, target: nil, action: nil)
        segments.selectedSegment = 0
        let popUp = NSPopUpButton(frame: .zero, pullsDown: false)
        popUp.addItem(withTitle: "Pop up")
        let glass = NSButton(title: "Glass", target: nil, action: nil)
        glass.bezelStyle = .glass
        let controls: [NSControl] = [
            NSButton(title: "Button", target: nil, action: nil), glass, NSButton(checkboxWithTitle: "Check", target: nil, action: nil),
            NSButton(radioButtonWithTitle: "Radio", target: nil, action: nil), popUp, segments, NSSlider(value: 0.5, minValue: 0, maxValue: 1, target: nil, action: nil),
            NSSwitch(), NSStepper(), NSColorWell(),
        ]
        await show(controls.enumerated().map { index, control in
            let size = control.fittingSize
            return (control, NSRect(x: 30 + 300 * Double(index / 5), y: 350 - 70 * Double(index % 5), width: max(size.width, 60), height: size.height))
        })
        lines = describe(window.contentView!)
        for (index, control) in controls.enumerated() {
            lines.append("\(index) \(type(of: control)) takes the keyboard: \(window.makeFirstResponder(control)) \(control.canBecomeKeyView)")
            await pause(0.6)
            capture([folder.appendingPathComponent("rings-\(index).png").path]).waitUntilExit()
        }
        save("rings")
        window.makeFirstResponder(nil)
    }

    // The loupe that takes a color of the screen, and the panel it is in.
    // The tips of views over several colors, and how they come and go.
    func tips() async {
        let colors: [(String, NSColor)] = [
            ("black", .init(srgbRed: 0, green: 0, blue: 0, alpha: 1)), ("white", .init(srgbRed: 1, green: 1, blue: 1, alpha: 1)),
            ("gray", .init(srgbRed: 0.5, green: 0.5, blue: 0.5, alpha: 1)), ("red", .init(srgbRed: 1, green: 0, blue: 0, alpha: 1)),
            ("green", .init(srgbRed: 0, green: 1, blue: 0, alpha: 1)), ("blue", .init(srgbRed: 0, green: 0, blue: 1, alpha: 1)),
        ]
        let views = colors.enumerated().map { index, color -> (NSView, NSRect) in
            let box = NSBox()
            box.boxType = .custom
            box.borderWidth = 0
            box.fillColor = color.1
            box.toolTip = index == 2 ? "A tip with so many words that it does not fit in one line and has to go on in the next one" : "Tip over \(color.0)"
            return (box, NSRect(x: CGFloat(index % 3) * 213, y: CGFloat(index / 3) * 210, width: 213, height: 210))
        }
        await show(views)
        for (index, color) in colors.enumerated() {
            let place = onScreen(views[index].0, views[index].0.bounds)
            let point = CGPoint(x: place.minX + 50, y: place.midY)
            let steps: [Step] = [.move(CGPoint(x: point.x, y: point.y - 20), 0.2), .wait(0.5), .move(point, 0.1), .wait(3), .still("tips-\(color.0)")]
            if index == 0 {
                await record("tips-motion", 7) { await play(steps + [.move(CGPoint(x: point.x + 10, y: point.y), 0.1), .wait(0.8), .move(CGPoint(x: 20, y: 400), 0.1), .wait(0.8)], into: folder) }
            } else {
                await play(steps, into: folder)
            }
        }
        window.orderOut(nil)
    }

    func sampler() async {
        let picture = NSImageView(image: NSImage(systemSymbolName: "star.fill", accessibilityDescription: nil)!)
        picture.contentTintColor = .systemRed
        picture.imageScaling = .scaleProportionallyUpOrDown
        await show([(picture, NSRect(x: 120, y: 10, width: 400, height: 400))])
        let place = onScreen(picture, picture.bounds)
        let sampler = NSColorSampler()
        await record("sampler", 5) {
            sampler.show { [weak self] color in self?.log("picked \(color.map { "\($0)" } ?? "nothing")") }
            await play([
                .move(CGPoint(x: place.midX, y: place.midY), 0.2), .wait(0.6), .still("sampler-middle"),
                .move(CGPoint(x: place.midX + 100, y: place.midY - 28), 0.4), .wait(0.3), .still("sampler-edge"),
                .down, .wait(0.1), .still("sampler-pressed"), .up, .wait(0.6), .still("sampler-after"),
            ], into: folder)
        }
        NSColorPanel.shared.orderFront(nil)
        await pause(1)
        capture([folder.appendingPathComponent("color-panel.png").path]).waitUntilExit()
        NSColorPanel.shared.orderOut(nil)
        await pause(0.4)
    }
}

@main struct Main {
    @MainActor static func main() {
        setvbuf(stdout, nil, _IOLBF, 0)
        let recorder = Recorder()
        NSApplication.shared.setActivationPolicy(.regular)
        NSApplication.shared.delegate = recorder
        withExtendedLifetime(recorder) { NSApplication.shared.run() }
    }
}
