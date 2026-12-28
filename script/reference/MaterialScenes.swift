//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// What glass makes of the color behind it: every size over plain colors, over an edge and over stripes, at rest and under
// a finger.

import UIKit

// The commands of an edit menu.
private final class Commands: NSObject, UIEditMenuInteractionDelegate {
    func editMenuInteraction(
        _ interaction: UIEditMenuInteraction, menuFor configuration: UIEditMenuConfiguration, suggestedActions: [UIMenuElement]
    ) -> UIMenu? {
        UIMenu(children: ["Share", "Rename"].map { UIAction(title: $0) { _ in } })
    }
}

extension Driver {
    // A glass of each size, regular in the two upper rows, clear and tinted in the lower ones.
    @discardableResult private func glasses(_ page: Page, interactive: Bool = false) -> [UIVisualEffectView] {
        let places: [(CGRect, UIGlassEffect.Style, UIColor?)] = [
            (CGRect(x: 20, y: 90, width: 44, height: 44), .regular, nil),
            (CGRect(x: 90, y: 90, width: 72, height: 72), .regular, nil),
            (CGRect(x: 190, y: 90, width: 88, height: 88), .regular, nil),
            (CGRect(x: 300, y: 90, width: 90, height: 104), .regular, nil),
            (CGRect(x: 20, y: 220, width: 128, height: 128), .regular, nil),
            (CGRect(x: 175, y: 220, width: 200, height: 200), .regular, nil),
            (CGRect(x: 20, y: 460, width: 44, height: 44), .clear, nil),
            (CGRect(x: 90, y: 460, width: 88, height: 88), .clear, nil),
            (CGRect(x: 200, y: 460, width: 180, height: 180), .clear, nil),
            (CGRect(x: 20, y: 680, width: 44, height: 44), .regular, .systemBlue),
            (CGRect(x: 90, y: 680, width: 88, height: 88), .regular, .systemRed),
            (CGRect(x: 200, y: 680, width: 60, height: 60), .regular, UIColor.systemGreen.withAlphaComponent(0.5)),
            (CGRect(x: 290, y: 680, width: 88, height: 88), .clear, .systemBlue),
        ]
        return places.map { frame, style, tint in
            let effect = UIGlassEffect(style: style)
            effect.tintColor = tint
            effect.isInteractive = interactive
            let view = UIVisualEffectView(effect: effect)
            view.frame = frame
            view.cornerConfiguration = .corners(radius: .fixed(min(frame.width, frame.height) >= 104 ? 34 : min(frame.width, frame.height) / 2))
            page.view.addSubview(view)
            return view
        }
    }

    func material() async {
        var colors: [(String, UIColor)] = stride(from: 0, through: 255, by: 32).map { ("\($0)", UIColor(white: CGFloat($0) / 255, alpha: 1)) }
        colors += [
            ("255", .white), ("red", UIColor(red: 1, green: 0, blue: 0, alpha: 1)), ("green", UIColor(red: 0, green: 1, blue: 0, alpha: 1)),
            ("blue", UIColor(red: 0, green: 0, blue: 1, alpha: 1)), ("orange", UIColor(red: 0.8, green: 0.4, blue: 0.2, alpha: 1)),
            ("teal", UIColor(red: 0.2, green: 0.5, blue: 0.6, alpha: 1)),
        ]
        for (name, color) in colors {
            glasses(await page(color))
            await pause(0.6)
            await ask("shot material-" + name)
        }
        // The edges of what is behind, through the middle of the glasses.
        let split = await page(.black)
        for (x, width) in [(42.0, 38.0), (126, 44), (234, 56), (345, 57)] { stripe(split, CGRect(x: x, y: 60, width: width, height: 140)) }
        stripe(split, CGRect(x: 84, y: 200, width: 80, height: 170))
        stripe(split, CGRect(x: 275, y: 200, width: 127, height: 240))
        for y in stride(from: 450.0, to: 650, by: 40) { stripe(split, CGRect(x: 0, y: y, width: 402, height: 20)) }
        glasses(split)
        await pause(0.6)
        await ask("shot material-edges")
        for (name, color) in [("black", UIColor.black), ("gray", UIColor(white: 0.5, alpha: 1)), ("white", .white)] {
            let views = glasses(await page(color), interactive: true)
            await pause(0.4)
            for (size, view) in [("small", views[0]), ("large", views[5])] {
                let finger = Finger(CGPoint(x: view.frame.midX, y: view.frame.midY))
                await finger.hold(0.8)
                await ask("shot material-touched-\(name)-\(size)")
                finger.lift()
                await pause(0.8)
            }
        }
    }

    // The blurs in the order of their styles, five a row, and what vibrancy makes of white over one of them.
    func blurs() async {
        let styles: [UIBlurEffect.Style] = [
            .extraLight, .light, .dark, .regular, .prominent,
            .systemUltraThinMaterial, .systemThinMaterial, .systemMaterial, .systemThickMaterial, .systemChromeMaterial,
            .systemUltraThinMaterialLight, .systemThinMaterialLight, .systemMaterialLight, .systemThickMaterialLight, .systemChromeMaterialLight,
            .systemUltraThinMaterialDark, .systemThinMaterialDark, .systemMaterialDark, .systemThickMaterialDark, .systemChromeMaterialDark,
        ]
        let vibrancies: [UIVibrancyEffectStyle] = [
            .label, .secondaryLabel, .tertiaryLabel, .quaternaryLabel, .fill, .secondaryFill, .tertiaryFill, .separator,
        ]
        let colors: [(String, UIColor)] = [
            ("0", .black), ("128", UIColor(white: 128 / 255, alpha: 1)), ("255", .white),
            ("red", UIColor(red: 1, green: 0, blue: 0, alpha: 1)), ("blue", UIColor(red: 0, green: 0, blue: 1, alpha: 1)),
            ("teal", UIColor(red: 0.2, green: 0.5, blue: 0.6, alpha: 1)),
        ]
        for (name, color) in colors {
            let page = await page(color)
            for (index, style) in styles.enumerated() {
                let view = UIVisualEffectView(effect: UIBlurEffect(style: style))
                view.frame = CGRect(x: 20 + 74 * (index % 5), y: 80 + 74 * (index / 5), width: 64, height: 64)
                page.view.addSubview(view)
            }
            let blur = UIBlurEffect(style: .systemMaterial)
            let material = UIVisualEffectView(effect: blur)
            material.frame = CGRect(x: 20, y: 400, width: 362, height: 170)
            page.view.addSubview(material)
            for (index, style) in vibrancies.enumerated() {
                let view = UIVisualEffectView(effect: UIVibrancyEffect(blurEffect: blur, style: style))
                view.frame = CGRect(x: 15 + 86 * (index % 4), y: 15 + 75 * (index / 4), width: 64, height: 64)
                let block = UIView(frame: view.bounds)
                block.backgroundColor = .white
                view.contentView.addSubview(block)
                material.contentView.addSubview(view)
            }
            await pause(0.6)
            await ask("shot blurs-" + name)
        }
    }

    private func stripe(_ page: Page, _ frame: CGRect) {
        let view = UIView(frame: frame)
        view.backgroundColor = .white
        page.view.addSubview(view)
    }

    // When a row of an open menu lights up, and what the glass does under the finger.
    func menuheld() async {
        for (name, color) in [("dark", UIColor(white: 0.1, alpha: 1)), ("light", UIColor(white: 0.9, alpha: 1))] {
            let page = await page(color)
            let button = UIButton(configuration: .glass())
            button.setTitle("Menu", for: .normal)
            button.menu = UIMenu(children: ["Share", "Rename", "Move", "Delete"].map { UIAction(title: $0) { _ in } })
            button.showsMenuAsPrimaryAction = true
            page.view.addSubview(button)
            button.frame = CGRect(x: 60, y: 120, width: 100, height: 44)
            await pause(0.4)
            await tap(button)
            await pause(1)
            await snap("menuheld-\(name)-rest")
            guard let share = text("Share"), let move = text("Move") else { print("no menu"); continue }
            await record("menuheld-\(name)", 0.8) {
                let finger = Finger(share)
                await finger.hold(1)
                await ask("shot menuheld-\(name)-held")
                await finger.move(to: move, 0.4)
                await finger.hold(0.4)
                await ask("shot menuheld-\(name)-moved")
                await finger.move(to: CGPoint(x: move.x, y: 760), 0.4)
                finger.lift()
            }
            await tap(CGPoint(x: 330, y: 780))
            await pause(1)
        }
    }

    // The pages of the menu of a selection, and a command of it under the finger.
    func editpages() async {
        let page = await page()
        let view = page.place(UITextView(), 300, width: 361, height: 120)
        view.font = .preferredFont(forTextStyle: .body)
        view.text = "The quick brown fox jumps over the lazy dog, and the dog does not mind the fox at all."
        view.becomeFirstResponder()
        await pause(1)
        await doubleTap(CGPoint(x: 206, y: 318))
        await pause(1)
        await snap("editpages-1")
        for number in 2...4 {
            guard let next = named("EditMenuPageButton").last(where: { $0.alpha > 0.5 && $0.frame.minX > 60 }) else { break }
            await record("editpages-\(number)", 0.9) { await tap(middle(next)) }
            await snap("editpages-\(number)")
        }
        await record("editpages-away", 0.9) { await tap(CGPoint(x: 40, y: 480)) }
        await snap("editpages-away")
        if let back = named("EditMenuPageButton").first(where: { $0.alpha > 0.5 }) {
            await record("editpages-back", 0.9) { await tap(middle(back)) }
            await snap("editpages-back")
        }
        if let cell = named("EditMenuListViewCell").first {
            let finger = Finger(middle(cell))
            await finger.hold(0.5)
            await ask("shot editpages-held")
            await finger.move(to: CGPoint(x: 206, y: 700), 0.3)
            finger.lift()
        }
    }

    // Selections of several lines, and the caret of several sizes.
    func selections() async {
        let words = "The quick brown fox jumps over the lazy dog, and the dog does not mind the fox at all.\nShort.\n\nThe last paragraph goes on for two lines as well, more or less."
        for size in [12.0, 17, 28, 40] {
            let page = await page()
            let view = page.place(UITextView(), 300, width: 361, height: 420)
            view.font = .systemFont(ofSize: size)
            view.text = words
            let field = page.place(UITextField(), 120, width: 361, height: 60)
            field.borderStyle = .roundedRect
            field.font = .systemFont(ofSize: size)
            field.text = "Some words"
            field.becomeFirstResponder()
            await pause(0.8)
            await snap("selections-\(Int(size))-field")
            field.selectedTextRange = field.textRange(from: field.beginningOfDocument, to: field.endOfDocument)
            await pause(0.5)
            await snap("selections-\(Int(size))-field-all")
            view.becomeFirstResponder()
            view.selectedRange = NSRange(location: 4, length: 0)
            await pause(0.8)
            await snap("selections-\(Int(size))-caret")
            for (name, range) in [("two", NSRange(location: 4, length: 60)), ("breaks", NSRange(location: 70, length: 40)), ("break", NSRange(location: 80, length: 7))] {
                view.selectedRange = range
                await pause(0.5)
                await snap("selections-\(Int(size))-" + name)
            }
        }
    }

    // How far shorter views are pulled before they refresh.
    func pullshort() async {
        for height in [300.0, 500, 700] {
            let page = await page()
            let rows = Rows(style: .plain)
            rows.refreshControl = UIRefreshControl()
            page.addChild(rows)
            page.view.addSubview(rows.view)
            rows.view.frame = CGRect(x: 0, y: 60, width: 402, height: height)
            rows.didMove(toParent: page)
            await pause(0.6)
            await record("pull-\(Int(height))", 3) {
                let finger = Finger(CGPoint(x: 200, y: 100))
                await finger.move(to: CGPoint(x: 200, y: 860), 3)
                finger.lift()
            }
            rows.refreshControl?.endRefreshing()
        }
    }

    // Tinted glass, in many tints over five grays, and the colors that are missing from the plain glass.
    func tinted() async {
        func rgb(_ red: CGFloat, _ green: CGFloat, _ blue: CGFloat) -> UIColor { UIColor(red: red, green: green, blue: blue, alpha: 1) }
        let tints: [UIColor] = [
            .systemRed, .systemOrange, .systemYellow, .systemGreen, .systemMint, .systemTeal, .systemCyan, .systemBlue,
            .systemIndigo, .systemPurple, .systemPink, .systemBrown, .systemGray, .white, .black, UIColor(white: 0.5, alpha: 1),
            rgb(1, 0, 0), rgb(0, 1, 0), rgb(0, 0, 1), rgb(0.5, 0.25, 0.75), rgb(0.25, 0.5, 0.25), rgb(0.75, 0.5, 0.25),
            UIColor(white: 0.25, alpha: 1), UIColor(white: 0.75, alpha: 1), rgb(0.5, 0, 0), rgb(0, 0, 0.5), rgb(1, 0.5, 0.5),
            rgb(0.5, 0.5, 1), rgb(1, 1, 0), rgb(0, 1, 1),
        ]
        for gray in [0.0, 64, 128, 192, 255] {
            let page = await page(UIColor(white: gray / 255, alpha: 1))
            for (index, tint) in tints.enumerated() {
                for (style, top) in [(UIGlassEffect.Style.regular, 80.0), (.clear, 460.0)] {
                    let effect = UIGlassEffect(style: style)
                    effect.tintColor = tint
                    let view = UIVisualEffectView(effect: effect)
                    view.frame = CGRect(x: 20 + 62 * Double(index % 6), y: top + 62 * Double(index / 6), width: 48, height: 48)
                    view.cornerConfiguration = .capsule()
                    page.view.addSubview(view)
                }
            }
            await pause(1)
            await ask("shot tints-\(Int(gray))")
        }
        for (name, color) in [
            ("red", rgb(1, 0, 0)), ("green", rgb(0, 1, 0)), ("blue", rgb(0, 0, 1)), ("orange", rgb(0.8, 0.4, 0.2)),
            ("teal", rgb(0.2, 0.5, 0.6)), ("purple", rgb(0.6, 0.3, 0.7)),
        ] {
            glasses(await page(color))
            await pause(1)
            await ask("shot tints-over-" + name)
        }
    }
    // A finger that scrolls what is behind a menu or a popover: whether it closes, and whether the content moves.
    func scrollaway() async {
        let commands = Commands()
        var offsets: [String: [Double]] = [:]
        for kind in ["menu", "popover", "context", "arrow", "edit", "text"] {
            let rows = Rows()
            rows.title = "Rows"
            let item = UIBarButtonItem(image: UIImage(systemName: "ellipsis"))
            rows.navigationItem.rightBarButtonItem = item
            if kind == "menu" { item.menu = UIMenu(children: ["Share", "Rename"].map { UIAction(title: $0) { _ in } }) }
            if kind == "context" { rows.menu = UIMenu(children: ["Share", "Rename"].map { UIAction(title: $0) { _ in } }) }
            await show(UINavigationController(rootViewController: rows))
            guard let table = rows.tableView else { continue }
            let width = window.bounds.width
            switch kind {
            case "menu":
                await tap(CGPoint(x: width - 38, y: window.safeAreaInsets.top + 22))
            case "popover":
                let content = UIViewController()
                content.preferredContentSize = CGSize(width: 220, height: 160)
                content.modalPresentationStyle = .popover
                content.popoverPresentationController?.sourceItem = item
                content.popoverPresentationController?.delegate = self
                rows.present(content, animated: true)
            case "context":
                let finger = Finger(CGPoint(x: 100, y: 300))
                await finger.hold(1)
                finger.lift()
            case "arrow":
                let source = UIView(frame: CGRect(x: 60, y: 160, width: 60, height: 40))
                source.backgroundColor = .systemBlue
                table.addSubview(source)
                let content = UIViewController()
                content.preferredContentSize = CGSize(width: 180, height: 120)
                content.modalPresentationStyle = .popover
                content.popoverPresentationController?.sourceView = source
                content.popoverPresentationController?.delegate = self
                rows.present(content, animated: true)
            case "edit":
                let source = UIView(frame: CGRect(x: 60, y: 260, width: 120, height: 40))
                source.backgroundColor = .systemBlue
                table.addSubview(source)
                let menu = UIEditMenuInteraction(delegate: commands)
                source.addInteraction(menu)
                menu.presentEditMenu(with: UIEditMenuConfiguration(identifier: nil, sourcePoint: CGPoint(x: 60, y: 0)))
            default:
                let text = UITextView(frame: CGRect(x: 20, y: 260, width: width - 40, height: 60))
                text.font = .preferredFont(forTextStyle: .body)
                text.text = "The quick brown fox"
                text.isEditable = false
                table.addSubview(text)
                await pause(0.5)
                let finger = Finger(CGPoint(x: 70, y: middle(text).y - 18))
                await finger.hold(1)
                finger.lift()
            }
            await pause(1)
            await snap("scrollaway-\(kind)")
            var seen = [Double(table.contentOffset.y)]
            await record("scrollaway-\(kind)", 1.5) {
                let finger = Finger(CGPoint(x: 120, y: 520))
                for part in 1...10 {
                    await finger.move(to: CGPoint(x: 120, y: 520 - 12 * Double(part)), 0.08)
                    seen.append(Double(table.contentOffset.y))
                }
                await ask("shot scrollaway-\(kind)-dragged")
                finger.lift()
            }
            seen.append(Double(table.contentOffset.y))
            offsets[kind] = seen
            await snap("scrollaway-\(kind)-after")
            window.rootViewController?.dismiss(animated: false)
        }
        save(offsets, "scrollaway-offsets")

    }
}
