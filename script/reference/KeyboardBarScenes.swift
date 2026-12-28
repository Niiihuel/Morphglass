//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// What an application puts over the system's keyboard, and what it puts in its place.

import SwiftUI
import UIKit

@MainActor private final class KeyboardModel: ObservableObject {
    @Published var focused: Int?
}

private struct KeyboardBarPage: View {
    @ObservedObject var model: KeyboardModel
    @FocusState private var focused: Int?
    @State private var texts = ["Name", "", "12"]
    let kind: Int

    var body: some View {
        List {
            ForEach(0..<3) { index in
                TextField("Field \(index)", text: $texts[index])
                    .keyboardType(index == 2 ? .numberPad : .default)
                    .focused($focused, equals: index)
            }
            ForEach(0..<20) { index in
                Text("Row \(index)").listRowBackground([Color.red, .green, .blue, .orange][index % 4])
            }
        }
        .toolbar {
            ToolbarItemGroup(placement: .keyboard) {
                if kind == 0 {
                    Button("Previous", systemImage: "chevron.up") {}
                    Button("Next", systemImage: "chevron.down") {}
                    Spacer()
                }
                if kind == 1 { Spacer() }
                if kind == 2 {
                    Button("Bold") {}
                    Text("A text")
                    Spacer()
                    Button("Off") {}.disabled(true)
                }
                Button("Done") { focused = nil }
            }
        }
        .onChange(of: model.focused) { focused = $0 }
    }
}

extension Driver {
    func keyboardBar() async {
        for kind in 0..<3 {
            let model = KeyboardModel()
            await show(UIHostingController(rootView: KeyboardBarPage(model: model, kind: kind)))
            await record("keyboardbar-\(kind)-open", 1.2) { model.focused = 0 }
            await snap("keyboardbar-\(kind)")
            if kind == 0 {
                await record("keyboardbar-number", 1) { model.focused = 2 }
                await snap("keyboardbar-number")
            }
            await record("keyboardbar-\(kind)-close", 1) { model.focused = nil }
        }

        let tints = [UIColor.systemRed, .systemGreen, .systemBlue, .systemOrange]
        for name in ["toolbar", "plain", "tall"] {
            let page = await colorfulPage(tints)
            let field = page.place(UITextField(), 100, width: 300, height: 34)
            field.borderStyle = .roundedRect
            if name == "toolbar" {
                let bar = UIToolbar(frame: CGRect(x: 0, y: 0, width: 320, height: 44))
                bar.items = [
                    UIBarButtonItem(image: UIImage(systemName: "chevron.up"), style: .plain, target: nil, action: nil),
                    UIBarButtonItem(image: UIImage(systemName: "chevron.down"), style: .plain, target: nil, action: nil),
                    .flexibleSpace(), UIBarButtonItem(systemItem: .done),
                ]
                field.inputAccessoryView = bar
            } else {
                let view = UIView(frame: CGRect(x: 0, y: 0, width: 320, height: name == "tall" ? 120 : 44))
                view.backgroundColor = .systemPurple.withAlphaComponent(0.6)
                field.inputAccessoryView = view
            }
            await record("accessory-\(name)-open", 1.2) { field.becomeFirstResponder() }
            await snap("accessory-\(name)")
            await record("accessory-\(name)-close", 1) { field.resignFirstResponder() }
        }

        // A keyboard of the application's own, in place of the system's, and with a bar over it.
        for (name, style) in [("keyboard", UIInputView.Style.keyboard), ("default", .default)] {
            let page = await colorfulPage(tints)
            let field = page.place(UITextField(), 100, width: 300, height: 34)
            field.borderStyle = .roundedRect
            let own = UIInputView(frame: CGRect(x: 0, y: 0, width: 320, height: 220), inputViewStyle: style)
            for index in 0..<6 {
                let key = UIButton(configuration: .filled(), primaryAction: UIAction(title: "\(index)") { _ in UIDevice.current.playInputClick() })
                key.frame = CGRect(x: 16 + 124 * CGFloat(index % 3), y: 16 + 60 * CGFloat(index / 3), width: 112, height: 48)
                own.addSubview(key)
            }
            field.inputView = own
            await record("inputview-\(name)-open", 1.2) { field.becomeFirstResponder() }
            await snap("inputview-\(name)")
            await record("inputview-\(name)-swap", 1.2) {
                field.inputView = nil
                field.reloadInputViews()
            }
            await record("inputview-\(name)-back", 1.2) {
                field.inputView = own
                field.reloadInputViews()
            }
            await record("inputview-\(name)-close", 1) { field.resignFirstResponder() }
        }
    }

    private func colorfulPage(_ tints: [UIColor]) async -> Page {
        let page = await page()
        for index in 0..<16 {
            page.place(UIView(), 160 + 44 * CGFloat(index), x: 0, width: page.view.bounds.width, height: 44).backgroundColor = tints[index % 4]
        }
        return page
    }
}
