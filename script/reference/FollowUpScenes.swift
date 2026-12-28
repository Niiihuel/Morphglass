//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// What the first recordings left without an answer: the edit menu, the colors of a selection, pulling a list with a finger,
// the pickers that open.

import UIKit

@MainActor func doubleTap(_ point: CGPoint, _ times: Int = 2) async {
    for index in 0..<times {
        if index > 0 { await pause(0.08) }
        await tap(point)
    }
}

extension Driver {
    // MARK: Text

    func editing() async {
        let words = "The quick brown fox jumps over the lazy dog, and the dog does not mind the fox at all."
        let page = await page()
        let field = page.place(UITextField(), 120, width: 361, height: 40)
        field.borderStyle = .roundedRect
        field.text = "Some words to select"
        let secret = page.place(UITextField(), 180, width: 361, height: 40)
        secret.borderStyle = .roundedRect
        secret.isSecureTextEntry = true
        secret.text = "password"
        let view = page.place(UITextView(), 300, width: 361, height: 120)
        view.font = .preferredFont(forTextStyle: .body)
        view.text = words
        view.becomeFirstResponder()
        await pause(1)
        let word = CGPoint(x: view.frame.minX + 60, y: view.frame.minY + 18)
        await record("edit-word", 1.2) { await doubleTap(word) }
        await snap("edit-word")
        // The end's handle goes over the words, and back over the start.
        if let end = named("LollipopView").filter({ $0.window != nil && !$0.isHidden && $0.bounds.width > 0 }).last {
            let point = CGPoint(x: middle(end).x, y: middle(end).y + 8)
            await record("edit-handle", 1) {
                let finger = Finger(point)
                await finger.hold(0.2)
                await finger.move(to: CGPoint(x: point.x + 120, y: point.y), 0.5)
                await ask("shot edit-handle-held")
                finger.lift()
            }
            await snap("edit-handle")
        }
        await record("edit-collapse", 1) { await tap(CGPoint(x: word.x + 180, y: word.y + 20)) }
        await snap("edit-tapped")
        await pause(0.6)
        await record("edit-caret", 1) { await tap(CGPoint(x: word.x + 180, y: word.y + 20)) }
        await snap("edit-caret")
        await tap(CGPoint(x: word.x + 180, y: word.y + 20))
        await pause(1)
        await snap("edit-caret-again")
        await record("edit-held", 0.8) {
            let finger = Finger(word)
            await finger.hold(1)
            finger.lift()
        }
        await snap("edit-held")
        await doubleTap(word, 3)
        await pause(1)
        await snap("edit-paragraph")
        await doubleTap(CGPoint(x: field.frame.minX + 60, y: field.frame.midY))
        await pause(1.2)
        await snap("edit-field")
        await doubleTap(CGPoint(x: secret.frame.minX + 40, y: secret.frame.midY))
        await pause(1.2)
        await snap("edit-secret")
        for (name, tint) in [("red", UIColor.systemRed), ("green", .systemGreen), ("label", .label), ("indigo", .systemIndigo)] {
            let other = await self.page()
            let text = other.place(UITextView(), 300, width: 361, height: 120)
            text.font = .preferredFont(forTextStyle: .body)
            text.text = words
            text.tintColor = tint
            text.becomeFirstResponder()
            await pause(0.8)
            await snap("edit-tint-\(name)-caret")
            text.selectedRange = NSRange(location: 4, length: 11)
            await pause(0.6)
            await snap("edit-tint-\(name)")
        }
    }

    // MARK: Lists

    // How far a finger pulls before the list refreshes, printed in the scene's log.
    func pulling() async {
        for title in [nil, "Updating"] as [String?] {
            let rows = Rows()
            rows.title = "Rows"
            let control = UIRefreshControl()
            control.attributedTitle = title.map { NSAttributedString(string: $0) }
            rows.refreshControl = control
            await show(UINavigationController(rootViewController: rows))
            let table = rows.tableView!
            let top = table.contentOffset.y
            control.addAction(UIAction { _ in print("refresh at \(top - table.contentOffset.y) of \(title ?? "none")") }, for: .valueChanged)
            let name = title == nil ? "pull" : "pull-title"
            await record(name, 3) {
                let start = CGPoint(x: 200, y: 260)
                let finger = Finger(start)
                await finger.move(to: CGPoint(x: 200, y: 660), 2.4)
                await finger.hold(0.3)
                finger.lift()
            }
            print("resting at \(top - table.contentOffset.y)")
            await snap(name + "-refreshing")
            await record(name + "-end", 1.4) { control.endRefreshing() }
        }
    }

    // MARK: Pickers

    func opened() async {
        let page = await page()
        let day = page.place(picker(.date, .compact), 120)
        let time = page.place(picker(.time, .compact), 480)
        await record("compact-date-open", 1.2) { await tap(CGPoint(x: day.frame.maxX - 50, y: day.frame.midY)) }
        await snap("compact-date")
        await record("compact-date-close", 1.2) { await tap(CGPoint(x: 360, y: 760)) }
        await record("compact-time-open", 1.2) { await tap(CGPoint(x: time.frame.maxX - 50, y: time.frame.midY)) }
        await snap("compact-time")
        await tap(CGPoint(x: 360, y: 100))
        await pause(1)
        let other = await self.page()
        let well = other.place(UIColorWell(), 120)
        well.selectedColor = .systemTeal
        await record("color-open", 3) { await tap(well) }
        await snap("color-grid")
    }

    // The corners of buttons taller than their contents, of every size, style and corner style.
    func buttonShapes() async {
        let styles: [UIButton.Configuration] = [.gray(), .filled(), .glass(), .prominentGlass()]
        let sizes: [UIButton.Configuration.Size] = [.mini, .small, .medium, .large]
        var page = await page()
        for (row, size) in sizes.enumerated() {
            for (column, style) in styles.enumerated() {
                var configuration = style
                configuration.title = "Go"
                configuration.buttonSize = size
                let button = UIButton(configuration: configuration)
                button.frame = CGRect(x: 10 + 98 * CGFloat(column), y: 80 + 170 * CGFloat(row), width: 88, height: 150)
                page.view.addSubview(button)
            }
        }
        await pause(0.4)
        await snap("button-shapes")
        page = await self.page()
        let corners: [UIButton.Configuration.CornerStyle] = [.dynamic, .small, .medium, .large, .capsule, .fixed]
        for (row, corner) in corners.enumerated() {
            for (column, style) in styles.enumerated() {
                var configuration = style
                configuration.title = "Go"
                configuration.cornerStyle = corner
                let button = UIButton(configuration: configuration)
                button.frame = CGRect(x: 10 + 98 * CGFloat(column), y: 80 + 120 * CGFloat(row), width: 88, height: 100)
                page.view.addSubview(button)
            }
        }
        await pause(0.4)
        await snap("button-corners")
        page = await self.page()
        for (row, category) in [UIContentSizeCategory.extraSmall, .large, .extraExtraExtraLarge, .accessibilityLarge].enumerated() {
            for (column, style) in styles.enumerated() {
                var configuration = style
                configuration.title = "Go"
                let button = UIButton(configuration: configuration)
                button.traitOverrides.preferredContentSizeCategory = category
                button.frame = CGRect(x: 10 + 98 * CGFloat(column), y: 80 + 170 * CGFloat(row), width: 88, height: 150)
                page.view.addSubview(button)
            }
        }
        await pause(0.4)
        await snap("button-shapes-text")
    }

    // What is behind a search bar, and how wide its scopes are.
    func searchStyles() async {
        let page = await page(.systemTeal)
        for (index, style) in [UISearchBar.Style.default, .prominent, .minimal].enumerated() {
            let bar = UISearchBar(frame: CGRect(x: 0, y: 80 + 70 * CGFloat(index), width: page.view.bounds.width, height: 56))
            bar.searchBarStyle = style
            bar.placeholder = "Search"
            page.view.addSubview(bar)
        }
        for (index, width) in [CGFloat(320), 402, 500, 600, 700, 834].enumerated() where width <= page.view.bounds.width {
            let bar = UISearchBar(frame: CGRect(x: 0, y: 290 + 120 * CGFloat(index), width: width, height: 100))
            bar.showsCancelButton = true
            bar.scopeButtonTitles = index % 2 == 0 ? ["All", "Songs", "Albums"] : ["All", "Songs", "Albums", "Artists", "Playlists"]
            bar.showsScopeBar = true
            page.view.addSubview(bar)
        }
        await pause(0.4)
        await snap("search-styles")
    }

    // Where the panel of a compact picker goes, by its place and by where it is touched.
    func compactPlaces() async {
        let cases: [(String, UIDatePicker.Mode, CGFloat, CGFloat, CGFloat)] = [
            ("left", .date, 16, 120, 0.5), ("left-edge", .date, 16, 120, 0.1), ("middle", .date, 140, 380, 0.5),
            ("right-end", .date, 256, 120, 0.95), ("right-start", .date, 256, 120, 0.05), ("low", .date, 256, 640, 0.5),
            ("time-left", .time, 16, 300, 0.5), ("time-middle", .time, 160, 300, 0.3), ("time-low", .time, 160, 780, 0.7),
            ("both", .dateAndTime, 100, 420, 0.2), ("both-time", .dateAndTime, 100, 420, 0.85),
        ]
        for (name, mode, x, y, share) in cases {
            let page = await page()
            let width: CGFloat = mode == .date ? 130 : mode == .time ? 90 : 220
            let shown = page.place(picker(mode, .compact), y, x: x, width: width)
            await pause(0.4)
            await tap(CGPoint(x: shown.frame.minX + width * share, y: shown.frame.midY))
            await pause(1)
            await snap("compact-at-" + name)
            await tap(CGPoint(x: 390, y: 860))
            await pause(0.8)
        }
    }

    // How heavy each weight of a symbol is.
    func weights() async {
        let page = await page()
        let names = [
            "plus", "xmark", "checkmark", "chevron.right", "magnifyingglass", "gear", "trash", "star", "house",
            "folder", "clock", "square.and.arrow.up",
        ]
        let weights: [UIImage.SymbolWeight] = [
            .ultraLight, .thin, .light, .regular, .medium, .semibold, .bold, .heavy, .black,
        ]
        for (row, name) in names.enumerated() {
            for (column, weight) in weights.enumerated() {
                let configuration = UIImage.SymbolConfiguration(pointSize: 28, weight: weight, scale: .medium)
                let image = UIImageView(image: UIImage(systemName: name, withConfiguration: configuration))
                image.tintColor = .black
                page.place(image, 70 + CGFloat(row) * 60, x: 4 + CGFloat(column) * 44)
            }
        }
        await snap("weights")
    }

    // The sizes of the symbols that a music player shows, beside ones whose sizes are known.
    func musicsymbols() async {
        let page = await page()
        let names = [
            "circle", "person.crop.circle", "music.note.list", "infinity", "laptopcomputer", "music.mic", "music.note",
            "person.crop.circle.badge.plus", "plus.circle", "quote.bubble", "repeat", "repeat.1", "shuffle",
            "text.badge.plus", "text.line.first.and.arrowtriangle.forward", "text.line.last.and.arrowtriangle.forward",
        ]
        for (row, name) in names.enumerated() {
            for (column, weight) in [UIImage.SymbolWeight.light, .regular, .semibold, .bold].enumerated() {
                let configuration = UIImage.SymbolConfiguration(pointSize: 34, weight: weight, scale: .medium)
                let image = UIImageView(image: UIImage(systemName: name, withConfiguration: configuration))
                image.tintColor = .black
                page.place(image, 60 + CGFloat(row) * 48, x: 10 + CGFloat(column) * 90)
            }
        }
        await snap("musicsymbols")
    }

    // Where the lines of a label end at every width, with its strategy and without one.
    func breaks() async {
        let page = await page()
        let sentences = [
            "It will be removed from every device.",
            "They will be lost if you do not save them, and there is no way to bring them back.",
            "The quick brown fox jumps over the lazy dog",
            "Allow access to photos and internationalization settings",
            "One two three four five six seven eight nine ten",
            "A first paragraph of some words\nand a second one that is longer than it",
        ]
        for (index, sentence) in sentences.enumerated() {
            var report: [String] = []
            for strategy in [NSParagraphStyle.LineBreakStrategy.standard, .pushOut, []] {
                for width in stride(from: 60, through: 420, by: 2) {
                    let style = NSMutableParagraphStyle()
                    style.lineBreakStrategy = strategy
                    let string = NSAttributedString(string: sentence, attributes: [.font: UIFont.systemFont(ofSize: 15), .paragraphStyle: style])
                    let storage = NSTextStorage(attributedString: string)
                    let layout = NSLayoutManager()
                    let container = NSTextContainer(size: CGSize(width: CGFloat(width), height: 10000))
                    container.lineFragmentPadding = 0
                    layout.addTextContainer(container)
                    storage.addLayoutManager(layout)
                    layout.ensureLayout(for: container)
                    var lines: [String] = []
                    layout.enumerateLineFragments(forGlyphRange: layout.glyphRange(for: container)) { _, used, _, range, _ in
                        lines.append("\(range.upperBound):\((used.width * 100).rounded() / 100)")
                    }
                    let drawn = string.boundingRect(with: CGSize(width: CGFloat(width), height: 10000), options: .usesLineFragmentOrigin, context: nil)
                    report.append("\(strategy.rawValue)/\(width)/\((drawn.width * 100).rounded() / 100)/\((drawn.height * 100).rounded() / 100)/" + lines.joined(separator: ","))
                }
            }
            let label = page.place(UILabel(), 80 + CGFloat(index) * 40, width: 361, height: 30)
            label.text = report.joined(separator: ";")
        }
        await snap("breaks")
    }

    // The side that a popover takes when it may take any, wherever its source is.
    func sides() async {
        let page = await page()
        let size = page.view.bounds.size
        for (shape, content) in [("wide", CGSize(width: 220, height: 160)), ("tall", CGSize(width: 200, height: 420))] {
            for row in 0..<5 {
                for column in 0..<3 {
                    let button = UIButton(configuration: .gray(), primaryAction: UIAction(title: "Show") { _ in })
                    button.frame = CGRect(
                        x: 10 + (size.width - 80) * CGFloat(column) / 2, y: 70 + (size.height - 180) * CGFloat(row) / 4, width: 60, height: 36
                    )
                    page.view.addSubview(button)
                    let popover = UIViewController()
                    popover.preferredContentSize = content
                    popover.modalPresentationStyle = .popover
                    popover.popoverPresentationController?.sourceView = button
                    popover.popoverPresentationController?.delegate = self
                    page.present(popover, animated: false)
                    await pause(0.3)
                    await snap("side-\(shape)-\(row)-\(column)")
                    popover.dismiss(animated: false)
                    await pause(0.2)
                    button.removeFromSuperview()
                }
            }
        }
    }

    // The controller of a tablet, with a group and a search.
    private func sidebarTabs() -> (UITabBarController, UITab) {
        func make(_ title: String, _ symbol: String) -> UITab {
            UITab(title: title, image: UIImage(systemName: symbol), identifier: title) { _ in
                let rows = Rows()
                rows.title = title
                return UINavigationController(rootViewController: rows)
            }
        }
        let tabs = UITabBarController()
        let library = UITabGroup(title: "Library", image: UIImage(systemName: "folder"), identifier: "Library", children: [
            make("Favorites", "star"), make("Shared", "globe"), make("Documents", "doc"),
        ]) { _ in UINavigationController(rootViewController: Rows()) }
        let search = UISearchTab { _ in
            let rows = Rows()
            rows.title = "Search"
            rows.navigationItem.searchController = UISearchController(searchResultsController: nil)
            return UINavigationController(rootViewController: rows)
        }
        tabs.tabs = [make("Home", "house"), make("Photos", "photo"), library, search]
        tabs.tabs[1].badgeValue = "3"
        return (tabs, search)
    }

    // The search of a tab at the top, which starts as a button; more tabs than fit; and the sidebar's Edit.
    func tabsearch() async {
        let (tabs, search) = sidebarTabs()
        tabs.mode = .tabSidebar
        await show(tabs)
        for name in ["portrait", "landscape"] {
            tabs.selectedTab = search
            await pause(1)
            await snap("tabsearch-\(name)")
            let width = tabs.view.bounds.width
            await record("tabsearch-\(name)-open", 1.4) { await tap(CGPoint(x: width - 32, y: 54)) }
            await snap("tabsearch-\(name)-active")
            let controller = ((search.viewController as? UINavigationController)?.topViewController)?.navigationItem.searchController
            await record("tabsearch-\(name)-close", 1.4) { controller?.isActive = false }
            await snap("tabsearch-\(name)-closed")
            guard let scene = tabs.view.window?.windowScene else { return }
            scene.requestGeometryUpdate(.iOS(interfaceOrientations: name == "portrait" ? .landscapeRight : .portrait)) { _ in }
            await pause(2)
        }
        tabs.selectedTab = tabs.tabs[0]
        tabs.sidebar.isHidden = false
        await pause(1)
        await record("tabsearch-edit", 1.4) { await tap(CGPoint(x: 41, y: 54)) }
        await snap("tabsearch-editing")
        let many = UITabBarController()
        many.tabs = (1...12).map { index in
            UITab(title: "Section \(index)", image: UIImage(systemName: "star"), identifier: "\(index)") { _ in UINavigationController(rootViewController: Rows()) }
        }
        await show(many)
        await snap("tabmany")
        await record("tabmany-page", 1.4) { await tap(CGPoint(x: many.view.bounds.width - 40, y: 54)) }
        await snap("tabmany-paged")
        many.selectedTab = many.tabs[11]
        await pause(1)
        await snap("tabmany-last")
    }

    // How many tabs fit in the bar at the top, and how it goes through the rest.
    func tabpaging() async {
        func bar(_ count: Int, _ title: String, items: Bool = false) -> UITabBarController {
            let tabs = UITabBarController()
            tabs.tabs = (1...count).map { index in
                UITab(title: "\(title)\(index)", image: UIImage(systemName: "star"), identifier: "\(index)") { _ in
                    let rows = Rows()
                    if items {
                        rows.navigationItem.leftBarButtonItem = UIBarButtonItem(systemItem: .edit)
                        rows.navigationItem.rightBarButtonItems = [UIBarButtonItem(systemItem: .add), UIBarButtonItem(systemItem: .search)]
                    }
                    return UINavigationController(rootViewController: rows)
                }
            }
            return tabs
        }
        for (index, title) in ["A", "Abc", "Abcdef", "Abcdefghi", "Abcdefghijkl"].enumerated() {
            await show(bar(40, title))
            await snap("tabpaging-\(index)")
        }
        await show(bar(40, "Abc", items: true))
        await snap("tabpaging-items")
        let pinned = bar(40, "Abc")
        pinned.tabs.append(UISearchTab { _ in UINavigationController(rootViewController: Rows()) })
        pinned.mode = .tabSidebar
        await show(pinned)
        await snap("tabpaging-pinned")
        await show(bar(20, "Section "))
        func next(_ name: String, _ index: Int) async {
            let buttons = named("FloatingTabBarPageButton")
            guard buttons.indices.contains(index) else { return }
            let button = buttons[index]
            await record("tabpaging-\(name)", 1.4) { await tap(button) }
            await snap("tabpaging-\(name)")
        }
        await next("second", 1)
        await next("third", 1)
        await next("back", 0)
        await record("tabpaging-drag", 2) {
            let finger = Finger(CGPoint(x: window.bounds.midX + 100, y: 54))
            await finger.move(to: CGPoint(x: window.bounds.midX - 100, y: 54), 0.4)
            finger.lift()
        }
        await snap("tabpaging-dragged")
    }

    // The bar of a phone with its accessory, while the page under it is scrolled with a finger.
    func minimizing() async {
        let tabs = UITabBarController()
        tabs.tabs = ["Home", "Photos", "Library"].map { title in
            UITab(title: title, image: UIImage(systemName: "star"), identifier: title) { _ in UINavigationController(rootViewController: Rows()) }
        }
        let label = UILabel()
        label.text = "Now Playing"
        label.textAlignment = .center
        tabs.bottomAccessory = UITabAccessory(contentView: label)
        tabs.tabBarMinimizeBehavior = .onScrollDown
        await show(tabs)
        await snap("minimizing-whole")
        for (name, from, to) in [("down", 560.0, 260.0), ("up", 260.0, 560.0)] {
            await record("minimizing-\(name)", 2.4) {
                let finger = Finger(CGPoint(x: 200, y: from))
                await finger.move(to: CGPoint(x: 200, y: to), 0.5)
                finger.lift()
            }
            await snap("minimizing-\(name)")
        }
    }

    // When the minimized bar opens again: after a slow turn, a long one, at the start, and with a touch.
    func minimizingBack() async {
        for accessory in [false, true] {
            let name = accessory ? "minback-accessory" : "minback"
            let tabs = UITabBarController()
            tabs.tabs = ["Home", "Photos", "Library"].map { title in
                UITab(title: title, image: UIImage(systemName: "star"), identifier: title) { _ in UINavigationController(rootViewController: Rows()) }
            } + [UISearchTab { _ in UINavigationController(rootViewController: Rows()) }]
            if accessory {
                let label = UILabel()
                label.text = "Now Playing"
                label.textAlignment = .center
                tabs.bottomAccessory = UITabAccessory(contentView: label)
            }
            tabs.tabBarMinimizeBehavior = .onScrollDown
            await show(tabs)
            await snap("\(name)-whole")
            func drag(_ suffix: String, _ from: Double, _ to: Double, _ seconds: Double, holds: Bool = false) async {
                await record("\(name)-\(suffix)", seconds + 1.6) {
                    let finger = Finger(CGPoint(x: 200, y: from))
                    await finger.move(to: CGPoint(x: 200, y: to), seconds)
                    if holds { await pause(0.3) }
                    finger.lift()
                }
                await snap("\(name)-\(suffix)")
            }
            await drag("down", 560, 160, 0.4)
            await pause(1)
            await drag("slow", 300, 380, 1, holds: true)
            await drag("long", 260, 560, 1, holds: true)
            await drag("fling", 260, 600, 0.12)
            await pause(1)
            await drag("again", 560, 260, 1, holds: true)
            await record("\(name)-tap", 1.4) { await tap(CGPoint(x: 52, y: 822)) }
            await snap("\(name)-tap")
            await drag("few", 560, 520, 0.6, holds: true)
        }
    }

    // The search bar below a title, which leaves as the content scrolls: followed by a slow finger, let go
    // before and after the middle, brought back, and with the search active.
    func searchHiding() async {
        for large in [false, true] {
            let name = large ? "searchhiding-large" : "searchhiding-plain"
            let rows = Rows()
            rows.title = "Rows"
            let search = UISearchController(searchResultsController: nil)
            rows.navigationItem.searchController = search
            rows.navigationItem.preferredSearchBarPlacement = .stacked
            let navigation = UINavigationController(rootViewController: rows)
            navigation.navigationBar.prefersLargeTitles = large
            await show(navigation)
            await snap("\(name)-first")
            for (part, distance) in [("away", CGFloat(-150)), ("back", 190), ("little", -28), ("half", -44), ("return", 190)] {
                let start = CGPoint(x: 200, y: distance < 0 ? 600 : 400)
                var finger: Finger?
                await record("\(name)-\(part)", 1) {
                    finger = Finger(start)
                    await finger?.move(to: CGPoint(x: start.x, y: start.y + distance), 2)
                    await finger?.hold(0.3)
                    await snap("\(name)-\(part)-held")
                    finger?.lift()
                }
                await snap("\(name)-\(part)")
            }
            search.isActive = true
            await pause(1)
            rows.tableView.setContentOffset(CGPoint(x: 0, y: 300), animated: false)
            await pause(0.4)
            await snap("\(name)-active")
            search.isActive = false
            await pause(1)
            await snap("\(name)-ended")
        }
    }

    // The same over a list that does not fill the screen: touched, pulled and pushed back.
    func searchShort() async {
        for large in [false, true] {
            let name = large ? "searchshort-large" : "searchshort-plain"
            let rows = Rows()
            rows.count = 3
            rows.title = "Rows"
            rows.navigationItem.searchController = UISearchController(searchResultsController: nil)
            rows.navigationItem.preferredSearchBarPlacement = .stacked
            let navigation = UINavigationController(rootViewController: rows)
            navigation.navigationBar.prefersLargeTitles = large
            await show(navigation)
            await snap("\(name)-first")
            await tap(rows.tableView.convert(CGPoint(x: 100, y: 60), to: nil))
            await pause(0.8)
            await snap("\(name)-touched")
            for (part, distance) in [("pushed", CGFloat(-60)), ("pulled", 100), ("back", -40), ("far", -150)] {
                let start = CGPoint(x: 200, y: distance < 0 ? 600 : 400)
                var finger: Finger?
                await record("\(name)-\(part)", 1) {
                    finger = Finger(start)
                    await finger?.move(to: CGPoint(x: start.x, y: start.y + distance), 2)
                    await finger?.hold(0.3)
                    await snap("\(name)-\(part)-held")
                    finger?.lift()
                }
                await snap("\(name)-\(part)")
            }
        }
    }

    // The scopes of a search wherever the device puts it, with few and with many.
    func searchScopes() async {
        for (place, placement) in [("automatic", UINavigationItem.SearchBarPlacement.automatic), ("stacked", .stacked)] {
            for titles in [["All", "Songs", "Albums"], ["All", "Songs", "Albums", "Artists", "Playlists"]] {
                let name = "searchscopes-\(place)-\(titles.count)"
                let rows = Rows()
                rows.title = "Rows"
                let search = UISearchController(searchResultsController: nil)
                search.searchBar.scopeButtonTitles = titles
                rows.navigationItem.searchController = search
                rows.navigationItem.preferredSearchBarPlacement = placement
                rows.navigationItem.hidesSearchBarWhenScrolling = false
                await show(UINavigationController(rootViewController: rows))
                search.isActive = true
                await pause(1)
                await snap("\(name)-active")
                await record("\(name)-typed", 1.2) { search.searchBar.searchTextField.insertText("a") }
                await snap("\(name)-text")
                await record("\(name)-cleared", 1.2) { search.searchBar.searchTextField.deleteBackward() }
                search.isActive = false
                await pause(0.6)
            }
        }
    }

    // The search that is a button of the bar: on its own, beside other buttons, with a large title and in a page
    // that goes back; over a toolbar, kept in the bar, also as a field that has room, and in a tab; opened with a
    // finger, with a text, and closed.
    func searchButton() async {
        for name in ["alone", "beside", "large", "pushed", "tools", "top", "field", "tabs"] {
            let rows = Rows()
            rows.title = "Rows"
            let search = UISearchController(searchResultsController: nil)
            rows.navigationItem.searchController = search
            rows.navigationItem.preferredSearchBarPlacement = name == "field" ? .integrated : .integratedButton
            rows.navigationItem.searchBarPlacementAllowsToolbarIntegration = name != "top" && name != "field"
            let navigation = UINavigationController(rootViewController: name == "pushed" ? Rows() : rows)
            navigation.navigationBar.prefersLargeTitles = name == "large"
            if name != "alone" && name != "large" {
                let next = UIBarButtonItem(title: "Continue", style: .prominent, target: nil, action: nil)
                let heart = UIBarButtonItem(image: UIImage(systemName: "heart"), style: .plain, target: nil, action: nil)
                rows.navigationItem.rightBarButtonItems = name == "pushed" ? [heart] : [next, heart]
            }
            if name == "tools" {
                rows.toolbarItems = [UIBarButtonItem(systemItem: .action), .flexibleSpace(), UIBarButtonItem(systemItem: .add)]
                navigation.isToolbarHidden = false
            }
            if name == "tabs" {
                let tabs = UITabBarController()
                navigation.tabBarItem = UITabBarItem(title: "Rows", image: UIImage(systemName: "star"), tag: 0)
                tabs.viewControllers = [navigation, UITabBarController()]
                await show(tabs)
            } else {
                await show(navigation)
            }
            if name == "pushed" {
                await record("searchbutton-pushed-push", 1.2) { navigation.pushViewController(rows, animated: true) }
            }
            await pause(0.5)
            await snap("searchbutton-\(name)")
            // Not that of the keyboard's key, which is in a window of its own.
            let glass = all(UIImageView.self, in: window)
                .last { $0.bounds.width > 0 && $0.image.map { "\($0)".contains("magnifyingglass") } == true }
            await record("searchbutton-\(name)-open", 1.6) {
                if let glass { await tap(glass) }
            }
            if !search.isActive {
                print("searchbutton: the finger did not open \(name)")
                await record("searchbutton-\(name)-asked", 1.6) { search.isActive = true }
            }
            await snap("searchbutton-\(name)-active")
            search.searchBar.searchTextField.insertText("a")
            await pause(0.6)
            await snap("searchbutton-\(name)-text")
            await record("searchbutton-\(name)-close", 1.6) { search.isActive = false }
            await snap("searchbutton-\(name)-closed")
        }
    }

    // The accessory of a tablet's tab bar, without its sidebar, beside it and as it comes and goes, and with
    // scopes in the search of the bar's row.
    func accessorySidebar() async {
        let (tabs, search) = sidebarTabs()
        tabs.mode = .tabSidebar
        let label = UILabel()
        label.text = "Now Playing"
        label.textAlignment = .center
        tabs.bottomAccessory = UITabAccessory(contentView: label)
        await show(tabs)
        tabs.sidebar.isHidden = true
        await pause(1)
        await snap("accessorysidebar-bar")
        await record("accessorysidebar-open", 1.4) { UIView.animate(springDuration: 0.4, bounce: 0) { tabs.sidebar.isHidden = false; tabs.view.layoutIfNeeded() } }
        await snap("accessorysidebar-sidebar")
        await record("accessorysidebar-close", 1.4) { UIView.animate(springDuration: 0.4, bounce: 0) { tabs.sidebar.isHidden = true; tabs.view.layoutIfNeeded() } }
        tabs.selectedTab = search
        await pause(1)
        let controller = ((search.viewController as? UINavigationController)?.topViewController)?.navigationItem.searchController
        controller?.searchBar.scopeButtonTitles = ["Apple Music", "Library"]
        await snap("accessorysidebar-scopes")
        await record("accessorysidebar-scopes-open", 1.4) { controller?.isActive = true }
        await snap("accessorysidebar-scopes-active")
        controller?.searchBar.text = "a"
        await pause(1)
        await snap("accessorysidebar-scopes-text")
        await record("accessorysidebar-scopes-close", 1.4) { controller?.isActive = false }
    }

    // The search tab of a phone: chosen with a touch, with the search that starts by itself, and minimized.
    func searchTab() async {
        func snapAndTap(_ name: String, _ point: CGPoint) async {
            await record("searchtab-\(name)", 1.6) { await tap(point) }
            await pause(0.4)
            await snap("searchtab-\(name)")
        }
        for automatic in [false, true] {
            let name = automatic ? "auto" : "plain"
            let tabs = UITabBarController()
            let controller = UISearchController(searchResultsController: nil)
            let search = UISearchTab { _ in
                let rows = Rows()
                rows.title = "Search"
                rows.navigationItem.searchController = controller
                return UINavigationController(rootViewController: rows)
            }
            search.automaticallyActivatesSearch = automatic
            tabs.tabs = ["Home", "Photos", "Library"].map { title in
                UITab(title: title, image: UIImage(systemName: "star"), identifier: title) { _ in UINavigationController(rootViewController: Rows()) }
            } + [search]
            let label = UILabel()
            label.text = "Now Playing"
            label.textAlignment = .center
            tabs.tabBarMinimizeBehavior = .onScrollDown
            await show(tabs)
            await snap("searchtab-\(name)-whole")
            await snapAndTap("\(name)-chosen", CGPoint(x: 328, y: 822))
            controller.isActive = true
            await pause(1)
            await snap("searchtab-\(name)-active")
            await record("searchtab-\(name)-cancel", 1.6) { controller.isActive = false }
            await snap("searchtab-\(name)-cancelled")
            await snapAndTap("\(name)-back", CGPoint(x: 60, y: 822))
            tabs.selectedTab = tabs.tabs[0]
            await pause(0.6)
            let finger = Finger(CGPoint(x: 200, y: 560))
            await finger.move(to: CGPoint(x: 200, y: 200), 0.4)
            finger.lift()
            await pause(2)
            await snapAndTap("\(name)-circle", CGPoint(x: 350, y: 822))
            controller.isActive = false
            await pause(0.6)
            tabs.selectedTab = tabs.tabs[0]
            tabs.bottomAccessory = UITabAccessory(contentView: label)
            await pause(1)
            await snapAndTap("\(name)-accessory", CGPoint(x: 328, y: 822))
            controller.isActive = false
            await pause(1)
            await snap("searchtab-\(name)-accessory-cancelled")
        }
        await show(searchTabPage())
        await snap("searchtab-swift-whole")
        await snapAndTap("swift-chosen", CGPoint(x: 328, y: 822))
        await snapAndTap("swift-field", CGPoint(x: 230, y: 822))
    }

    // The sidebar where it has room beside the content, and where it does not.
    func tabsidebarwide() async {
        let (tabs, _) = sidebarTabs()
        tabs.mode = .tabSidebar
        await show(tabs)
        guard let scene = tabs.view.window?.windowScene else { return }
        scene.requestGeometryUpdate(.iOS(interfaceOrientations: .landscapeRight)) { _ in }
        await pause(2)
        await snap("tabwide-shown")
        await record("tabwide-hide", 1.4) { tabs.sidebar.isHidden = true }
        await snap("tabwide-hidden")
        await record("tabwide-show", 1.4) { tabs.sidebar.isHidden = false }
        await record("tabwide-tap", 1) { await tap("Shared") }
        await snap("tabwide-tapped")
        await record("tabwide-close", 1) { await tap("Library") }
        await snap("tabwide-closed")
        tabs.sidebar.preferredLayout = .overlap
        await pause(1)
        await snap("tabwide-overlap")
        scene.requestGeometryUpdate(.iOS(interfaceOrientations: .portrait)) { _ in }
        await pause(2)
        tabs.sidebar.preferredLayout = .tile
        await pause(1)
        await snap("tabwide-tile")
        let plain = UITabBarController()
        plain.tabs = Array(sidebarTabs().0.tabs.prefix(2))
        plain.mode = .tabSidebar
        await show(plain)
        plain.sidebar.isHidden = false
        await pause(1)
        await snap("tabwide-plain")
        plain.sidebar.isHidden = true
        await pause(1)
        await snap("tabwide-plain-hidden")
        plain.mode = .tabBar
        await pause(1)
        await snap("tabwide-bar")
    }

    // An iPad's: the bar at the top under a finger, its search, and the sidebar with a group.
    func tabsidebar() async {
        let (tabs, search) = sidebarTabs()
        await show(tabs)
        await snap("tabbar")
        await record("tabbar-tap", 1) { await tap("Photos") }
        await snap("tabbar-tapped")
        if let from = text("Photos"), let to = text("Home") {
            await record("tabbar-drag", 1.8) {
                let finger = Finger(from)
                await finger.hold(0.3)
                await finger.move(to: to, 0.5)
                await ask("shot tabbar-drag-held")
                finger.lift()
            }
        }
        await record("tabbar-search", 1.4) { tabs.selectedTab = search }
        await snap("tabbar-searching")
        await record("tabbar-search-end", 1.4) { tabs.selectedTab = tabs.tabs[0] }
        tabs.mode = .tabSidebar
        await pause(1)
        await snap("tabsidebar")
        await record("tabsidebar-show", 1.4) { tabs.sidebar.isHidden = false }
        await snap("tabsidebar-shown")
        await record("tabsidebar-tap", 1) { await tap("Shared") }
        await snap("tabsidebar-tapped")
        await record("tabsidebar-hide", 1.4) { tabs.sidebar.isHidden = true }
        await snap("tabsidebar-hidden")
    }

    func moretab() async {
        let tabs = UITabBarController()
        tabs.viewControllers = ["house", "square.grid.2x2", "music.note.list", "star", "gear", "heart", "folder"].enumerated().map { index, symbol in
            let rows = Rows()
            rows.title = "Tab \(index + 1)"
            let navigation = UINavigationController(rootViewController: rows)
            navigation.tabBarItem = UITabBarItem(title: rows.title, image: UIImage(systemName: symbol), tag: index)
            return navigation
        }
        await show(tabs)
        await snap("more")
        await record("more-open", 1) { tabs.selectedViewController = tabs.moreNavigationController }
        await snap("more-opened")
        await record("more-push", 1) { await tap("Tab 6") }
        await snap("more-pushed")
        await record("more-pop", 1) { await tap(CGPoint(x: 38, y: 84)) }
        // The page that chooses the tabs of the bar.
        await record("more-edit", 1.2) { await tap(CGPoint(x: 355, y: 84)) }
        await snap("more-editing")
        if let folder = text("Tab 7") {
            await record("more-edit-drag", 2) {
                let finger = Finger(CGPoint(x: folder.x, y: folder.y - 24))
                await finger.hold(0.3)
                await finger.move(to: CGPoint(x: 132, y: 815), 0.5)
                await finger.hold(0.5)
                finger.lift()
            }
            await snap("more-edited")
        }
    }
}

// MARK: - More than what fits

extension Driver {
    // A menu and popovers whose rows do not fit: how each tells that there is more.
    func overflow() async {
        let page = await page(.systemGroupedBackground)
        let button = UIButton(configuration: .gray())
        button.setTitle("Show", for: .normal)
        button.showsMenuAsPrimaryAction = true
        button.menu = UIMenu(children: (1...40).map { UIAction(title: "Item \($0)") { _ in } })
        page.place(button, 100, x: 120, width: 100, height: 36)
        await record("overflow-menu", 7) {
            await tap(button)
            await pause(1)
            await snap("overflow-menu-top")
            for name in ["middle", "end"] {
                for _ in 0..<(name == "end" ? 6 : 1) {
                    let finger = Finger(CGPoint(x: 170, y: 480))
                    await finger.move(to: CGPoint(x: 170, y: 220), 0.2)
                    finger.lift()
                    await pause(0.3)
                }
                await pause(1.2)
                await snap("overflow-menu-" + name)
            }
            await tap(CGPoint(x: 20, y: page.view.bounds.height - 20))
        }
        for (name, content) in [("plain", Rows(style: .plain)), ("inset", Rows(style: .insetGrouped)), ("bar", Rows(style: .plain))] {
            let shown = name == "bar" ? UINavigationController(rootViewController: content) : content
            content.title = "Title"
            content.preferredContentSize = CGSize(width: 260, height: 320)
            shown.modalPresentationStyle = .popover
            shown.popoverPresentationController?.sourceView = button
            shown.popoverPresentationController?.delegate = self
            page.present(shown, animated: true)
            await pause(1.5)
            await snap("overflow-\(name)-top")
            content.tableView.setContentOffset(CGPoint(x: 0, y: 207), animated: true)
            await pause(1.5)
            await snap("overflow-\(name)-middle")
            content.tableView.scrollToRow(at: IndexPath(row: content.count - 1, section: 0), at: .bottom, animated: true)
            await pause(1.5)
            await snap("overflow-\(name)-end")
            page.dismiss(animated: true)
            await pause(0.8)
        }
    }
}
