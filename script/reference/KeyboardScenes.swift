//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// How the system talks to a view that takes text: which calls the keys of a hardware keyboard become, in what order, and what
// repeats; how the keyboard comes and goes; what reading the pasteboard asks. It is all in the scene's log.

import UIKit

@MainActor private let began = CACurrentMediaTime()
@MainActor private func log(_ line: String) { print(String(format: "%7.3f ", CACurrentMediaTime() - began) + line) }

final class PlainPosition: UITextPosition {
    let offset: Int
    init(_ offset: Int) { self.offset = offset }
}

final class PlainRange: UITextRange {
    let range: NSRange
    init(_ range: NSRange) { self.range = range }
    override var start: UITextPosition { PlainPosition(range.location) }
    override var end: UITextPosition { PlainPosition(range.location + range.length) }
    override var isEmpty: Bool { range.length == 0 }
}

// The least that takes text, and says what it is asked.
final class PlainInput: UIView, UITextInput {
    var text = NSMutableString(string: "Some words to change")
    var selected = NSRange(location: 20, length: 0)
    var marked: NSRange?
    var chatty = false
    var takesActions = false
    var keyboardType = UIKeyboardType.default
    var returnKeyType = UIReturnKeyType.default
    var isSecureTextEntry = false
    weak var inputDelegate: UITextInputDelegate?
    lazy var tokenizer: UITextInputTokenizer = UITextInputStringTokenizer(textInput: self)
    var markedTextStyle: [NSAttributedString.Key: Any]?

    private func offset(_ position: UITextPosition?) -> Int { (position as? PlainPosition)?.offset ?? 0 }
    private func range(_ range: UITextRange?) -> NSRange { (range as? PlainRange)?.range ?? NSRange(location: 0, length: 0) }
    private func asked(_ line: String) { if chatty { log("    " + line) } }
    private func replace(_ range: NSRange, _ new: String) {
        text.replaceCharacters(in: range, with: new)
        selected = NSRange(location: range.location + (new as NSString).length, length: 0)
        marked = nil
    }

    override var canBecomeFirstResponder: Bool { true }
    override func canPerformAction(_ action: Selector, withSender sender: Any?) -> Bool {
        let known = [#selector(copy(_:)), #selector(paste(_:)), #selector(cut(_:)), #selector(selectAll(_:))].contains(action)
        return known ? takesActions : super.canPerformAction(action, withSender: sender)
    }
    override func copy(_ sender: Any?) { log("copy: from \(sender.map { "\(type(of: $0))" } ?? "nil")") }
    override func cut(_ sender: Any?) { log("cut:") }
    override func paste(_ sender: Any?) { log("paste:") }
    override func selectAll(_ sender: Any?) { log("selectAll:") }
    override func pressesBegan(_ presses: Set<UIPress>, with event: UIPressesEvent?) {
        for press in presses { log("pressesBegan \(press.key.map { "\($0.keyCode.rawValue) \($0.modifierFlags.rawValue) \($0.characters.debugDescription)" } ?? "?")") }
        super.pressesBegan(presses, with: event)
    }
    override func pressesEnded(_ presses: Set<UIPress>, with event: UIPressesEvent?) {
        for press in presses { log("pressesEnded \(press.key.map { "\($0.keyCode.rawValue)" } ?? "?")") }
        super.pressesEnded(presses, with: event)
    }

    var hasText: Bool { text.length > 0 }
    func insertText(_ new: String) {
        log("insertText \(new.debugDescription)")
        replace(marked ?? selected, new)
    }
    func deleteBackward() {
        log("deleteBackward")
        replace(selected.length > 0 ? selected : NSRange(location: max(0, selected.location - 1), length: min(1, selected.location)), "")
    }
    func text(in wanted: UITextRange) -> String? {
        asked("text in \(range(wanted))")
        return text.substring(with: NSIntersectionRange(range(wanted), NSRange(location: 0, length: text.length)))
    }
    func replace(_ wanted: UITextRange, withText new: String) {
        log("replace \(range(wanted)) \(new.debugDescription)")
        replace(range(wanted), new)
    }
    var selectedTextRange: UITextRange? {
        get { PlainRange(selected) }
        set {
            log("select \(range(newValue))")
            selected = range(newValue)
        }
    }
    var markedTextRange: UITextRange? { marked.map(PlainRange.init) }
    func setMarkedText(_ new: String?, selectedRange: NSRange) {
        log("mark \(new?.debugDescription ?? "nil") \(selectedRange)")
        let start = (marked ?? selected).location
        replace(marked ?? selected, new ?? "")
        marked = NSRange(location: start, length: ((new ?? "") as NSString).length)
        selected = NSRange(location: start + selectedRange.location, length: selectedRange.length)
    }
    func unmarkText() {
        log("unmark")
        marked = nil
    }
    var beginningOfDocument: UITextPosition { PlainPosition(0) }
    var endOfDocument: UITextPosition { PlainPosition(text.length) }
    func textRange(from: UITextPosition, to: UITextPosition) -> UITextRange? {
        PlainRange(NSRange(location: min(offset(from), offset(to)), length: abs(offset(to) - offset(from))))
    }
    func position(from: UITextPosition, offset moved: Int) -> UITextPosition? {
        let there = offset(from) + moved
        return there < 0 || there > text.length ? nil : PlainPosition(there)
    }
    func position(from: UITextPosition, in direction: UITextLayoutDirection, offset moved: Int) -> UITextPosition? {
        log("position from \(offset(from)) towards \(direction.rawValue) by \(moved)")
        return position(from: from, offset: direction == .left || direction == .up ? -moved : moved)
    }
    func compare(_ one: UITextPosition, to other: UITextPosition) -> ComparisonResult {
        offset(one) < offset(other) ? .orderedAscending : offset(one) > offset(other) ? .orderedDescending : .orderedSame
    }
    func offset(from: UITextPosition, to: UITextPosition) -> Int { offset(to) - offset(from) }
    func position(within wanted: UITextRange, farthestIn direction: UITextLayoutDirection) -> UITextPosition? {
        log("position within \(range(wanted)) towards \(direction.rawValue)")
        return direction == .left || direction == .up ? wanted.start : wanted.end
    }
    func characterRange(byExtending position: UITextPosition, in direction: UITextLayoutDirection) -> UITextRange? { nil }
    func baseWritingDirection(for position: UITextPosition, in direction: UITextStorageDirection) -> NSWritingDirection { .natural }
    func setBaseWritingDirection(_ direction: NSWritingDirection, for range: UITextRange) {}
    func firstRect(for wanted: UITextRange) -> CGRect {
        asked("firstRect \(range(wanted))")
        return CGRect(x: 10 * range(wanted).location, y: 0, width: 10 * range(wanted).length, height: 20)
    }
    func caretRect(for position: UITextPosition) -> CGRect {
        asked("caretRect \(offset(position))")
        return CGRect(x: 10 * offset(position), y: 0, width: 2, height: 20)
    }
    func selectionRects(for range: UITextRange) -> [UITextSelectionRect] { [] }
    func closestPosition(to point: CGPoint) -> UITextPosition? { PlainPosition(min(text.length, max(0, Int(point.x / 10)))) }
    func closestPosition(to point: CGPoint, within range: UITextRange) -> UITextPosition? { closestPosition(to: point) }
    func characterRange(at point: CGPoint) -> UITextRange? { nil }
}

extension Driver {
    func keyboard() async {
        let center = NotificationCenter.default
        for name in [UIResponder.keyboardWillShowNotification, UIResponder.keyboardWillHideNotification, UIResponder.keyboardWillChangeFrameNotification, UIResponder.keyboardDidChangeFrameNotification] {
            center.addObserver(forName: name, object: nil, queue: .main) { note in
                let info = note.userInfo ?? [:]
                let line = "\(name.rawValue) \(info[UIResponder.keyboardFrameBeginUserInfoKey] ?? "") -> \(info[UIResponder.keyboardFrameEndUserInfoKey] ?? "") \(info[UIResponder.keyboardAnimationDurationUserInfoKey] ?? "") curve \(info[UIResponder.keyboardAnimationCurveUserInfoKey] ?? "")"
                MainActor.assumeIsolated { log(line) }
            }
        }
        let page = await page()
        for (name, input) in [("field", UITextField()), ("search", UISearchTextField()), ("view", UITextView()), ("search bar", UISearchBar().searchTextField)] as [(String, UITextInputTraits)] {
            log("\(name): keyboard \(input.keyboardType?.rawValue ?? -1) return \(input.returnKeyType?.rawValue ?? -1) capitals \(input.autocapitalizationType?.rawValue ?? -1) corrects \(input.autocorrectionType?.rawValue ?? -1) enables return \(input.enablesReturnKeyAutomatically ?? false)")
        }
        let input = PlainInput()
        page.place(input, 120, width: 361, height: 40)
        log("# opens")
        input.chatty = true
        input.becomeFirstResponder()
        await pause(1.5)
        input.chatty = false
        await snap("keyboard")
        log("# number pad, return is search")
        input.keyboardType = .numberPad
        input.reloadInputViews()
        await pause(1)
        await snap("keyboard-number")
        input.keyboardType = .default
        input.returnKeyType = .search
        input.reloadInputViews()
        await pause(1)
        await snap("keyboard-search")
        log("# secret")
        input.isSecureTextEntry = true
        input.reloadInputViews()
        await pause(1)
        await snap("keyboard-secret")
        input.isSecureTextEntry = false
        input.reloadInputViews()
        log("# closes")
        input.resignFirstResponder()
        await pause(1)
        input.becomeFirstResponder()
        await pause(1)
        let left = 0x50, up = 0x52, delete = 0x2a, escape = 0x29, tab = 0x2b, enter = 0x28, command = 0xe3, shift = 0xe1, option = 0xe2
        func type(_ name: String, _ keys: [Int], held: Double = 0.05) async {
            log("# \(name)")
            for key in keys { SyntheticKey.send(key, down: true) }
            await pause(held)
            for key in keys.reversed() { SyntheticKey.send(key, down: false) }
            await pause(0.4)
        }
        await type("a", [0x04])
        await snap("keyboard-hardware")
        await type("a held", [0x04], held: 1.5)
        await type("left", [left])
        await type("left held", [left], held: 1.5)
        await type("shift left", [shift, left])
        await type("option left", [option, left])
        await type("command left", [command, left])
        await type("up", [up])
        await type("delete", [delete])
        await type("delete held", [delete], held: 1.5)
        await type("option delete", [option, delete])
        await type("command delete", [command, delete])
        await type("forward delete", [0x4c])
        await type("escape", [escape])
        await type("tab", [tab])
        await type("return", [enter])
        await type("home", [0x4a])
        await type("option e, e", [option, 0x08])
        await type("e", [0x08])
        await type("command c, no actions", [command, 0x06])
        input.takesActions = true
        await type("command c", [command, 0x06])
        await type("command v", [command, 0x19])
        await type("command a", [command, 0x04])
        await type("command z", [command, 0x1d])
        await type("command f", [command, 0x09])
        input.resignFirstResponder()
        await pause(0.5)
        await type("a, nobody first", [0x04])

        // What another application copied (run.sh does it); nobody answers the question.
        await ask("copy")
        log("# pasteboard: strings \(UIPasteboard.general.hasStrings) providers \(UIPasteboard.general.itemProviders.count)")
        let provider = UIPasteboard.general.itemProviders.first
        _ = provider?.loadObject(ofClass: NSString.self) { text, error in
            Task { @MainActor in log("loaded \(text.debugDescription) \(error.debugDescription) ") }
        }
        log("asked")
        await pause(2)
        log("still runs")
        await snap("pasteboard")
    }
}
