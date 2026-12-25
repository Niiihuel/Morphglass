//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// The controls that only SwiftUI has.

import SwiftUI

@MainActor final class ReferenceModel: ObservableObject {
    @Published var value = 64.0
    @Published var expanded = false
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

extension Driver {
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

private final class TableRows: UITableViewController {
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
