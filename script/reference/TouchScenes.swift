//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// The controls that answer to a finger: what they look like at rest, held and after.

import UIKit

// MARK: - Finger

@MainActor final class Finger {
    private let touch: SyntheticTouch
    private var point: CGPoint

    // On the frontmost window that has something there.
    init(_ point: CGPoint) {
        self.point = point
        let window = windows().filter { !$0.isHidden }.sorted { $0.windowLevel < $1.windowLevel }
            .last { $0.hitTest(point, with: nil) != nil } ?? windows()[0]
        touch = SyntheticTouch(at: point, in: window)
    }

    func hold(_ seconds: Double) async {
        let end = CACurrentMediaTime() + seconds
        while CACurrentMediaTime() < end {
            await pause(1.0 / 60)
            touch.stay()
        }
    }

    func move(to end: CGPoint, _ seconds: Double = 0.25) async {
        let start = point
        let began = CACurrentMediaTime()
        var part = 0.0
        while part < 1 {
            await pause(1.0 / 60)
            part = min(1, (CACurrentMediaTime() - began) / seconds)
            point = CGPoint(x: start.x + (end.x - start.x) * part, y: start.y + (end.y - start.y) * part)
            touch.move(to: point)
        }
    }

    func lift() { touch.lift() }
}

@MainActor func tap(_ point: CGPoint) async {
    let finger = Finger(point)
    await finger.hold(0.06)
    finger.lift()
}

@MainActor func tap(_ view: UIView) async { await tap(middle(view)) }

@MainActor func middle(_ view: UIView) -> CGPoint {
    view.convert(CGPoint(x: view.bounds.midX, y: view.bounds.midY), to: nil)
}

// The middle of the last label shown with a text.
@MainActor func text(_ text: String) -> CGPoint? {
    windows().flatMap { all(UILabel.self, in: $0) }.last { $0.text == text && !$0.isHidden && $0.bounds.width > 0 }.map(middle)
}

@MainActor func tap(_ title: String) async {
    guard let point = text(title) else { return print("nothing says \(title)") }
    await tap(point)
}

private func symbol(_ name: String) -> UIImage? { UIImage(systemName: name) }

private let nothing: UIActionHandler = { _ in }

private let tints: [UIColor] = [.systemRed, .systemGreen, .systemBlue, .systemOrange]

extension Driver {
    // MARK: Controls

    func controls() async {
        let page = await page()
        let on = page.place(UISwitch(), 80)
        on.isOn = true
        let off = page.place(UISwitch(), 80, x: 100)
        let disabled = page.place(UISwitch(), 80, x: 200)
        disabled.isOn = true
        disabled.isEnabled = false
        let slider = page.place(UISlider(), 130, width: 300)
        slider.value = 0.4
        let ticks = page.place(UISlider(), 180, width: 300)
        ticks.value = 0.5
        ticks.minimumValueImage = symbol("speaker.fill")
        ticks.maximumValueImage = symbol("speaker.wave.3.fill")
        let stepper = page.place(UIStepper(), 230)
        let segments = page.place(UISegmentedControl(items: ["One", "Two", "Three"]), 280, width: 300)
        segments.selectedSegmentIndex = 0
        let icons = page.place(UISegmentedControl(items: [symbol("list.bullet")!, symbol("square.grid.2x2")!]), 330)
        icons.selectedSegmentIndex = 1
        let progress = page.place(UIProgressView(progressViewStyle: .default), 380, width: 300)
        progress.progress = 0.4
        let dots = page.place(UIPageControl(), 400, width: 200)
        dots.numberOfPages = 5
        dots.currentPage = 1
        let many = page.place(UIPageControl(), 440, width: 200)
        many.numberOfPages = 20
        many.currentPage = 9
        let small = page.place(UIActivityIndicatorView(style: .medium), 480)
        small.startAnimating()
        let large = page.place(UIActivityIndicatorView(style: .large), 480, x: 80)
        large.startAnimating()
        for (index, style) in [UITextField.BorderStyle.roundedRect, .line, .bezel, .none].enumerated() {
            let field = page.place(UITextField(), 530 + 44 * CGFloat(index), width: 300, height: 34)
            field.borderStyle = style
            field.placeholder = "Placeholder"
            field.clearButtonMode = .always
            if index == 0 { field.text = "Text" }
        }
        await pause(0.5)
        await snap("controls")

        await record("switch-tap", 0.9) { await tap(off) }
        let held: [(String, UIView)] = [("switch", on), ("stepper", stepper)]
        for (name, control) in held {
            let from = CGPoint(x: middle(control).x + control.bounds.width / 4, y: middle(control).y)
            var finger: Finger?
            await record(name + "-press", 0.2) {
                finger = Finger(from)
                await finger?.hold(0.6)
            }
            await snap(name + "-held")
            await record(name + "-release", 0.9) {
                await finger?.move(to: CGPoint(x: from.x - 30, y: from.y), 0.3)
                finger?.lift()
            }
        }
        let thumb = slider.thumbRect(forBounds: slider.bounds, trackRect: slider.trackRect(forBounds: slider.bounds), value: slider.value)
        let grabbed = slider.convert(CGPoint(x: thumb.midX, y: thumb.midY), to: nil)
        var finger: Finger?
        await record("slider-press", 0.1) {
            finger = Finger(grabbed)
            await finger?.hold(0.6)
        }
        await snap("slider-held")
        await record("slider-drag", 0.9) {
            await finger?.move(to: CGPoint(x: grabbed.x + 120, y: grabbed.y), 0.4)
            await finger?.hold(0.3)
            finger?.lift()
        }
        let first = segments.convert(CGPoint(x: 50, y: segments.bounds.midY), to: nil)
        await record("segmented-tap", 0.9) { await tap(CGPoint(x: first.x + 200, y: first.y)) }
        segments.selectedSegmentIndex = 0
        await pause(0.5)
        await record("segmented-press", 0.1) {
            finger = Finger(first)
            await finger?.hold(0.6)
        }
        await snap("segmented-held")
        await record("segmented-drag", 0.9) {
            await finger?.move(to: CGPoint(x: first.x + 200, y: first.y), 0.5)
            await finger?.hold(0.2)
            finger?.lift()
        }
        await record("progress", 0.9) { progress.setProgress(0.9, animated: true) }
        await record("page-control-next", 0.9) { await tap(dots.convert(CGPoint(x: dots.bounds.width - 20, y: dots.bounds.midY), to: nil)) }
        await record("page-control-many", 0.9) { many.currentPage = 13 }
        await record("spinner", 1.2) {}

        let wheels = await self.page()
        let picker = wheels.place(UIPickerView(), 100, width: 320, height: 216)
        picker.dataSource = self
        picker.delegate = self
        picker.selectRow(5, inComponent: 0, animated: false)
        await pause(0.4)
        await snap("picker")
        await record("picker-select", 1.2) { picker.selectRow(9, inComponent: 0, animated: true) }
        await record("picker-drag", 2) {
            let finger = Finger(middle(picker))
            await finger.move(to: CGPoint(x: middle(picker).x, y: middle(picker).y - 90), 0.2)
            finger.lift()
        }
    }

    // MARK: Alerts

    func alerts() async {
        let page = await page(.systemGroupedBackground)
        for index in 0..<12 {
            let label = page.place(UILabel(), 70 + 60 * CGFloat(index), width: 360, height: 40)
            label.text = "Behind the alert \(index)"
            label.backgroundColor = tints[index % 4]
        }
        let kinds: [(String, String?, String?, [(String, UIAlertAction.Style)])] = [
            ("one", "Title", "A message of one line.", [("OK", .default)]),
            ("two", "Delete Photo?", "It will be removed from every device.", [("Cancel", .cancel), ("Delete", .destructive)]),
            ("three", "Save Changes?", "They will be lost if you do not save them, and there is no way to bring them back.",
             [("Save", .default), ("Discard", .destructive), ("Cancel", .cancel)]),
            ("title", "Only a Title", nil, [("Cancel", .cancel), ("OK", .default)]),
            ("wide", "Allow Access?", "Two long titles do not fit side by side.",
             [("Allow While Using the App", .default), ("Do Not Allow This Time", .cancel)]),
        ]
        for (name, title, message, actions) in kinds {
            let alert = UIAlertController(title: title, message: message, preferredStyle: .alert)
            for (title, style) in actions { alert.addAction(UIAlertAction(title: title, style: style)) }
            if name == "two" { alert.preferredAction = alert.actions[1] }
            await record("alert-\(name)-present", 1) { page.present(alert, animated: true) }
            await snap("alert-" + name)
            if name == "two", let point = text("Delete") {
                let finger = Finger(point)
                await finger.hold(0.3)
                await snap("alert-two-held")
                if let cancel = text("Cancel") { await finger.move(to: cancel, 0.2) }
                await finger.hold(0.2)
                await snap("alert-two-moved")
                await record("alert-two-choose", 1) { finger.lift() }
            } else {
                await record("alert-\(name)-dismiss", 1) { page.dismiss(animated: true) }
            }
        }
    }

    // MARK: Menus

    private func menu() -> UIMenu {
        let share = UIAction(title: "Share", image: symbol("square.and.arrow.up"), handler: nothing)
        let rename = UIAction(title: "Rename", subtitle: "A second line", image: symbol("pencil"), handler: nothing)
        let off = UIAction(title: "Unavailable", image: symbol("lock"), attributes: .disabled, handler: nothing)
        let delete = UIAction(title: "Delete", image: symbol("trash"), attributes: .destructive, handler: nothing)
        let sort = UIMenu(title: "Sort By", image: symbol("arrow.up.arrow.down"), options: .singleSelection, children: [
            UIAction(title: "Name", state: .on, handler: nothing), UIAction(title: "Date", handler: nothing), UIAction(title: "Size", handler: nothing),
        ])
        let row = UIMenu(options: .displayInline, preferredElementSize: .medium, children: [
            UIAction(title: "Cut", image: symbol("scissors"), handler: nothing), UIAction(title: "Copy", image: symbol("doc.on.doc"), handler: nothing),
            UIAction(title: "Paste", image: symbol("doc.on.clipboard"), handler: nothing),
        ])
        return UIMenu(title: "Title", children: [row, share, rename, off, sort, UIMenu(options: .displayInline, children: [delete])])
    }

    func menus() async {
        let page = await page(.systemGroupedBackground)
        for index in 0..<10 {
            let label = page.place(UILabel(), 160 + 56 * CGFloat(index), width: 360, height: 36)
            label.text = "Behind the menu \(index)"
            label.backgroundColor = tints[index % 4]
        }
        for (name, configuration, origin) in [
            ("top", UIButton.Configuration.glass(), CGPoint(x: 330, y: 90)), ("plain", .plain(), CGPoint(x: 20, y: 90)),
            ("bottom", .filled(), CGPoint(x: 160, y: 760)),
        ] {
            var configuration = configuration
            configuration.image = symbol("ellipsis")
            let button = UIButton(configuration: configuration)
            button.menu = menu()
            button.showsMenuAsPrimaryAction = true
            page.view.addSubview(button)
            button.frame = CGRect(origin: origin, size: CGSize(width: 48, height: 44))
            await pause(0.3)
            await record("menu-\(name)-open", 1.2) { await tap(button) }
            await snap("menu-" + name)
            if name == "top" {
                if let point = text("Share") {
                    let finger = Finger(point)
                    await finger.hold(0.25)
                    await snap("menu-held")
                    if let other = text("Rename") { await finger.move(to: other, 0.25) }
                    await finger.hold(0.2)
                    await snap("menu-moved")
                    await finger.move(to: CGPoint(x: 60, y: 700), 0.25)
                    finger.lift()
                    await pause(0.4)
                }
                await record("menu-submenu-open", 1.2) { await tap("Sort By") }
                await snap("menu-submenu")
                await record("menu-submenu-close", 1.2) { await tap("Sort By") }
            }
            await record("menu-\(name)-close", 1.2) {
                if name == "plain" { await tap("Share") } else { await tap(CGPoint(x: 60, y: name == "top" ? 740 : 120)) }
            }
            await snap("menu-\(name)-closed")
            button.removeFromSuperview()
        }

        let card = page.place(UIImageView(image: symbol("photo.fill")), 300, x: 120, width: 150, height: 150)
        card.backgroundColor = .systemTeal
        card.layer.cornerRadius = 20
        card.isUserInteractionEnabled = true
        card.addInteraction(UIContextMenuInteraction(delegate: self))
        var finger: Finger?
        await record("context-open", 1) {
            finger = Finger(middle(card))
            await finger?.hold(1.1)
        }
        finger?.lift()
        await pause(0.4)
        await snap("context")
        await record("context-close", 1.2) { await tap(CGPoint(x: 30, y: 760)) }
        await snap("context-closed")
    }

    // MARK: Navigation

    func navigation() async {
        let rows = Rows()
        rows.title = "Library"
        rows.navigationItem.largeTitleDisplayMode = .always
        rows.navigationItem.rightBarButtonItem = UIBarButtonItem(image: symbol("ellipsis"), menu: menu())
        rows.navigationItem.leftBarButtonItem = UIBarButtonItem(title: "Edit")
        let navigation = UINavigationController(rootViewController: rows)
        navigation.navigationBar.prefersLargeTitles = true
        await show(navigation)
        await snap("navigation-large")
        await record("navigation-collapse", 1.4) { rows.tableView.setContentOffset(CGPoint(x: 0, y: 200), animated: true) }
        await snap("navigation-collapsed")
        rows.tableView.setContentOffset(CGPoint(x: 0, y: -rows.tableView.adjustedContentInset.top - 60), animated: true)
        await pause(1)
        await record("navigation-menu-open", 1.2) {
            await tap(CGPoint(x: navigation.view.bounds.width - 38, y: navigation.navigationBar.frame.minY + 22))
        }
        await snap("navigation-menu")
        await record("navigation-menu-close", 1.2) { await tap(CGPoint(x: 60, y: 740)) }
        let detail = Rows()
        detail.title = "Detail"
        detail.navigationItem.largeTitleDisplayMode = .never
        detail.navigationItem.rightBarButtonItem = UIBarButtonItem(systemItem: .done)
        await record("navigation-push", 1.2) { navigation.pushViewController(detail, animated: true) }
        await snap("navigation-pushed")
        await record("navigation-pop", 1.2) { navigation.popViewController(animated: true) }
        navigation.pushViewController(detail, animated: false)
        await pause(0.5)
        await record("navigation-swipe", 1.4) {
            let finger = Finger(CGPoint(x: 30, y: 500))
            await finger.move(to: CGPoint(x: 150, y: 500), 0.4)
            await finger.hold(0.4)
            await finger.move(to: CGPoint(x: 330, y: 500), 0.15)
            finger.lift()
        }
    }

    // MARK: Sheets

    private func sheet(_ detents: [UISheetPresentationController.Detent], _ grabber: Bool) -> UIViewController {
        let rows = Rows()
        rows.title = "Places"
        rows.navigationItem.leftBarButtonItem = UIBarButtonItem(systemItem: .close)
        rows.navigationItem.rightBarButtonItem = UIBarButtonItem(systemItem: .done)
        let navigation = UINavigationController(rootViewController: rows)
        navigation.sheetPresentationController?.detents = detents
        navigation.sheetPresentationController?.prefersGrabberVisible = grabber
        return navigation
    }

    // What a sheet of half the screen does under a finger, wherever it is.
    func sheetTouches() async {
        let page = await page()
        page.place(UILabel(), 200, width: 300, height: 30).text = "Behind the sheet"
        page.present(sheet([.medium(), .large()], true), animated: true)
        await pause(1)
        guard let shown = page.presentedViewController?.view, let row = text("Row 3"), let title = text("Places") else { return print("no sheet") }
        let top = shown.convert(CGPoint(x: shown.bounds.midX, y: 8), to: nil)
        // Where its glass turns into a background, on the way up and at rest there.
        let finger = Finger(title)
        await record("sheettouch-heights", 7) {
            for step in 1...8 {
                await finger.move(to: CGPoint(x: title.x, y: title.y - 42 * CGFloat(step)), 0.2)
                await finger.hold(0.6)
                await snap("sheettouch-height-\(step)")
            }
        }
        await finger.move(to: title, 0.4)
        await finger.hold(0.3)
        finger.lift()
        await pause(1)
        for (name, point) in [("row", row), ("title", title), ("done", CGPoint(x: 364, y: title.y))] {
            await record("sheettouch-\(name)", 0.8) {
                let finger = Finger(point)
                await finger.hold(0.5)
                if name == "row" { await snap("sheettouch-row-held") }
                finger.lift()
            }
        }
        for (name, start, by) in [("content", row, -120.0), ("down", title, 60), ("up", title, -120)] {
            await record("sheettouch-\(name)-drag", 1.2) {
                let finger = Finger(start)
                await finger.move(to: CGPoint(x: start.x, y: start.y + by), 0.4)
                await finger.hold(0.4)
                await finger.move(to: start, 0.4)
                await finger.hold(0.2)
                finger.lift()
            }
        }
        await record("sheettouch-flick", 1.4) {
            let finger = Finger(title)
            await finger.move(to: CGPoint(x: title.x, y: title.y - 160), 0.12)
            finger.lift()
        }
        page.dismiss(animated: false)
        await pause(0.4)
    }

    func detents() async {
        let page = await page()
        page.place(UILabel(), 200, width: 300, height: 30).text = "Behind the sheet"
        await record("sheet-large-present", 1.2) { page.present(sheet([.large()], false), animated: true) }
        await snap("sheet-large")
        await record("sheet-large-dismiss", 1.2) { page.dismiss(animated: true) }
        await record("sheet-medium-present", 1.2) { page.present(sheet([.medium(), .large()], true), animated: true) }
        await snap("sheet-medium")
        guard let shown = page.presentedViewController?.view else { return print("no sheet") }
        let top = shown.convert(CGPoint(x: shown.bounds.midX, y: 8), to: nil)
        await record("sheet-drag", 1.4) {
            let finger = Finger(top)
            await finger.move(to: CGPoint(x: top.x, y: top.y - 200), 0.5)
            await finger.hold(0.2)
            await finger.move(to: CGPoint(x: top.x, y: 80), 0.2)
            finger.lift()
        }
        await snap("sheet-dragged")
        await record("sheet-throw", 1.4) {
            let finger = Finger(CGPoint(x: top.x, y: 70))
            await finger.move(to: CGPoint(x: top.x, y: 700), 0.25)
            finger.lift()
        }
        page.dismiss(animated: false)
        await pause(0.4)
    }

    // MARK: Lists

    func lists() async {
        let rows = SwipeRows(style: .insetGrouped)
        rows.title = "Rows"
        await show(UINavigationController(rootViewController: rows))
        func row(_ index: Int) -> CGPoint {
            rows.tableView.cellForRow(at: IndexPath(row: index, section: 0)).map(middle) ?? .zero
        }
        await record("row-press", 0.6) {
            let finger = Finger(row(1))
            await finger.hold(0.25)
            finger.lift()
        }
        rows.tableView.deselectRow(at: IndexPath(row: 1, section: 0), animated: false)
        for (name, distance) in [("trailing", CGFloat(-160)), ("leading", 100)] {
            let start = CGPoint(x: row(2).x + (distance < 0 ? 120 : -120), y: row(2).y)
            await record("swipe-\(name)-open", 1) {
                let finger = Finger(start)
                await finger.move(to: CGPoint(x: start.x + distance, y: start.y), 0.3)
                finger.lift()
            }
            await snap("swipe-" + name)
            await record("swipe-\(name)-close", 1) { rows.tableView.setEditing(false, animated: true) }
        }
        let start = CGPoint(x: row(4).x + 150, y: row(4).y)
        await record("swipe-full", 1.2) {
            let finger = Finger(start)
            await finger.move(to: CGPoint(x: 20, y: start.y), 0.4)
            finger.lift()
        }
        rows.setEditing(true, animated: false)
        await pause(0.5)
        await snap("rows-editing")
        let handle = CGPoint(x: rows.view.bounds.width - 40, y: row(1).y)
        await record("rows-reorder", 1.2) {
            let finger = Finger(handle)
            await finger.hold(0.4)
            await finger.move(to: CGPoint(x: handle.x, y: row(4).y), 0.5)
            await finger.hold(0.4)
            finger.lift()
        }
    }

    // MARK: Text

    func texts() async {
        let page = await page()
        let field = page.place(UITextField(), 100, width: 361, height: 40)
        field.borderStyle = .roundedRect
        field.text = "Some words to select"
        let view = page.place(UITextView(), 160, width: 361, height: 160)
        view.font = .systemFont(ofSize: 17)
        view.isFindInteractionEnabled = true
        view.allowsEditingTextAttributes = true
        view.text = "The quick brown fox jumps over the lazy dog, and the dog does not mind the fox at all."
        await pause(0.3)
        await record("field-focus", 1.4) { await tap(CGPoint(x: field.frame.maxX - 30, y: field.frame.midY)) }
        await snap("field-focused")
        view.becomeFirstResponder()
        await pause(1)
        let word = CGPoint(x: view.frame.minX + 60, y: view.frame.minY + 18)
        await record("text-loupe", 0.2) {
            let finger = Finger(word)
            await finger.hold(0.8)
            await finger.move(to: CGPoint(x: word.x + 150, y: word.y), 0.6)
            await finger.hold(0.2)
            await ask("shot text-loupe-held")
            finger.lift()
        }
        await pause(1)
        await snap("text-menu")
        view.selectedRange = NSRange(location: 4, length: 11)
        view.findInteraction?.presentFindNavigator(showingReplace: true)
        await pause(1.4)
        await snap("find")
        view.findInteraction?.dismissFindNavigator()
        await pause(0.8)
        view.resignFirstResponder()

        let panel = UITextFormattingViewController(configuration: UITextFormattingViewController.Configuration())
        panel.formattingDescriptor = UITextFormattingViewController.FormattingDescriptor()
        panel.modalPresentationStyle = .popover
        panel.popoverPresentationController?.sourceView = field
        panel.popoverPresentationController?.delegate = self
        await record("formatting-present", 1.4) { page.present(panel, animated: true) }
        await snap("formatting")
        page.dismiss(animated: false)
        await pause(0.5)
        let sheet = UITextFormattingViewController(configuration: UITextFormattingViewController.Configuration())
        page.present(sheet, animated: true)
        await pause(1.4)
        await snap("formatting-sheet")
        page.dismiss(animated: false)
        await pause(0.5)
        await record("share-present", 2) { page.present(UIActivityViewController(activityItems: ["Text"], applicationActivities: nil), animated: true) }
        await snap("share")
    }

    // The tab bar under a finger.
    func tabTouches() async {
        let tabs = UITabBarController()
        tabs.viewControllers = [("Home", "house"), ("Browse", "square.grid.2x2"), ("Library", "books.vertical")].map { title, image in
            let rows = Rows()
            rows.title = title
            let navigation = UINavigationController(rootViewController: rows)
            navigation.tabBarItem = UITabBarItem(title: title, image: symbol(image), tag: 0)
            return navigation
        }
        await show(tabs)
        guard let first = text("Home"), let last = text("Library") else { return print("no tabs") }
        await record("tabs-tap", 1.2) { await tap(last) }
        await record("tabs-tap-back", 1.2) { await tap(first) }
        var finger: Finger?
        await record("tabs-press", 0.1) {
            finger = Finger(first)
            await finger?.hold(0.6)
        }
        await snap("tabs-held")
        await record("tabs-drag", 1.2) {
            await finger?.move(to: last, 0.6)
            await finger?.hold(0.2)
            finger?.lift()
        }
    }
}

extension Driver: UIPickerViewDataSource, UIPickerViewDelegate, UIContextMenuInteractionDelegate {
    func numberOfComponents(in picker: UIPickerView) -> Int { 2 }
    func pickerView(_ picker: UIPickerView, numberOfRowsInComponent component: Int) -> Int { 24 }
    func pickerView(_ picker: UIPickerView, titleForRow row: Int, forComponent component: Int) -> String? { "Row \(row + 1)" }

    func contextMenuInteraction(_ interaction: UIContextMenuInteraction, configurationForMenuAtLocation location: CGPoint) -> UIContextMenuConfiguration? {
        UIContextMenuConfiguration(identifier: nil, previewProvider: nil) { _ in self.menu() }
    }
}

private final class SwipeRows: UITableViewController {
    private var titles = (1...12).map { "Row \($0)" }

    override func tableView(_ table: UITableView, numberOfRowsInSection section: Int) -> Int { titles.count }
    override func tableView(_ table: UITableView, canMoveRowAt path: IndexPath) -> Bool { true }
    override func tableView(_ table: UITableView, moveRowAt from: IndexPath, to: IndexPath) {
        titles.insert(titles.remove(at: from.row), at: to.row)
    }
    override func tableView(_ table: UITableView, cellForRowAt path: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell()
        cell.textLabel?.text = titles[path.row]
        cell.accessoryType = .disclosureIndicator
        return cell
    }
    override func tableView(_ table: UITableView, trailingSwipeActionsConfigurationForRowAt path: IndexPath) -> UISwipeActionsConfiguration? {
        let delete = UIContextualAction(style: .destructive, title: "Delete") { [weak self] _, _, done in
            self?.titles.remove(at: path.row)
            table.deleteRows(at: [path], with: .automatic)
            done(true)
        }
        delete.image = UIImage(systemName: "trash")
        let more = UIContextualAction(style: .normal, title: "More") { _, _, done in done(true) }
        return UISwipeActionsConfiguration(actions: [delete, more])
    }
    override func tableView(_ table: UITableView, leadingSwipeActionsConfigurationForRowAt path: IndexPath) -> UISwipeActionsConfiguration? {
        let pin = UIContextualAction(style: .normal, title: "Pin") { _, _, done in done(true) }
        pin.backgroundColor = .systemOrange
        pin.image = UIImage(systemName: "pin.fill")
        return UISwipeActionsConfiguration(actions: [pin])
    }
}
