//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Shows AppKit's own table, collection view and popover, drags their items with the mouse and records what they look
// like, so that this kit's match them on the desktop. script/reference-mac/run.sh runs it.

import AppKit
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
    case wait(Double)
    case still(String)
}

// In the coordinates of the screen, from its top left. Not on the main thread, which follows the drag.
func play(_ steps: [Step], into folder: URL) async {
    await withCheckedContinuation { (done: CheckedContinuation<Void, Never>) in
        Thread.detachNewThread {
            var at = CGPoint.zero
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
                case .down:
                    pressed = true
                    post(.leftMouseDown)
                case .up:
                    pressed = false
                    post(.leftMouseUp)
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
                await outlines()
                await disclosures()
                await splits()
                await more()
                await tables()
                await grid()
                await popover()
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
        let frame = window.convertToScreen(view.convert(rect, to: nil))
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
