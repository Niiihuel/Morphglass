//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// The controls that only SwiftUI has.

import SwiftUI

@MainActor final class ReferenceModel: ObservableObject {
    @Published var value = 64.0
    @Published var expanded = false
    @Published var asking = false
    @Published var path: [Int] = []
}

private struct GaugePage: View {
    @ObservedObject var model: ReferenceModel
    private let heat = Gradient(colors: [.green, .yellow, .orange, .red])

    private func gauge<Style: GaugeStyle>(_ style: Style) -> some View {
        Gauge(value: model.value, in: 0...100) { Text("Title") } currentValueLabel: { Text("\(Int(model.value))") }
            minimumValueLabel: { Text("0") } maximumValueLabel: { Text("100") }
            .gaugeStyle(style)
    }

    var body: some View {
        VStack(spacing: 24) {
            gauge(.linearCapacity)
            gauge(.accessoryLinear)
            gauge(.accessoryLinear).tint(heat)
            gauge(.accessoryLinearCapacity).tint(.green)
            HStack(spacing: 24) {
                gauge(.accessoryCircular)
                gauge(.accessoryCircular).tint(heat)
                gauge(.accessoryCircularCapacity).tint(.pink)
                Gauge(value: model.value, in: 0...100) { Text("AQI") } currentValueLabel: { Text("64") }
                    .gaugeStyle(.accessoryCircular).tint(.blue)
            }
        }
        .padding()
    }
}

private struct GroupPage: View {
    @ObservedObject var model: ReferenceModel

    var body: some View {
        VStack(spacing: 20) {
            GroupBox("Settings") {
                DisclosureGroup("Network", isExpanded: $model.expanded) {
                    Toggle("Wi-Fi", isOn: .constant(true))
                    Toggle("Bluetooth", isOn: .constant(true))
                }
                Text("Below")
            }
            GroupBox { Text("Without a title") }
            DisclosureGroup("Outside of a box", isExpanded: .constant(false)) { Text("Content") }
            ControlGroup {
                Button("Undo", systemImage: "arrow.uturn.backward") {}
                Button("Redo", systemImage: "arrow.uturn.forward") {}
                Button("Share", systemImage: "square.and.arrow.up") {}
            }
            ControlGroup("Edit") {
                Button("Cut") {}
                Button("Copy") {}
                Button("Paste") {}
            }
            HStack {
                Link("Website", destination: URL(string: "https://example.com")!)
                PasteButton(payloadType: String.self) { _ in }
                ShareLink(item: "Text")
                RenameButton()
            }
            LabeledContent("Label", value: "Value")
        }
        .padding()
    }
}

private struct ButtonPage: View {
    var body: some View {
        VStack(spacing: 16) {
            ForEach([ControlSize.mini, .small, .regular, .large, .extraLarge], id: \.self) { size in
                HStack {
                    Button("Bordered") {}.buttonStyle(.bordered)
                    Button("Prominent") {}.buttonStyle(.borderedProminent)
                    Button("Glass") {}.buttonStyle(.glass)
                    Button("Glass") {}.buttonStyle(.glassProminent)
                }
                .controlSize(size)
            }
        }
        .padding()
    }
}

private struct FormPage: View {
    @State private var on = true
    @State private var choice = 1
    @State private var date = Date(timeIntervalSince1970: 1_798_200_000)

    private func picker(_ title: String) -> some View {
        Picker(title, selection: $choice) { ForEach(1..<4) { Text("Option \($0)").tag($0) } }
    }

    var body: some View {
        Form {
            Section("Header") {
                Toggle("Toggle", isOn: $on)
                LabeledContent("Label", value: "Value")
                picker("Menu")
                picker("Segmented").pickerStyle(.segmented)
                DatePicker("Date", selection: $date)
                Stepper("Stepper", value: $choice, in: 1...3)
                DisclosureGroup("Disclosure") { Text("Content") }
            }
            Section { picker("Inline").pickerStyle(.inline) } footer: { Text("Footer") }
        }
    }
}

// A group that opens among the rows of a form.
private struct OpenFormPage: View {
    @ObservedObject var model: ReferenceModel

    var body: some View {
        Form {
            Section {
                Text("Above")
                DisclosureGroup("Disclosure", isExpanded: $model.expanded) {
                    Text("First")
                    Toggle("Second", isOn: .constant(true))
                }
                Text("Below")
            }
            Section { Text("Another section") }
        }
    }
}

private struct SharingPage: View {
    var body: some View {
        VStack(spacing: 24) {
            PasteButton(payloadType: String.self) { _ in }
            PasteButton(payloadType: String.self) { _ in }.labelStyle(.iconOnly)
            RenameButton().renameAction {}
            ShareLink(item: "Text")
        }
    }
}

// Glass that joins and splits, as a menu of buttons does.
private struct GlassPage: View {
    @ObservedObject var model: ReferenceModel
    @Namespace private var names

    var body: some View {
        ZStack {
            LinearGradient(colors: [.blue, .purple, .orange], startPoint: .top, endPoint: .bottom).ignoresSafeArea()
            GlassEffectContainer(spacing: 24) {
                HStack(spacing: 24) {
                    Image(systemName: "pencil").frame(width: 64, height: 64).glassEffect(.regular.interactive())
                        .glassEffectID("first", in: names)
                    if model.expanded {
                        Image(systemName: "eraser").frame(width: 64, height: 64).glassEffect(.regular.interactive())
                            .glassEffectID("second", in: names)
                    }
                }
                .font(.title)
            }
        }
        .confirmationDialog("Delete Photo?", isPresented: $model.asking, titleVisibility: .visible) {
            Button("Delete", role: .destructive) {}
            Button("Duplicate") {}
        } message: { Text("It will be removed from every device.") }
    }
}

// The same with glass that does not react to touches, more of it, and the other ways to come and go.
private struct GlassPartsPage: View {
    @ObservedObject var model: ReferenceModel
    let glass: Glass
    let transition: GlassEffectTransition
    let reach: CGFloat
    let symbols: [String]
    @Namespace private var names

    var body: some View {
        ZStack {
            LinearGradient(colors: [.blue, .purple, .orange], startPoint: .top, endPoint: .bottom).ignoresSafeArea()
            GlassEffectContainer(spacing: reach) {
                HStack(spacing: 24) {
                    ForEach(model.expanded ? symbols : [symbols[0]], id: \.self) { symbol in
                        Image(systemName: symbol).frame(width: 64, height: 64).glassEffect(glass)
                            .glassEffectID(symbol, in: names).glassEffectTransition(transition)
                    }
                }
                .font(.title)
            }
        }
    }
}

private struct ZoomPage: View {
    @ObservedObject var model: ReferenceModel
    @Namespace private var names

    var body: some View {
        NavigationStack(path: $model.path) {
            VStack {
                RoundedRectangle(cornerRadius: 20).fill(.teal).frame(width: 140, height: 140)
                    .matchedTransitionSource(id: 1, in: names)
                Text("Card")
            }
            .navigationTitle("Cards")
            .navigationDestination(for: Int.self) { id in
                Color.teal.ignoresSafeArea().navigationTitle("Detail").navigationTransition(.zoom(sourceID: id, in: names))
            }
        }
    }
}

private struct AllEffectsPage: View {
    @ObservedObject var model: ReferenceModel

    func cell(_ content: some View) -> some View { content.frame(width: 120, height: 64) }

    func swapped(_ off: String, _ on: String) -> Image { Image(systemName: model.expanded ? on : off) }

    var body: some View {
        HStack(spacing: 0) {
            VStack(spacing: 0) {
                Group {
                    cell(Image(systemName: "star.fill").symbolEffect(.bounce.down, value: model.value))
                    cell(Image(systemName: "star.fill").symbolEffect(.bounce, options: .repeat(2), value: model.value))
                    cell(Image(systemName: "bell.fill").symbolEffect(.wiggle.clockwise, value: model.value))
                    cell(Image(systemName: "bell.fill").symbolEffect(.wiggle, value: model.value))
                    cell(Image(systemName: "arrow.up").symbolEffect(.wiggle.up, value: model.value))
                    cell(Image(systemName: "arrow.left").symbolEffect(.wiggle.left, value: model.value))
                }
                Group {
                    cell(Image(systemName: "star.fill").symbolEffect(.wiggle.counterClockwise, value: model.value))
                    cell(Image(systemName: "heart.fill").symbolEffect(.breathe.plain, isActive: model.expanded))
                    cell(Image(systemName: "heart.fill").symbolEffect(.breathe.pulse, isActive: model.expanded))
                    cell(Image(systemName: "arrow.clockwise").symbolEffect(.rotate.counterClockwise, value: model.value))
                    cell(Image(systemName: "arrow.clockwise").symbolEffect(.rotate, isActive: model.expanded))
                    cell(Image(systemName: "arrow.clockwise").symbolEffect(.rotate, options: .repeat(.continuous), isActive: model.expanded))
                }
            }
            VStack(spacing: 0) {
                Group {
                    cell(Image(systemName: "star.fill").symbolEffect(.scale.up, isActive: model.expanded))
                    cell(Image(systemName: "star.fill").symbolEffect(.scale.down, isActive: model.expanded))
                    cell(Image(systemName: "star.fill").symbolEffect(.scale, isActive: model.expanded))
                    cell(Image(systemName: "star.fill").symbolEffect(.disappear, isActive: model.expanded))
                    cell(Image(systemName: "star.fill").symbolEffect(.disappear.up, isActive: model.expanded))
                    cell(Image(systemName: "star.fill").symbolEffect(.disappear.down, isActive: model.expanded))
                }
                Group {
                    cell(swapped("play.fill", "pause.fill").contentTransition(.symbolEffect(.replace.upUp)))
                    cell(swapped("play.fill", "pause.fill").contentTransition(.symbolEffect(.replace.offUp)))
                    cell(swapped("play.fill", "pause.fill").contentTransition(.symbolEffect(.replace.downUp)))
                    cell(swapped("mic", "mic.slash").contentTransition(.symbolEffect(.replace)))
                    cell(Group { if model.expanded { Image(systemName: "star.fill").transition(.symbolEffect(.appear)) } })
                    cell(Group { if model.expanded { Image(systemName: "star.fill").transition(.symbolEffect(.appear.up)) } })
                }
            }
            VStack(spacing: 0) {
                Group {
                    cell(Image(systemName: "wifi").symbolEffect(.variableColor, isActive: model.expanded))
                    cell(Image(systemName: "wifi").symbolEffect(.variableColor.cumulative, isActive: model.expanded))
                    cell(Image(systemName: "wifi").symbolEffect(.variableColor.iterative.reversing, isActive: model.expanded))
                    cell(Image(systemName: "wifi").symbolEffect(.variableColor.cumulative.reversing, isActive: model.expanded))
                    cell(Image(systemName: "wifi").symbolEffect(.variableColor.iterative.hideInactiveLayers, isActive: model.expanded))
                    cell(Image(systemName: "wifi").symbolEffect(.variableColor.cumulative.hideInactiveLayers, isActive: model.expanded))
                }
                Group {
                    cell(Image(systemName: "checkmark").symbolEffect(.drawOff, isActive: model.expanded))
                    cell(Image(systemName: "scribble").symbolEffect(.drawOn, isActive: model.expanded))
                    cell(Image(systemName: "heart.fill").symbolEffect(.variableColor, isActive: model.expanded))
                    cell(Image(systemName: "speaker.wave.3.fill").symbolEffect(.variableColor, isActive: model.expanded))
                    cell(Image(systemName: "star.fill").symbolEffect(.bounce, options: .speed(2), value: model.value))
                    cell(Image(systemName: "chevron.right").symbolEffect(.wiggle.forward, value: model.value))
                }
            }
        }
        .font(.largeTitle)
    }
}

private struct EffectsPage: View {
    @ObservedObject var model: ReferenceModel

    var body: some View {
        VStack(spacing: 30) {
            Image(systemName: "bell.fill").symbolEffect(.bounce, value: model.value)
            Image(systemName: "heart.fill").symbolEffect(.pulse, isActive: model.expanded)
            Image(systemName: "wifi").symbolEffect(.variableColor.iterative, isActive: model.expanded)
            Image(systemName: "arrow.clockwise").symbolEffect(.rotate, value: model.value)
            Image(systemName: "mic").symbolEffect(.wiggle, value: model.value)
            Image(systemName: "lungs.fill").symbolEffect(.breathe, isActive: model.expanded)
            Image(systemName: model.expanded ? "pause.fill" : "play.fill").contentTransition(.symbolEffect(.replace))
            Text("\(Int(model.value))").contentTransition(.numericText(value: model.value)).monospacedDigit()
        }
        .font(.largeTitle)
    }
}

extension Driver {
    func glass() async {
        let model = ReferenceModel()
        await show(UIHostingController(rootView: GlassPage(model: model)))
        await snap("glass")
        await record("glass-split", 1.4) { withAnimation { model.expanded = true } }
        await snap("glass-split")
        await record("glass-join", 1.4) { withAnimation { model.expanded = false } }
        await record("glass-press", 1) { await tap(CGPoint(x: window.bounds.midX, y: window.bounds.midY)) }
        await record("dialog-present", 1.2) { model.asking = true }
        await snap("dialog")
        await record("dialog-dismiss", 1.2) { model.asking = false }
    }

    func glassParts() async {
        let two = ["pencil", "eraser"]
        let kinds: [(String, Glass, GlassEffectTransition, CGFloat, [String])] = [
            ("still", .regular, .matchedGeometry, 24, two), ("many", .regular, .matchedGeometry, 24, two + ["scissors", "folder"]),
            ("far", .regular, .matchedGeometry, 8, two), ("made", .regular, .materialize, 24, two),
            ("madeflex", .regular.interactive(), .materialize, 24, two),
        ]
        for (name, glass, transition, reach, symbols) in kinds {
            let model = ReferenceModel()
            await show(UIHostingController(rootView: GlassPartsPage(
                model: model, glass: glass, transition: transition, reach: reach, symbols: symbols)))
            await record("glassparts-\(name)-split", 1.4) { withAnimation { model.expanded = true } }
            await snap("glassparts-\(name)")
            await record("glassparts-\(name)-join", 1.4) { withAnimation { model.expanded = false } }
        }
    }

    func zoom() async {
        let model = ReferenceModel()
        await show(UIHostingController(rootView: ZoomPage(model: model)))
        await snap("zoom")
        await record("zoom-in", 1.4) { model.path = [1] }
        await snap("zoom-in")
        await record("zoom-out", 1.4) { model.path = [] }
    }

    func effects() async {
        let model = ReferenceModel()
        await show(UIHostingController(rootView: EffectsPage(model: model)))
        await snap("effects")
        await record("effects", 2.4) { withAnimation { model.value = 128; model.expanded = true } }
        await record("effects-back", 1.6) { withAnimation { model.value = 9; model.expanded = false } }
    }

    // Every variant, in cells of one size.
    func allEffects() async {
        let model = ReferenceModel()
        await show(UIHostingController(rootView: AllEffectsPage(model: model)))
        await snap("alleffects")
        await record("alleffects", 4.6) { withAnimation { model.value = 128; model.expanded = true } }
        await snap("alleffects-on")
        await record("alleffects-back", 2.6) { withAnimation { model.value = 9; model.expanded = false } }
    }

    func swiftUI() async {
        let model = ReferenceModel()
        await show(UIHostingController(rootView: GaugePage(model: model)))
        await snap("swiftui-gauge")
        await record("swiftui-gauge-change", 1.2) { withAnimation { model.value = 15 } }
        await show(UIHostingController(rootView: GroupPage(model: model)))
        await snap("swiftui-group")
        await record("swiftui-group-open", 1.2) { withAnimation { model.expanded = true } }
        await snap("swiftui-group-open")
        await record("swiftui-group-close", 1.2) { withAnimation { model.expanded = false } }
        await show(UIHostingController(rootView: ButtonPage()))
        await snap("swiftui-button")
        await show(UIHostingController(rootView: FormPage()))
        await snap("swiftui-form")
    }

    // What the scenes of texts and SwiftUI left out.
    func remaining() async {
        let model = ReferenceModel()
        await show(UIHostingController(rootView: OpenFormPage(model: model)))
        await snap("form-closed")
        await record("form-open", 1.2) { withAnimation { model.expanded = true } }
        await snap("form-opened")
        await record("form-close", 1.2) { withAnimation { model.expanded = false } }
        UIPasteboard.general.string = "copied"
        await show(UIHostingController(rootView: SharingPage()))
        await pause(0.6)
        await snap("sharing-buttons")

        let page = await page()
        let view = page.place(UITextView(), 160, width: 361, height: 160)
        view.font = .systemFont(ofSize: 17)
        view.isFindInteractionEnabled = true
        view.text = "The quick brown fox jumps over the lazy dog, and the dog does not mind the fox at all."
        view.becomeFirstResponder()
        await pause(1)
        await record("find-present", 1.4) { view.findInteraction?.presentFindNavigator(showingReplace: false) }
        await snap("find-alone")
        view.findInteraction?.searchText = "fox"
        view.findInteraction?.updateResultCount()
        await pause(0.8)
        await snap("find-results")
        view.findInteraction?.findNext()
        await pause(0.8)
        await snap("find-next")
        await record("find-dismiss", 1.2) { view.findInteraction?.dismissFindNavigator() }
        view.resignFirstResponder()
        await pause(0.8)

        let items: [(String, [Any])] = [
            ("text", ["The quick brown fox jumps over the lazy dog"]),
            ("url", [URL(string: "https://developer.apple.com/design/")!]),
        ]
        for (name, shared) in items {
            page.present(UIActivityViewController(activityItems: shared, applicationActivities: nil), animated: true)
            await pause(3)
            await snap("share-\(name)")
            let finger = Finger(CGPoint(x: 201, y: 560))
            await finger.move(to: CGPoint(x: 201, y: 300), 0.4)
            await finger.hold(0.2)
            finger.lift()
            await pause(1)
            await snap("share-\(name)-raised")
            await tap(CGPoint(x: 201, y: 80))
            await pause(1.2)
            await snap("share-\(name)-outside")
            page.dismiss(animated: false)
            await pause(0.5)
        }

        let configuration = UIFontPickerViewController.Configuration()
        configuration.includeFaces = true
        page.present(UIFontPickerViewController(configuration: configuration), animated: true)
        await pause(3)
        await snap("font-faces")
        await tap(CGPoint(x: 360, y: 370))
        await pause(1.2)
        await snap("font-faces-opened")
    }

    func table() async {
        for (name, style) in [("plain", UITableView.Style.plain), ("grouped", .grouped), ("inset", .insetGrouped)] {
            let rows = TableRows(style: style)
            rows.title = "Rows"
            rows.navigationItem.rightBarButtonItem = rows.editButtonItem
            await show(UINavigationController(rootViewController: rows))
            await snap("table-" + name)
            await record("table-\(name)-edit", 1) { rows.setEditing(true, animated: true) }
            await snap("table-\(name)-editing")
            await record("table-\(name)-done", 1) { rows.setEditing(false, animated: true) }
        }
    }
}

final class TableRows: UITableViewController {
    private let styles: [UITableViewCell.CellStyle] = [.default, .value1, .value2, .subtitle]

    override func numberOfSections(in table: UITableView) -> Int { 6 }
    override func tableView(_ table: UITableView, numberOfRowsInSection section: Int) -> Int { styles.count }
    override func tableView(_ table: UITableView, titleForHeaderInSection section: Int) -> String? { "Section \(section + 1)" }
    override func tableView(_ table: UITableView, titleForFooterInSection section: Int) -> String? { section == 0 ? "Footer" : nil }
    override func sectionIndexTitles(for table: UITableView) -> [String]? { style == .plain ? ["A", "B", "C", "D", "E", "F"] : nil }
    override func tableView(_ table: UITableView, canMoveRowAt path: IndexPath) -> Bool { true }
    override func tableView(_ table: UITableView, moveRowAt from: IndexPath, to: IndexPath) {}
    override func tableView(_ table: UITableView, cellForRowAt path: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell(style: styles[path.row], reuseIdentifier: nil)
        cell.textLabel?.text = "Title"
        cell.detailTextLabel?.text = "Detail"
        cell.accessoryType = [.disclosureIndicator, .checkmark, .detailButton, .none][path.row]
        return cell
    }

    private var style: UITableView.Style { tableView.style }
}

private struct SearchTabPage: View {
    @State var text = ""
    @State var chosen = 0
    var body: some View {
        TabView(selection: $chosen) {
            ForEach(0..<3, id: \.self) { index in
                Tab("Page \(index)", systemImage: "star", value: index) {
                    NavigationStack { List(0..<40, id: \.self) { Text("Row \($0)") } }
                }
            }
            Tab(value: 9, role: .search) {
                NavigationStack { List(0..<40, id: \.self) { Text("Found \($0)") }.navigationTitle("Search") }
            }
        }
        .searchable(text: $text)
    }
}

@MainActor func searchTabPage() -> UIViewController { UIHostingController(rootView: SearchTabPage()) }
