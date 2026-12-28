//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Apple's own controls on a television, at rest, focused and pressed, and how the focus moves between them.
// script/reference/run.sh runs it on a device whose name starts with "Apple TV".

import SwiftUI
import TVUIKit
import UIKit

// The remote's buttons, as the keys that the simulator takes for them.
enum Remote: Int {
    case right = 0x4F, left = 0x50, down = 0x51, up = 0x52, select = 0x28, menu = 0x29
}

@MainActor func press(_ button: Remote, holding seconds: Double = 0.08) async {
    SyntheticKey.send(button.rawValue, down: true)
    await pause(seconds)
    SyntheticKey.send(button.rawValue, down: false)
}

@MainActor func focused() -> String {
    guard let window = windows().first(where: \.isKeyWindow), let item = UIFocusSystem.focusSystem(for: window)?.focusedItem else { return "none" }
    let place = (item as? UIView).map { "\(numbers($0.convert($0.bounds, to: nil)))" } ?? ""
    return "\(type(of: item)) \(place)"
}

func picture(_ hue: CGFloat, _ size: CGSize) -> UIImage {
    UIGraphicsImageRenderer(size: size).image { context in
        let colors = [UIColor(hue: hue, saturation: 0.7, brightness: 0.9, alpha: 1).cgColor, UIColor(hue: hue + 0.1, saturation: 0.8, brightness: 0.4, alpha: 1).cgColor]
        let gradient = CGGradient(colorsSpace: nil, colors: colors as CFArray, locations: nil)!
        context.cgContext.drawLinearGradient(gradient, start: .zero, end: CGPoint(x: size.width, y: size.height), options: [])
    }
}

final class Page: UIViewController {
    var rows: [[UIView]] = []

    // Lays out rows of views at their own size, from the safe area's corner.
    func fill(_ rows: [[UIView]], spacing: CGFloat = 60, line: CGFloat = 120) {
        self.rows = rows
        var y: CGFloat = 160
        for row in rows {
            var x: CGFloat = 120
            for view in row {
                self.view.addSubview(view)
                if view.bounds.isEmpty { view.sizeToFit() }
                view.frame.origin = CGPoint(x: x, y: y)
                x += view.bounds.width + spacing
            }
            y += line
        }
    }
}

final class Rows: UITableViewController {
    var titles = (1...30).map { "Row \($0)" }
    override func numberOfSections(in table: UITableView) -> Int { 2 }
    override func tableView(_ table: UITableView, numberOfRowsInSection section: Int) -> Int { section == 0 ? 6 : 24 }
    override func tableView(_ table: UITableView, titleForHeaderInSection section: Int) -> String? { section == 0 ? "First Section" : "Second Section" }
    override func tableView(_ table: UITableView, titleForFooterInSection section: Int) -> String? { section == 0 ? "What the first section is for." : nil }
    override func tableView(_ table: UITableView, cellForRowAt path: IndexPath) -> UITableViewCell {
        let styles: [UITableViewCell.CellStyle] = [.default, .value1, .subtitle, .default, .default, .value1]
        let cell = UITableViewCell(style: path.section == 0 ? styles[path.row] : .default, reuseIdentifier: nil)
        cell.textLabel?.text = "Row \(path.row + 1)"
        cell.detailTextLabel?.text = "Detail"
        if path.section == 0 {
            cell.accessoryType = [.none, .disclosureIndicator, .none, .checkmark, .disclosureIndicator, .none][path.row]
            if path.row == 4 { cell.imageView?.image = UIImage(systemName: "star.fill") }
        }
        return cell
    }
}

final class Shelf: UICollectionViewController {
    override func viewDidLoad() {
        super.viewDidLoad()
        collectionView.register(UICollectionViewCell.self, forCellWithReuseIdentifier: "cell")
        collectionView.clipsToBounds = false
    }

    override func collectionView(_ view: UICollectionView, numberOfItemsInSection section: Int) -> Int { 24 }
    override func numberOfSections(in view: UICollectionView) -> Int { 4 }
    override func collectionView(_ view: UICollectionView, cellForItemAt path: IndexPath) -> UICollectionViewCell {
        let cell = view.dequeueReusableCell(withReuseIdentifier: "cell", for: path)
        if cell.contentView.subviews.isEmpty {
            let image = UIImageView(frame: cell.contentView.bounds)
            image.adjustsImageWhenAncestorFocused = true
            cell.contentView.addSubview(image)
        }
        (cell.contentView.subviews[0] as? UIImageView)?.image = picture(CGFloat(path.item % 12) / 12, CGSize(width: 320, height: 180))
        return cell
    }

    static func layout() -> UICollectionViewLayout {
        let size = NSCollectionLayoutSize(widthDimension: .absolute(320), heightDimension: .absolute(180))
        let group = NSCollectionLayoutGroup.horizontal(layoutSize: size, subitems: [NSCollectionLayoutItem(layoutSize: size)])
        let section = NSCollectionLayoutSection(group: group)
        section.interGroupSpacing = 40
        section.orthogonalScrollingBehavior = .continuous
        section.contentInsets = NSDirectionalEdgeInsets(top: 0, leading: 0, bottom: 100, trailing: 0)
        return UICollectionViewCompositionalLayout(section: section)
    }
}

@MainActor final class Driver: NSObject {
    let window: UIWindow
    init(_ window: UIWindow) { self.window = window }

    func run(_ wanted: Set<String>) async {
        let scenes: [(String, () async -> Void)] = [
            ("styles", styles), ("buttons", buttons), ("posters", posters), ("shelf", shelf), ("table", tables),
            ("tabs", tabs), ("sidebar", sidebar), ("navigation", navigation), ("alert", alerts), ("controls", controls),
            ("menu", menus), ("keyboard", keyboard), ("search", search), ("swiftbuttons", swiftButtons), ("swiftform", swiftForm),
            ("swiftlist", swiftList), ("split", split),
        ]
        for (name, scene) in scenes where wanted.isEmpty || wanted.contains(name) {
            SyntheticKey.setAttached(false)
            await scene()
        }
    }

    func show(_ controller: UIViewController) async {
        window.rootViewController = controller
        window.layoutIfNeeded()
        await pause(1)
        print("focus: \(focused())")
    }

    func page(_ rows: [[UIView]], line: CGFloat = 120) async -> Page {
        let page = Page()
        page.view.backgroundColor = window.traitCollection.userInterfaceStyle == .dark ? UIColor(white: 0.1, alpha: 1) : UIColor(white: 0.85, alpha: 1)
        page.fill(rows, line: line)
        await show(page)
        return page
    }

    // Moves the focus, records it and leaves a picture of where it ends.
    func go(_ button: Remote, _ name: String, _ seconds: Double = 0.9) async {
        await record(name, seconds) { await press(button) }
        print("\(name): \(focused())")
        await snap(name)
    }

    // MARK: Scenes

    func styles() async {
        await show(Page())
        let traits = window.traitCollection
        let fonts: [(String, UIFont.TextStyle)] = [
            ("title1", .title1), ("title2", .title2), ("title3", .title3), ("headline", .headline), ("subheadline", .subheadline), ("body", .body),
            ("callout", .callout), ("footnote", .footnote), ("caption1", .caption1), ("caption2", .caption2),
        ]
        let colors: [(String, UIColor)] = [
            ("label", .label), ("secondaryLabel", .secondaryLabel), ("tertiaryLabel", .tertiaryLabel), ("quaternaryLabel", .quaternaryLabel),
            ("placeholder", .placeholderText), ("separator", .separator), ("opaqueSeparator", .opaqueSeparator), ("link", .link),
            ("red", .systemRed), ("orange", .systemOrange), ("yellow", .systemYellow), ("green", .systemGreen), ("mint", .systemMint), ("teal", .systemTeal),
            ("cyan", .systemCyan), ("blue", .systemBlue), ("indigo", .systemIndigo), ("purple", .systemPurple), ("pink", .systemPink), ("brown", .systemBrown),
            ("gray", .systemGray), ("tint", .tintColor),
        ]
        let page = window.rootViewController!
        save([
            "fonts": Dictionary(uniqueKeysWithValues: fonts.map { ($0.0, describe(UIFont.preferredFont(forTextStyle: $0.1)) ?? [:]) }),
            "colors": Dictionary(uniqueKeysWithValues: colors.map { ($0.0, hex($0.1, traits) ?? "") }),
            "window": numbers(window.bounds), "scale": number(traits.displayScale),
            "safe": [number(window.safeAreaInsets.top), number(window.safeAreaInsets.left), number(window.safeAreaInsets.bottom), number(window.safeAreaInsets.right)],
            "margins": [number(page.view.layoutMargins.top), number(page.view.layoutMargins.left), number(page.systemMinimumLayoutMargins.leading)],
            "classes": [traits.horizontalSizeClass.rawValue, traits.verticalSizeClass.rawValue],
            "family": UIFont.systemFont(ofSize: 29).familyName, "category": traits.preferredContentSizeCategory.rawValue,
        ] as [String: Any], "styles")
    }

    func buttons() async {
        let configurations: [UIButton.Configuration] = [.plain(), .gray(), .tinted(), .filled(), .glass(), .prominentGlass()]
        let rows = configurations.map { configuration -> [UIView] in
            [0, 1, 2, 3].map { index in
                var own = configuration
                if index != 1 { own.title = index == 3 ? "Unavailable" : "Button" }
                if index != 0 { own.image = UIImage(systemName: "play.fill") }
                if index == 2 { own.subtitle = "Subtitle"; own.imagePadding = 12 }
                let button = UIButton(configuration: own)
                button.isEnabled = index != 3
                return button
            }
        }
        let system = UIButton(type: .system)
        system.setTitle("System", for: .normal)
        let selected = UIButton(configuration: .gray())
        selected.configuration?.title = "Selected"
        selected.isSelected = true
        _ = await page(rows + [[system, selected]])
        await snap("buttons")
        await go(.right, "buttons-right")
        await go(.right, "buttons-both")
        await go(.left, "buttons-left")
        await go(.left, "buttons-first")
        for name in ["gray", "tinted", "filled", "glass", "prominent", "system"] { await go(.down, "buttons-\(name)") }
        await go(.up, "buttons-up")
        await record("buttons-press", 1) { await press(.select, holding: 0.5) }
        SyntheticKey.send(Remote.select.rawValue, down: true)
        await pause(0.5)
        await snap("buttons-pressed")
        SyntheticKey.send(Remote.select.rawValue, down: false)
        await pause(0.5)
        // Without anywhere to go.
        await record("buttons-end", 1) { await press(.right); await pause(0.2); await press(.right); await pause(0.2); await press(.right) }
    }

    func posters() async {
        let size = CGSize(width: 320, height: 180)
        let images = (0..<4).map { index -> UIView in
            let view = UIImageView(image: picture(CGFloat(index) / 4, size))
            view.adjustsImageWhenAncestorFocused = true
            let button = UIButton(type: .custom)
            button.frame = CGRect(origin: .zero, size: size)
            button.addSubview(view)
            return button
        }
        let posters = (0..<4).map { index -> UIView in
            let poster = TVPosterView(image: picture(CGFloat(index) / 4 + 0.1, size))
            poster.title = "Title \(index + 1)"
            poster.subtitle = "Subtitle"
            poster.frame.size = CGSize(width: 320, height: 270)
            return poster
        }
        let captions = (0..<4).map { index -> UIView in
            let button = TVCaptionButtonView()
            button.contentImage = index % 2 == 0 ? UIImage(systemName: "play.fill") : nil
            button.contentText = index % 2 == 0 ? nil : "4K"
            button.title = "Caption"
            button.subtitle = "Below"
            button.frame.size = CGSize(width: 220, height: 200)
            return button
        }
        let cards = (0..<3).map { _ -> UIView in
            let card = TVCardView(frame: CGRect(x: 0, y: 0, width: 400, height: 160))
            let label = UILabel()
            label.text = "A card"
            label.sizeToFit()
            label.frame.origin = CGPoint(x: 24, y: 24)
            card.contentView.addSubview(label)
            return card
        }
        _ = await page([images, posters, captions, cards], line: 250)
        await snap("posters")
        await go(.right, "posters-image")
        await go(.down, "posters-poster")
        await go(.right, "posters-next")
        await go(.down, "posters-caption")
        await go(.down, "posters-card")
        await go(.right, "posters-cards")
        await go(.up, "posters-back")
        await record("posters-press", 1) { await press(.select, holding: 0.4) }
    }

    func shelf() async {
        let shelf = Shelf(collectionViewLayout: Shelf.layout())
        await show(shelf)
        await snap("shelf")
        for index in 0..<6 { await go(.right, "shelf-right-\(index)") }
        await go(.down, "shelf-down")
        await go(.down, "shelf-down-again")
        await go(.up, "shelf-up")
        // Held, the focus goes on by itself.
        await record("shelf-held", 1.5) { await press(.right, holding: 2.5) }
        await snap("shelf-held")
    }

    func tables() async {
        for (name, style) in [("plain", UITableView.Style.plain), ("grouped", .grouped)] {
            let rows = Rows(style: style)
            rows.title = "Table"
            let navigation = UINavigationController(rootViewController: rows)
            await show(navigation)
            await snap("table-\(name)")
            await go(.down, "table-\(name)-second")
            for _ in 0..<4 { await press(.down); await pause(0.4) }
            await go(.down, "table-\(name)-section")
            for index in 0..<4 { await go(.down, "table-\(name)-scroll-\(index)") }
            SyntheticKey.send(Remote.select.rawValue, down: true)
            await pause(0.4)
            await snap("table-\(name)-pressed")
            SyntheticKey.send(Remote.select.rawValue, down: false)
            await record("table-\(name)-select", 0.8) { await press(.select) }
            await snap("table-\(name)-selected")
        }
    }

    func tabBar(_ count: Int = 5) -> UITabBarController {
        let names = ["Listen Now", "Browse", "Videos", "Library", "Search"]
        let symbols = ["play.circle", "square.grid.2x2", "music.note.tv", "music.note.list", "magnifyingglass"]
        let tabs = UITabBarController()
        tabs.viewControllers = (0..<count).map { index in
            let shelf = Shelf(collectionViewLayout: Shelf.layout())
            shelf.tabBarItem = UITabBarItem(title: names[index], image: index == 4 ? UIImage(systemName: symbols[index]) : nil, tag: index)
            shelf.tabBarObservedScrollView = shelf.collectionView
            return shelf
        }
        return tabs
    }

    func tabs() async {
        let tabs = tabBar()
        await show(tabs)
        await snap("tabs")
        await go(.right, "tabs-next")
        await go(.right, "tabs-third")
        await go(.left, "tabs-back")
        await go(.down, "tabs-content")
        await go(.down, "tabs-hidden")
        await go(.down, "tabs-further")
        await go(.menu, "tabs-menu", 1.2)
        await go(.menu, "tabs-menu-again", 1.2)
        for item in tabs.tabBar.items ?? [] { item.image = UIImage(systemName: "star") }
        await pause(0.5)
        await snap("tabs-images")
    }

    func sidebar() async {
        await show(UIHostingController(rootView: SidebarPage()))
        await snap("sidebar")
        await go(.left, "sidebar-left")
        await go(.down, "sidebar-down")
        await go(.select, "sidebar-select", 1.2)
        await go(.menu, "sidebar-menu", 1.2)
    }

    func navigation() async {
        let first = Rows(style: .plain)
        first.title = "Library"
        first.navigationItem.rightBarButtonItems = [UIBarButtonItem(title: "Edit", image: nil, target: nil, action: nil), UIBarButtonItem(image: UIImage(systemName: "plus"), style: .plain, target: nil, action: nil)]
        let navigation = UINavigationController(rootViewController: first)
        await show(navigation)
        await snap("navigation")
        await go(.up, "navigation-bar")
        await go(.right, "navigation-bar-next")
        let second = Rows(style: .grouped)
        second.title = "Albums"
        await record("navigation-push", 1.2) { navigation.pushViewController(second, animated: true) }
        await snap("navigation-pushed")
        await record("navigation-pop", 1.2) { await press(.menu) }
        await snap("navigation-popped")
        let sheet = Rows(style: .plain)
        for (name, style) in [("full", UIModalPresentationStyle.fullScreen), ("blur", .blurOverFullScreen), ("form", .formSheet)] as [(String, UIModalPresentationStyle)] {
            sheet.modalPresentationStyle = style
            await record("present-\(name)", 1.2) { navigation.present(sheet, animated: true) }
            await snap("present-\(name)")
            await record("dismiss-\(name)", 1.2) { navigation.dismiss(animated: true) }
        }
    }

    func alerts() async {
        let shelf = Shelf(collectionViewLayout: Shelf.layout())
        await show(shelf)
        for (name, style, count) in [("alert", UIAlertController.Style.alert, 2), ("alert-three", .alert, 3), ("sheet", .actionSheet, 4)] {
            let alert = UIAlertController(title: "Delete This Song?", message: "It goes away from every device of yours.", preferredStyle: style)
            alert.addAction(UIAlertAction(title: "Delete", style: .destructive))
            alert.addAction(UIAlertAction(title: "Cancel", style: .cancel))
            for index in 2..<max(count, 2) { alert.addAction(UIAlertAction(title: "Option \(index)", style: .default)) }
            await record("\(name)-present", 1.2) { shelf.present(alert, animated: true) }
            await snap(name)
            await go(.down, "\(name)-down")
            await go(.down, "\(name)-down-again")
            await record("\(name)-dismiss", 1.2) { await press(.menu) }
            if shelf.presentedViewController != nil { shelf.dismiss(animated: true); await pause(1) }
        }
        let field = UIAlertController(title: "New Playlist", message: nil, preferredStyle: .alert)
        field.addTextField { $0.placeholder = "Name" }
        field.addAction(UIAlertAction(title: "Create", style: .default))
        shelf.present(field, animated: true)
        await pause(1.2)
        await snap("alert-field")
        shelf.dismiss(animated: false)
    }

    func controls() async {
        let segments = UISegmentedControl(items: ["Songs", "Albums", "Artists"])
        segments.selectedSegmentIndex = 0
        let field = UITextField(frame: CGRect(x: 0, y: 0, width: 500, height: 66))
        field.placeholder = "Placeholder"
        let filled = UITextField(frame: CGRect(x: 0, y: 0, width: 500, height: 66))
        filled.text = "Text"
        filled.clearButtonMode = .always
        let progress = UIProgressView(progressViewStyle: .default)
        progress.progress = 0.4
        progress.frame = CGRect(x: 0, y: 0, width: 600, height: progress.sizeThatFits(.zero).height)
        let spinner = UIActivityIndicatorView(style: .large)
        spinner.startAnimating()
        let small = UIActivityIndicatorView(style: .medium)
        small.startAnimating()
        let pages = UIPageControl()
        pages.numberOfPages = 5
        pages.currentPage = 1
        pages.isUserInteractionEnabled = true
        _ = await page([[segments], [field, filled], [pages], [progress, spinner, small]], line: 180)
        await snap("controls")
        await go(.right, "controls-segment")
        await go(.down, "controls-field")
        await go(.right, "controls-filled")
        await go(.down, "controls-pages")
        await record("controls-spin", 1.5) {}
    }

    func menus() async {
        let actions = ["Play Next", "Add to Library", "Share"].enumerated().map { index, name in
            UIAction(title: name, image: UIImage(systemName: ["text.line.first.and.arrowtriangle.forward", "plus", "square.and.arrow.up"][index])) { _ in }
        } + [UIAction(title: "Delete", image: UIImage(systemName: "trash"), attributes: .destructive) { _ in }]
        let button = UIButton(configuration: .gray())
        button.configuration?.title = "Menu"
        button.menu = UIMenu(title: "", children: [UIMenu(options: .displayInline, children: Array(actions[0..<2])), UIMenu(options: .displayInline, children: Array(actions[2...]))])
        button.showsMenuAsPrimaryAction = true
        let held = UIButton(configuration: .gray())
        held.configuration?.title = "Held"
        held.menu = button.menu
        _ = await page([[button, held]])
        await record("menu-open", 1.2) { await press(.select) }
        await snap("menu")
        await go(.down, "menu-down")
        await go(.down, "menu-down-again")
        await record("menu-close", 1.2) { await press(.menu) }
        await go(.right, "menu-held-focus")
        await record("menu-held-open", 1.5) { await press(.select, holding: 1.2) }
        await snap("menu-held")
        await record("menu-held-close", 1.2) { await press(.menu) }
    }

    func keyboard() async {
        let field = UITextField(frame: CGRect(x: 0, y: 0, width: 500, height: 66))
        field.placeholder = "Name"
        _ = await page([[field]])
        await record("keyboard-open", 1.5) { field.becomeFirstResponder() }
        await snap("keyboard")
        await go(.right, "keyboard-right")
        await go(.right, "keyboard-right-again")
        await go(.down, "keyboard-down")
        await record("keyboard-close", 1.5) { await press(.menu) }
        field.resignFirstResponder()
    }

    func search() async {
        let search = UISearchController(searchResultsController: Shelf(collectionViewLayout: Shelf.layout()))
        search.searchBar.placeholder = "Songs, Albums and Artists"
        search.searchBar.scopeButtonTitles = ["All", "Yours"]
        search.searchSuggestions = [UISearchSuggestionItem(localizedSuggestion: "Jazz"), UISearchSuggestionItem(localizedSuggestion: "Tango")]
        await show(UINavigationController(rootViewController: UISearchContainerViewController(searchController: search)))
        await pause(1)
        await snap("search")
        await go(.down, "search-down")
        await go(.down, "search-results")
        await go(.up, "search-up")
    }

    func swiftButtons() async {
        await show(UIHostingController(rootView: ButtonsPage()))
        await snap("swiftbuttons")
        for name in ["prominent", "plain", "card", "borderless", "glass", "link"] { await go(.down, "swiftbuttons-\(name)") }
        await go(.right, "swiftbuttons-right")
    }

    func swiftForm() async {
        await show(UIHostingController(rootView: FormPage()))
        await snap("swiftform")
        for index in 0..<8 { await go(.down, "swiftform-\(index)", 0.6) }
        await go(.up, "swiftform-up")
        await go(.select, "swiftform-select", 1.2)
    }

    func swiftList() async {
        await show(UIHostingController(rootView: ListPage()))
        await snap("swiftlist")
        await go(.down, "swiftlist-down")
        await go(.select, "swiftlist-push", 1.2)
        await go(.menu, "swiftlist-pop", 1.2)
    }

    func split() async {
        let split = UISplitViewController(style: .doubleColumn)
        let first = Rows(style: .plain), second = Shelf(collectionViewLayout: Shelf.layout())
        first.title = "Library"
        second.title = "Albums"
        split.setViewController(first, for: .primary)
        split.setViewController(second, for: .secondary)
        await show(split)
        await snap("split")
        await go(.right, "split-right")
        await go(.left, "split-left")
    }
}

// MARK: - SwiftUI

struct ButtonsPage: View {
    var body: some View {
        VStack(alignment: .leading, spacing: 40) {
            HStack(spacing: 40) { Button("Bordered") {}; Button("Another", systemImage: "play.fill") {}; Button("Unavailable") {}.disabled(true) }
            HStack(spacing: 40) { Button("Prominent") {}.buttonStyle(.borderedProminent); Button("Delete", role: .destructive) {} }
            HStack(spacing: 40) { Button("Plain") {}.buttonStyle(.plain) }
            HStack(spacing: 40) {
                ForEach(0..<3, id: \.self) { _ in
                    Button {} label: { VStack(alignment: .leading) { Text("A card").font(.headline); Text("With two lines") }.padding(24) }.buttonStyle(.card)
                }
            }
            HStack(spacing: 40) {
                ForEach(0..<4, id: \.self) { index in
                    Button {} label: { Image(uiImage: picture(CGFloat(index) / 4, CGSize(width: 320, height: 180))); Text("Title") }.buttonStyle(.borderless)
                }
            }
            HStack(spacing: 40) { Button("Glass") {}.buttonStyle(.glass); Button("Prominent Glass") {}.buttonStyle(.glassProminent) }
            HStack(spacing: 40) { Menu("Menu") { Button("One") {}; Button("Two") {} }; ProgressView().controlSize(.large); ProgressView(value: 0.4).frame(width: 400) }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
    }
}

struct FormPage: View {
    @State private var on = true
    @State private var choice = 0
    @State private var name = ""
    var body: some View {
        NavigationStack {
            Form {
                Section("Playback") {
                    Toggle("Automix", isOn: $on)
                    Toggle("Lossless", isOn: .constant(false))
                    Picker("Quality", selection: $choice) { Text("High").tag(0); Text("Best").tag(1) }
                    Picker("Order", selection: $choice) { Text("Title").tag(0); Text("Artist").tag(1) }.pickerStyle(.navigationLink)
                }
                Section {
                    TextField("Name", text: $name)
                    SecureField("Password", text: $name)
                    LabeledContent("Version", value: "1.0")
                    NavigationLink("About") { Text("About") }
                    Button("Sign Out", role: .destructive) {}
                } header: { Text("Account") } footer: { Text("What this section is for.") }
                Picker("Segments", selection: $choice) { Text("One").tag(0); Text("Two").tag(1) }.pickerStyle(.segmented)
            }
            .navigationTitle("Settings")
        }
    }
}

struct SidebarPage: View {
    var body: some View {
        TabView {
            Tab("Listen Now", systemImage: "play.circle") { ButtonsPage() }
            Tab("Browse", systemImage: "square.grid.2x2") { ListPage() }
            Tab("Library", systemImage: "music.note.list") { FormPage() }
            Tab("Search", systemImage: "magnifyingglass", role: .search) { ListPage() }
        }
        .tabViewStyle(.sidebarAdaptable)
    }
}

struct ListPage: View {
    var body: some View {
        NavigationStack {
            List {
                Section("Library") {
                    ForEach(["Playlists", "Artists", "Albums", "Songs"], id: \.self) { name in
                        NavigationLink { Text(name) } label: { Label(name, systemImage: "music.note") }
                    }
                }
                Section { ForEach(0..<20, id: \.self) { Text("Song \($0)") } }
            }
            .navigationTitle("Library")
        }
    }
}
