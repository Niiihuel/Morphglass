//
//  Created by niihuel on 2026/12/26.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Lists made of content configurations, the sizes and states of buttons, the items of bars that the system
// draws, and what is under something presented.

import UIKit

private let contents: [(String, () -> UIListContentConfiguration)] = [
    ("cell", { .cell() }), ("subtitle", { .subtitleCell() }), ("value", { .valueCell() }),
]

private func content(_ index: Int) -> UIListContentConfiguration {
    var content = contents[index % 3].1()
    content.text = "Title"
    if index % 3 > 0 { content.secondaryText = "Detail" }
    // The second three have an image.
    if index > 2 { content.image = UIImage(systemName: ["star", "folder", "trash"][index % 3]) }
    return content
}

private final class ConfiguredRows: UITableViewController {
    override func numberOfSections(in table: UITableView) -> Int { 2 }
    override func tableView(_ table: UITableView, numberOfRowsInSection section: Int) -> Int { 6 }
    override func tableView(_ table: UITableView, titleForHeaderInSection section: Int) -> String? { section == 1 ? "Header" : nil }
    override func tableView(_ table: UITableView, cellForRowAt path: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell(style: .default, reuseIdentifier: nil)
        cell.contentConfiguration = content(path.row)
        cell.accessoryType = path.row == 0 ? .disclosureIndicator : .none
        return cell
    }
}

@MainActor private final class ConfiguredList: UIViewController, UICollectionViewDataSource {
    let appearance: UICollectionLayoutListConfiguration.Appearance
    // Every section has a header, and none a footer.
    var headed = false
    lazy var list = UICollectionView(frame: view.bounds, collectionViewLayout: layout())
    private let cell = UICollectionView.CellRegistration<UICollectionViewListCell, Int> { cell, path, _ in
        cell.contentConfiguration = content(path.item)
        let accessories: [[UICellAccessory]] = [
            [.disclosureIndicator()], [.checkmark()], [.detail()], [.label(text: "Label"), .disclosureIndicator()],
            [.outlineDisclosure()], [.multiselect(displayed: .always), .reorder(displayed: .always)],
        ]
        cell.accessories = path.section == 0 ? accessories[path.item] : [.delete(), .reorder()]
    }
    private let boundary = { (kind: String) in
        UICollectionView.SupplementaryRegistration<UICollectionViewListCell>(elementKind: kind) { view, _, _ in
            var content = view.defaultContentConfiguration()
            content.text = kind == UICollectionView.elementKindSectionHeader ? "Header" : "Footer"
            view.contentConfiguration = content
        }
    }
    private lazy var header = boundary(UICollectionView.elementKindSectionHeader)
    private lazy var footer = boundary(UICollectionView.elementKindSectionFooter)

    init(_ appearance: UICollectionLayoutListConfiguration.Appearance) {
        self.appearance = appearance
        super.init(nibName: nil, bundle: nil)
    }

    required init?(coder: NSCoder) { nil }

    private func layout() -> UICollectionViewLayout {
        UICollectionViewCompositionalLayout { [appearance, headed] section, environment in
            var configuration = UICollectionLayoutListConfiguration(appearance: appearance)
            configuration.headerMode = section == 1 || headed ? .supplementary : .none
            configuration.footerMode = section == 1 && !headed ? .supplementary : .none
            return .list(using: configuration, layoutEnvironment: environment)
        }
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        _ = (header, footer)
        list.dataSource = self
        list.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(list)
    }

    func numberOfSections(in collectionView: UICollectionView) -> Int { 3 }
    func collectionView(_ collectionView: UICollectionView, numberOfItemsInSection section: Int) -> Int { 6 }
    func collectionView(_ list: UICollectionView, cellForItemAt path: IndexPath) -> UICollectionViewCell {
        list.dequeueConfiguredReusableCell(using: cell, for: path, item: path.item)
    }
    func collectionView(_ list: UICollectionView, viewForSupplementaryElementOfKind kind: String, at path: IndexPath) -> UICollectionReusableView {
        list.dequeueConfiguredReusableSupplementary(using: kind == UICollectionView.elementKindSectionHeader ? header : footer, for: path)
    }
}

// Rows with a selection, and a section that folds under its header.
private final class SidebarRows: UIViewController {
    let list: UICollectionView
    private var source: UICollectionViewDiffableDataSource<Int, String>!

    init(_ appearance: UICollectionLayoutListConfiguration.Appearance) {
        list = UICollectionView(frame: .zero, collectionViewLayout: UICollectionViewCompositionalLayout { section, environment in
            var configuration = UICollectionLayoutListConfiguration(appearance: appearance)
            configuration.headerMode = section == 1 ? .firstItemInSection : .none
            return .list(using: configuration, layoutEnvironment: environment)
        })
        super.init(nibName: nil, bundle: nil)
    }

    required init?(coder: NSCoder) { nil }

    override func viewDidLoad() {
        super.viewDidLoad()
        list.frame = view.bounds
        list.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(list)
        let cell = UICollectionView.CellRegistration<UICollectionViewListCell, String> { cell, path, name in
            var content = cell.defaultContentConfiguration()
            content.text = name
            if path.section == 0 || path.item > 0 {
                content.image = UIImage(systemName: ["house", "photo", "star"][path.item % 3])
            }
            cell.contentConfiguration = content
            if name == "Library" {
                cell.accessories = [.outlineDisclosure(options: .init(style: .header))]
            } else if name == "Photos" {
                cell.accessories = [.label(text: "3")]
            }
        }
        source = UICollectionViewDiffableDataSource(collectionView: list) { list, path, name in
            list.dequeueConfiguredReusableCell(using: cell, for: path, item: name)
        }
        var first = NSDiffableDataSourceSectionSnapshot<String>()
        first.append(["Home", "Photos", "Starred"])
        source.apply(first, to: 0, animatingDifferences: false)
        var second = NSDiffableDataSourceSectionSnapshot<String>()
        second.append(["Library"])
        second.append(["Favorites", "Shared", "Documents"], to: "Library")
        second.expand(["Library"])
        source.apply(second, to: 1, animatingDifferences: false)
    }

    func fold(_ folds: Bool) {
        var second = source.snapshot(for: 1)
        folds ? second.collapse(["Library"]) : second.expand(["Library"])
        source.apply(second, to: 1, animatingDifferences: true)
    }
}

extension Driver {
    // A split view and its sidebar, in both orientations.
    func splitsidebar() async {
        for (name, appearance) in [("sidebar", UICollectionLayoutListConfiguration.Appearance.sidebar), ("plain", .sidebarPlain)] {
            let split = UISplitViewController(style: .doubleColumn)
            let rows = SidebarRows(appearance)
            rows.title = "Mail"
            let content = Rows()
            content.title = "Content"
            split.setViewController(rows, for: .primary)
            split.setViewController(content, for: .secondary)
            await show(split)
            await snap("split-\(name)-portrait")
            await record("split-\(name)-show", 1.2) { split.show(.primary) }
            rows.list.selectItem(at: IndexPath(item: 0, section: 0), animated: false, scrollPosition: [])
            await pause(0.5)
            await snap("split-\(name)-shown")
            await record("split-\(name)-hide", 1.2) { split.hide(.primary) }
            guard let scene = split.view.window?.windowScene else { return }
            scene.requestGeometryUpdate(.iOS(interfaceOrientations: .landscapeRight)) { _ in }
            await pause(2)
            split.show(.primary)
            await pause(1)
            await snap("split-\(name)-landscape")
            await record("split-\(name)-fold", 1) { rows.fold(true) }
            await snap("split-\(name)-folded")
            await record("split-\(name)-unfold", 1) { rows.fold(false) }
            await record("split-\(name)-close", 1.2) { split.hide(.primary) }
            await snap("split-\(name)-closed")
            await record("split-\(name)-open", 1.2) { split.show(.primary) }
            scene.requestGeometryUpdate(.iOS(interfaceOrientations: .portrait)) { _ in }
            await pause(2)
        }
    }

    func configurations() async {
        for (name, style) in [("plain", UITableView.Style.plain), ("inset", .insetGrouped)] {
            let rows = ConfiguredRows(style: style)
            rows.title = "Rows"
            await show(UINavigationController(rootViewController: rows))
            await snap("configured-table-" + name)
        }
        for (name, appearance) in [
            ("plain", UICollectionLayoutListConfiguration.Appearance.plain), ("grouped", .grouped), ("inset", .insetGrouped),
            ("sidebar", .sidebar), ("sidebarplain", .sidebarPlain),
        ] {
            let rows = ConfiguredList(appearance)
            rows.title = "Rows"
            await show(UINavigationController(rootViewController: rows))
            await snap("configured-" + name)
            rows.list.setContentOffset(CGPoint(x: 0, y: 300), animated: false)
            await pause(0.4)
            await snap("configured-\(name)-end")
            await record("configured-\(name)-edit", 1) { rows.list.isEditing = true }
            await snap("configured-\(name)-editing")
        }
    }

    // The headers of plain lists where they stay at the edge, and while the next one pushes them away.
    func pinned() async {
        for bar in [true, false] {
            let rows = TableRows(style: .plain)
            rows.title = "Rows"
            await show(bar ? UINavigationController(rootViewController: rows) : rows)
            let table = rows.tableView!
            let edge = table.rectForHeader(inSection: 1).minY - table.adjustedContentInset.top
            for (name, distance) in [("held", -80.0), ("pushed", -20), ("reached", 0), ("after", 30)] {
                table.setContentOffset(CGPoint(x: 0, y: edge + distance), animated: false)
                await pause(0.4)
                await snap("pinned-\(bar ? "table" : "bare")-" + name)
            }
        }
        let rows = ConfiguredList(.plain)
        rows.title = "Rows"
        await show(UINavigationController(rootViewController: rows))
        let list = rows.list
        let layout = list.collectionViewLayout
        let header = layout.layoutAttributesForSupplementaryView(ofKind: UICollectionView.elementKindSectionHeader, at: IndexPath(item: 0, section: 1))
        let last = layout.layoutAttributesForItem(at: IndexPath(item: 5, section: 1))
        guard let header, let last else { return }
        let top = list.adjustedContentInset.top
        for (name, y) in [("before", header.frame.minY - 20), ("after", header.frame.minY + 30), ("end", last.frame.maxY - 20)] {
            list.setContentOffset(CGPoint(x: 0, y: y - top), animated: false)
            await pause(0.4)
            await snap("pinned-list-" + name)
        }
    }

    // How a pinned header leaves as the next one comes, of a table with and without footers and of a list.
    func pushing() async {
        let steps: [CGFloat] = [-70, -60, -52, -46, -40, -36, -32, -28, -24, -20, -16, -12, -8, -4, -1, 0, 4]
        let rows = TableRows(style: .plain)
        rows.title = "Rows"
        await show(UINavigationController(rootViewController: rows))
        let table = rows.tableView!
        for section in 1...2 {
            let edge = table.rectForHeader(inSection: section).minY - table.adjustedContentInset.top
            for step in steps {
                table.setContentOffset(CGPoint(x: 0, y: edge + step), animated: false)
                await pause(0.3)
                await snap("pushing-table-\(section)-\(Int(-step))")
            }
        }
        let configured = ConfiguredList(.plain)
        configured.headed = true
        configured.title = "Rows"
        await show(UINavigationController(rootViewController: configured))
        let list = configured.list
        let kind = UICollectionView.elementKindSectionHeader
        let next = list.collectionViewLayout.layoutAttributesForSupplementaryView(ofKind: kind, at: IndexPath(item: 0, section: 1))
        guard let next else { return }
        let edge = next.frame.minY - list.adjustedContentInset.top
        for step in steps {
            list.setContentOffset(CGPoint(x: 0, y: edge + step), animated: false)
            await pause(0.3)
            await snap("pushing-list-\(Int(-step))")
        }
    }

    // What a button of each style looks like in each size and state, and what the bars make of the system's items.
    func styles() async {
        let styles: [(String, UIButton.Configuration)] = [
            ("plain", .plain()), ("gray", .gray()), ("tinted", .tinted()), ("filled", .filled()), ("glass", .glass()),
            ("prominent", .prominentGlass()),
        ]
        let sizes: [UIButton.Configuration.Size] = [.mini, .small, .medium, .large]
        func buttons(_ change: (UIButton) -> Void) async -> Page {
            let page = await page()
            for (row, style) in styles.enumerated() {
                for (column, size) in sizes.enumerated() {
                    var configuration = style.1
                    configuration.buttonSize = size
                    configuration.title = "Title"
                    if column % 2 == 1 {
                        configuration.image = UIImage(systemName: "star")
                        configuration.imagePadding = 4
                    }
                    let button = UIButton(configuration: configuration)
                    page.view.addSubview(button)
                    button.frame = CGRect(origin: CGPoint(x: 16 + 95 * CGFloat(column), y: 90 + 70 * CGFloat(row)), size: button.sizeThatFits(.zero))
                    change(button)
                }
            }
            return page
        }
        _ = await buttons { _ in }
        await pause(0.5)
        await snap("styles")
        _ = await buttons { $0.isEnabled = false }
        await pause(0.5)
        await snap("styles-disabled")
        _ = await buttons { $0.isHighlighted = true }
        await pause(0.5)
        await snap("styles-highlighted")
        _ = await buttons { $0.isSelected = true }
        await pause(0.5)
        await snap("styles-selected")
        let items: [[UIBarButtonItem.SystemItem]] = [
            [.done, .cancel], [.close, .add], [.edit, .save], [.search, .compose], [.action, .trash], [.undo, .redo],
        ]
        let bars = await self.page()
        for (index, pair) in items.enumerated() {
            let bar = UINavigationBar(frame: CGRect(x: 0, y: 80 + 70 * CGFloat(index), width: bars.view.bounds.width, height: 54))
            let item = UINavigationItem(title: "Title")
            item.leftBarButtonItem = UIBarButtonItem(systemItem: pair[0])
            item.rightBarButtonItem = UIBarButtonItem(systemItem: pair[1])
            bar.items = [item]
            bars.view.addSubview(bar)
        }
        await pause(0.5)
        await snap("styles-items")
    }

    // The tint of what is under a popover.
    func dimming() async {
        let page = await page()
        page.navigationItem.title = "Title"
        let configurations: [UIButton.Configuration] = [.plain(), .gray(), .tinted(), .filled(), .glass(), .prominentGlass()]
        for (index, style) in configurations.enumerated() {
            for (column, color) in [nil, UIColor.systemRed].enumerated() {
                var configuration = style
                configuration.title = "Title"
                configuration.image = UIImage(systemName: "star.fill")
                let button = UIButton(configuration: configuration)
                button.tintColor = color
                button.isEnabled = true
                page.place(button, 380 + 60 * CGFloat(index), x: 16 + 180 * CGFloat(column), width: 150, height: 44)
            }
        }
        let toggle = UISwitch()
        toggle.isOn = true
        page.place(toggle, 750)
        let slider = page.place(UISlider(), 750, x: 100, width: 200)
        slider.value = 0.5
        page.place(UIImageView(image: UIImage(systemName: "heart.fill")), 755, x: 330)
        let source = UIView(frame: CGRect(x: 190, y: 80, width: 20, height: 20))
        page.view.addSubview(source)
        await pause(0.4)
        await snap("dimming-before")
        let content = UIViewController()
        content.preferredContentSize = CGSize(width: 220, height: 160)
        content.modalPresentationStyle = .popover
        content.popoverPresentationController?.sourceView = source
        content.popoverPresentationController?.delegate = self
        await record("dimming-present", 1.2) { page.present(content, animated: true) }
        await snap("dimming")
        page.dismiss(animated: false)
        let colors: [(String, UIColor)] = [
            ("blue", .systemBlue), ("red", .systemRed), ("green", .systemGreen), ("purple", UIColor(red: 0.5, green: 0.1, blue: 0.9, alpha: 1)),
            ("half", UIColor(red: 0.5, green: 0.1, blue: 0.9, alpha: 0.5)), ("white", .white), ("black", .black), ("label", .label),
        ]
        save(colors.map { name, color -> [String: Any] in
            let view = UIView()
            page.view.addSubview(view)
            view.tintColor = color
            view.tintAdjustmentMode = .dimmed
            defer { view.removeFromSuperview() }
            return ["name": name, "dimmed": hex(view.tintColor, view.traitCollection) ?? "none"]
        }, "dimming-colors")
    }
}
