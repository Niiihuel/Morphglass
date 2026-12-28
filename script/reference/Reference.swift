//
//  Created by niihuel on 2026/12/25.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Shows Apple's own controls in the simulator and records what they look like, so that this kit's match them:
// each `snap` writes the view hierarchy and asks run.sh for a screenshot, and each `record` samples every layer
// that moves, with the animations behind it. script/reference/run.sh runs it.

import UIKit

final class Page: UIViewController {
    var background = UIColor.systemBackground
    override func viewDidLoad() { view.backgroundColor = background }

    @discardableResult func place<T: UIView>(_ child: T, _ y: CGFloat, x: CGFloat = 16, width: CGFloat? = nil, height: CGFloat? = nil) -> T {
        view.addSubview(child)
        let room = CGSize(width: width ?? view.bounds.width - 2 * x, height: height ?? .greatestFiniteMagnitude)
        let fitted = child.sizeThatFits(room)
        child.frame = CGRect(x: x, y: y, width: width ?? fitted.width, height: height ?? fitted.height)
        return child
    }
}

final class Rows: UITableViewController {
    var count = 60
    // That of every row.
    var menu: UIMenu?
    override func tableView(_ table: UITableView, contextMenuConfigurationForRowAt path: IndexPath, point: CGPoint) -> UIContextMenuConfiguration? {
        menu.map { menu in UIContextMenuConfiguration(actionProvider: { _ in menu }) }
    }

    override func tableView(_ table: UITableView, numberOfRowsInSection section: Int) -> Int { count }
    override func tableView(_ table: UITableView, cellForRowAt path: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell()
        cell.textLabel?.text = "Row \(path.row + 1)"
        return cell
    }
}

@MainActor final class Driver: NSObject, UIPopoverPresentationControllerDelegate, UICalendarViewDelegate, UICalendarSelectionSingleDateDelegate, UICalendarSelectionMultiDateDelegate, UIPageViewControllerDataSource {
    let window: UIWindow
    init(_ window: UIWindow) { self.window = window }

    func show(_ controller: UIViewController) async {
        window.rootViewController = controller
        window.layoutIfNeeded()
        await pause(0.6)
    }

    func page(_ background: UIColor = .systemBackground) async -> Page {
        let page = Page()
        page.background = background
        await show(page)
        return page
    }

    // MARK: Scenes

    func run(_ wanted: Set<String>) async {
        let scenes: [(String, () async -> Void)] = [
            ("stack", stack), ("toolbar", toolbar), ("search", search), ("searchcontroller", searchController),
            ("tabs", tabs), ("popover", popover), ("refresh", refresh), ("date", dates), ("calendar", calendar),
            ("textview", textView), ("unavailable", unavailable), ("color", color), ("pages", pages),
            ("sheet", actionSheet), ("button", buttons), ("swiftui", swiftUI), ("table", table),
            ("controls", controls), ("alert", alerts), ("menu", menus), ("navigation", navigation), ("detents", detents), ("sheettouch", sheetTouches),
            ("list", lists), ("text", texts), ("tabtouch", tabTouches), ("glass", glass), ("glassparts", glassParts), ("zoom", zoom), ("effects", effects), ("alleffects", allEffects),
            ("sources", glassSources), ("barsources", barSources), ("configurations", configurations), ("pinned", pinned), ("styles", styles), ("dimming", dimming),
            ("editing", editing), ("pulling", pulling), ("opened", opened), ("moretab", moretab), ("tabsidebar", tabsidebar), ("tabsidebarwide", tabsidebarwide), ("tabpaging", tabpaging), ("minimizing", minimizing), ("minimizingback", minimizingBack), ("searchtab", searchTab), ("searchhiding", searchHiding), ("searchshort", searchShort), ("searchscopes", searchScopes), ("searchbutton", searchButton), ("accessorysidebar", accessorySidebar), ("tabsearch", tabsearch), ("splitsidebar", splitsidebar), ("sides", sides), ("searchstyles", searchStyles), ("pushing", pushing), ("buttonshapes", buttonShapes), ("breaks", breaks), ("weights", weights), ("musicsymbols", musicsymbols), ("compact", compactPlaces), ("remaining", remaining),
            ("material", material), ("blurs", blurs), ("menuheld", menuheld), ("editpages", editpages), ("selections", selections), ("pullshort", pullshort), ("tints", tinted), ("scrollaway", scrollaway),
            ("cardclasses", cardClasses), ("cardsettings", cardSettings), ("devicecard", deviceCard), ("overflow", overflow), ("keyboard", keyboard), ("keyboardbar", keyboardBar),
            ("charts", charts), ("chartnumbers", chartNumbers), ("chartmotion", chartMotion), ("chartselection", chartSelection), ("chartscrolling", chartScrolling),
        ]
        for (name, scene) in scenes where wanted.isEmpty || wanted.contains(name) {
            await scene()
            window.rootViewController?.dismiss(animated: false)
        }
    }

    // Frames of every distribution and alignment, for the tests of StackView.
    func stack() async {
        final class Box: UIView {
            let natural: CGSize
            let baseline: CGFloat
            init(_ natural: CGSize, _ baseline: CGFloat = 0) {
                self.natural = natural
                self.baseline = baseline
                super.init(frame: .zero)
            }
            required init?(coder: NSCoder) { nil }
            override var intrinsicContentSize: CGSize { natural }
        }
        let page = await page()
        var cases: [[String: Any]] = []
        let distributions: [(String, UIStackView.Distribution)] = [
            ("fill", .fill), ("fillEqually", .fillEqually), ("fillProportionally", .fillProportionally),
            ("equalSpacing", .equalSpacing), ("equalCentering", .equalCentering),
        ]
        let alignments: [(String, UIStackView.Alignment)] = [
            ("fill", .fill), ("leading", .leading), ("center", .center), ("trailing", .trailing),
        ]
        for axis in [NSLayoutConstraint.Axis.horizontal, .vertical] {
            for (distribution, d) in distributions {
                for (alignment, a) in alignments {
                    for spacing in [CGFloat(0), 10] {
                        for size in [CGSize(width: 300, height: 200), CGSize(width: 130, height: 90)] {
                            for hidden in [false, true] {
                                let boxes = [CGSize(width: 40, height: 30), CGSize(width: 80, height: 50), CGSize(width: 60, height: 20)].map { Box($0) }
                                boxes[1].isHidden = hidden
                                let stack = UIStackView(arrangedSubviews: boxes)
                                stack.axis = axis
                                stack.distribution = d
                                stack.alignment = a
                                stack.spacing = spacing
                                let fitting = stack.systemLayoutSizeFitting(UIView.layoutFittingCompressedSize)
                                stack.frame = CGRect(origin: .zero, size: size)
                                page.view.addSubview(stack)
                                stack.layoutIfNeeded()
                                cases.append([
                                    "axis": axis == .horizontal ? "horizontal" : "vertical", "distribution": distribution,
                                    "alignment": alignment, "spacing": number(spacing), "size": [number(size.width), number(size.height)],
                                    "hidden": hidden, "fitting": [number(fitting.width), number(fitting.height)],
                                    "frames": boxes.map { numbers($0.frame) },
                                ])
                                stack.removeFromSuperview()
                            }
                        }
                    }
                }
            }
        }
        save(cases, "stack")
    }

    func items() -> [UIBarButtonItem] {
        [
            UIBarButtonItem(systemItem: .action), UIBarButtonItem(systemItem: .flexibleSpace),
            UIBarButtonItem(image: UIImage(systemName: "folder")), UIBarButtonItem(image: UIImage(systemName: "bookmark")),
            UIBarButtonItem(systemItem: .flexibleSpace), UIBarButtonItem(title: "Edit"),
        ]
    }

    func toolbar() async {
        let page = await page()
        let bar = UIToolbar(frame: CGRect(x: 0, y: 120, width: page.view.bounds.width, height: 44))
        bar.items = items()
        page.view.addSubview(bar)
        let mixed = UIToolbar(frame: CGRect(x: 0, y: 220, width: page.view.bounds.width, height: 44))
        let done = UIBarButtonItem(systemItem: .done)
        let disabled = UIBarButtonItem(title: "Off")
        disabled.isEnabled = false
        mixed.items = [disabled, .fixedSpace(20), UIBarButtonItem(title: "Two"), .flexibleSpace(), done]
        page.view.addSubview(mixed)
        await pause(0.4)
        await snap("toolbar")

        let rows = Rows()
        rows.title = "Rows"
        rows.toolbarItems = items()
        let navigation = UINavigationController(rootViewController: rows)
        await show(navigation)
        navigation.setToolbarHidden(false, animated: false)
        await pause(0.5)
        await snap("toolbar-navigation")
        await record("toolbar-hide", 0.9) { navigation.setToolbarHidden(true, animated: true) }
        await record("toolbar-show", 0.9) { navigation.setToolbarHidden(false, animated: true) }
    }

    func search() async {
        let page = await page()
        var bars: [UISearchBar] = []
        for (index, style) in [UISearchBar.Style.default, .prominent, .minimal].enumerated() {
            let bar = UISearchBar(frame: CGRect(x: 0, y: 80 + 70 * CGFloat(index), width: page.view.bounds.width, height: 56))
            bar.searchBarStyle = style
            bar.placeholder = "Search"
            page.view.addSubview(bar)
            bars.append(bar)
        }
        let full = UISearchBar(frame: CGRect(x: 0, y: 290, width: page.view.bounds.width, height: 100))
        full.text = "Wellington"
        full.showsCancelButton = true
        full.showsBookmarkButton = true
        full.scopeButtonTitles = ["All", "Songs", "Albums"]
        full.showsScopeBar = true
        full.sizeToFit()
        page.view.addSubview(full)
        let field = UISearchTextField(frame: CGRect(x: 16, y: 410, width: 300, height: 44))
        field.placeholder = "Search"
        page.view.addSubview(field)
        let token = UISearchTextField(frame: CGRect(x: 16, y: 470, width: 300, height: 44))
        token.insertToken(UISearchToken(icon: UIImage(systemName: "person"), text: "Ana"), at: 0)
        page.view.addSubview(token)
        await pause(0.4)
        await snap("search")
        await record("search-focus", 1.2) { bars[0].becomeFirstResponder() }
        await snap("search-focused")
        await record("search-cancel", 1) { bars[0].setShowsCancelButton(true, animated: true) }
        bars[0].text = "Rio"
        await pause(0.5)
        await snap("search-typed")
        await record("search-end", 1) {
            bars[0].setShowsCancelButton(false, animated: true)
            bars[0].resignFirstResponder()
        }
    }

    func searchController() async {
        for (name, placement) in [("stacked", UINavigationItem.SearchBarPlacement.stacked), ("integrated", .integrated)] {
            let rows = Rows()
            rows.title = "Rows"
            let search = UISearchController(searchResultsController: nil)
            rows.navigationItem.searchController = search
            rows.navigationItem.preferredSearchBarPlacement = placement
            rows.navigationItem.hidesSearchBarWhenScrolling = false
            await show(UINavigationController(rootViewController: rows))
            await snap("searchcontroller-" + name)
            await record("searchcontroller-\(name)-open", 1.2) { search.isActive = true }
            await snap("searchcontroller-\(name)-active")
            await record("searchcontroller-\(name)-close", 1.2) { search.isActive = false }
        }
    }

    func tabs() async {
        func make(_ title: String, _ symbol: String, _ index: Int) -> UIViewController {
            let rows = Rows()
            rows.title = title
            let navigation = UINavigationController(rootViewController: rows)
            navigation.tabBarItem = UITabBarItem(title: title, image: UIImage(systemName: symbol), tag: index)
            return navigation
        }
        let names = [("Home", "house"), ("Browse", "square.grid.2x2"), ("Radio", "dot.radiowaves.left.and.right"), ("Library", "music.note.list"), ("More", "ellipsis"), ("Extra", "star")]
        let tabs = UITabBarController()
        tabs.viewControllers = names.prefix(4).enumerated().map { make($1.0, $1.1, $0) }
        await show(tabs)
        tabs.viewControllers?[1].tabBarItem.badgeValue = "3"
        tabs.viewControllers?[2].tabBarItem.badgeValue = "128"
        tabs.viewControllers?[3].tabBarItem.badgeValue = ""
        await pause(0.4)
        await snap("tabs")
        await record("tabs-select", 1) { tabs.selectedIndex = 2 }
        await snap("tabs-selected")
        await record("tabs-hide", 1) { tabs.setTabBarHidden(true, animated: true) }
        await record("tabs-show", 1) { tabs.setTabBarHidden(false, animated: true) }
        tabs.bottomAccessory = UITabAccessory(contentView: { let label = UILabel(); label.text = "Now Playing"; label.textAlignment = .center; return label }())
        await pause(0.8)
        await snap("tabs-accessory")
        tabs.tabBarMinimizeBehavior = .onScrollDown
        if let table = all(UITableView.self, in: tabs.view).last(where: { $0.window != nil }) {
            await record("tabs-minimize", 1.6) { table.setContentOffset(CGPoint(x: 0, y: 500), animated: true) }
            await snap("tabs-minimized")
        }
        let many = UITabBarController()
        many.viewControllers = names.enumerated().map { make($1.0, $1.1, $0) }
        await show(many)
        await snap("tabs-many")
        many.selectedIndex = 4
        await pause(0.5)
        await snap("tabs-more")
    }

    func popover() async {
        let page = await page(.systemGroupedBackground)
        for (name, direction, origin) in [
            ("up", UIPopoverArrowDirection.up, CGPoint(x: 160, y: 120)), ("down", .down, CGPoint(x: 160, y: 700)),
            ("left", .left, CGPoint(x: 10, y: 400)), ("right", .right, CGPoint(x: 330, y: 400)), ("corner", .any, CGPoint(x: 340, y: 60)),
        ] {
            let button = UIButton(configuration: .gray(), primaryAction: UIAction(title: "Show") { _ in })
            button.frame = CGRect(origin: origin, size: CGSize(width: 60, height: 36))
            page.view.addSubview(button)
            let content = UIViewController()
            content.preferredContentSize = CGSize(width: 220, height: 160)
            let label = UILabel(frame: CGRect(x: 16, y: 16, width: 180, height: 24))
            label.text = "Popover"
            content.view.addSubview(label)
            content.modalPresentationStyle = .popover
            content.popoverPresentationController?.sourceView = button
            content.popoverPresentationController?.permittedArrowDirections = direction
            content.popoverPresentationController?.delegate = self
            await record("popover-\(name)-present", 1.2) { page.present(content, animated: true) }
            await snap("popover-" + name)
            await record("popover-\(name)-dismiss", 1) { page.dismiss(animated: true) }
            button.removeFromSuperview()
        }
    }

    nonisolated func adaptivePresentationStyle(for controller: UIPresentationController, traitCollection: UITraitCollection) -> UIModalPresentationStyle { .none }

    func refresh() async {
        let rows = Rows()
        rows.title = "Rows"
        let control = UIRefreshControl()
        rows.refreshControl = control
        await show(UINavigationController(rootViewController: rows))
        let top = rows.tableView.contentOffset.y
        for pull in [20, 40, 60, 80, 100, 120, 140] as [CGFloat] {
            rows.tableView.contentOffset.y = top - pull
            await pause(0.15)
            await snap("refresh-pull-\(Int(pull))")
        }
        rows.tableView.contentOffset.y = top
        await pause(0.4)
        await record("refresh-begin", 2.4) {
            control.beginRefreshing()
            rows.tableView.setContentOffset(CGPoint(x: 0, y: top - control.bounds.height), animated: true)
        }
        await snap("refresh-refreshing")
        await record("refresh-end", 1.4) { control.endRefreshing() }
        control.attributedTitle = NSAttributedString(string: "Updating")
        control.beginRefreshing()
        rows.tableView.contentOffset.y = top - control.bounds.height
        await pause(0.8)
        await snap("refresh-title")
        control.endRefreshing()
    }

    func picker(_ mode: UIDatePicker.Mode, _ style: UIDatePickerStyle) -> UIDatePicker {
        let picker = UIDatePicker()
        picker.locale = Locale(identifier: "en_US")
        picker.datePickerMode = mode
        picker.preferredDatePickerStyle = style
        picker.date = date
        return picker
    }

    func dates() async {
        let modes: [(String, UIDatePicker.Mode)] = [("date", .date), ("time", .time), ("both", .dateAndTime)]
        let compact = await page()
        for (index, mode) in modes.enumerated() { compact.place(picker(mode.1, .compact), 100 + 60 * CGFloat(index)) }
        await pause(0.4)
        await snap("date-compact")
        await record("date-compact-open", 1.2) { press("CompactDateLabel") }
        await snap("date-compact-opened")
        for (name, mode) in modes {
            let inline = await page()
            let shown = inline.place(picker(mode, .inline), 100, width: 361, height: mode == .time ? nil : 420)
            await pause(0.5)
            await snap("date-inline-" + name)
            if mode == .date {
                await record("date-inline-next", 1.2) { shown.setDate(Calendar.current.date(byAdding: .month, value: 1, to: date)!, animated: true) }
                await record("date-inline-year", 1.2) { press("MonthYear") }
                await snap("date-inline-year")
            }
        }
        for (name, mode) in modes + [("countdown", .countDownTimer), ("month", .yearAndMonth)] {
            let wheels = await page()
            wheels.place(picker(mode, .wheels), 100, width: 361)
            await pause(0.5)
            await snap("date-wheels-" + name)
        }
    }

    func calendar() async {
        for (name, month) in [("december", 12), ("august", 8), ("february", 2)] {
            let page = await page()
            let view = UICalendarView()
            view.calendar = Calendar(identifier: .gregorian)
            view.locale = Locale(identifier: "en_US")
            view.fontDesign = .default
            view.delegate = self
            view.visibleDateComponents = DateComponents(calendar: view.calendar, year: 2026, month: month)
            let selection = UICalendarSelectionSingleDate(delegate: self)
            view.selectionBehavior = selection
            selection.setSelected(DateComponents(calendar: view.calendar, year: 2026, month: month, day: 10), animated: false)
            page.place(view, 100, width: 361, height: 460)
            await pause(0.6)
            await snap("calendar-" + name)
            if month == 12 {
                await record("calendar-select", 0.8) { selection.setSelected(DateComponents(calendar: view.calendar, year: 2026, month: 12, day: 16), animated: true) }
                await record("calendar-next", 1.2) { view.setVisibleDateComponents(DateComponents(calendar: view.calendar, year: 2027, month: 1), animated: true) }
            }
        }
        let page = await page()
        let view = UICalendarView()
        view.calendar = Calendar(identifier: .gregorian)
        view.visibleDateComponents = DateComponents(calendar: view.calendar, year: 2026, month: 12)
        let several = UICalendarSelectionMultiDate(delegate: self)
        view.selectionBehavior = several
        several.setSelectedDates([8, 9, 10, 17, 25].map { DateComponents(calendar: view.calendar, year: 2026, month: 12, day: $0) }, animated: false)
        view.availableDateRange = DateInterval(start: Calendar.current.date(byAdding: .day, value: -20, to: date)!, duration: 86400 * 24)
        page.place(view, 100, width: 361, height: 460)
        await pause(0.6)
        await snap("calendar-several")
    }

    func calendarView(_ view: UICalendarView, decorationFor components: DateComponents) -> UICalendarView.Decoration? {
        switch components.day {
        case 4: return .default()
        case 5: return .default(color: .systemRed, size: .small)
        case 6: return .default(color: .systemRed, size: .large)
        case 11: return .image(UIImage(systemName: "star.fill"), color: .systemOrange, size: .medium)
        case 12: return .customView { let label = UILabel(); label.text = "9"; return label }
        default: return nil
        }
    }

    func dateSelection(_ selection: UICalendarSelectionSingleDate, didSelectDate components: DateComponents?) {}
    func multiDateSelection(_ selection: UICalendarSelectionMultiDate, didSelectDate components: DateComponents) {}
    func multiDateSelection(_ selection: UICalendarSelectionMultiDate, didDeselectDate components: DateComponents) {}

    func textView() async {
        let page = await page()
        let view = UITextView(frame: CGRect(x: 16, y: 100, width: 361, height: 200))
        view.backgroundColor = .secondarySystemBackground
        view.text = "The quick brown fox jumps over the lazy dog.\n\nA second paragraph that wraps over more than one line of the view."
        page.view.addSubview(view)
        let body = UITextView(frame: CGRect(x: 16, y: 320, width: 361, height: 120))
        body.font = .preferredFont(forTextStyle: .body)
        body.text = view.text
        page.view.addSubview(body)
        await pause(0.4)
        await snap("textview")
        body.becomeFirstResponder()
        body.selectedRange = NSRange(location: 4, length: 11)
        await pause(1)
        await snap("textview-selected")
        body.selectedRange = NSRange(location: 40, length: 90)
        await pause(0.6)
        await snap("textview-lines")
    }

    func unavailable() async {
        var full = UIContentUnavailableConfiguration.empty()
        full.image = UIImage(systemName: "tray")
        full.text = "No Mail"
        full.secondaryText = "New messages you receive will appear here."
        full.button = .borderedProminent()
        full.button.title = "Refresh"
        full.secondaryButton = .plain()
        full.secondaryButton.title = "Settings"
        var typed = UIContentUnavailableConfiguration.search()
        typed.text = "No Results for \u{201C}Rio\u{201D}"
        for (name, configuration) in [("empty", full), ("search", UIContentUnavailableConfiguration.search()), ("typed", typed), ("loading", .loading())] {
            let page = await page()
            page.contentUnavailableConfiguration = configuration
            await pause(0.4)
            await snap("unavailable-" + name)
        }
    }

    func color() async {
        let page = await page()
        let well = page.place(UIColorWell(), 100)
        well.selectedColor = .systemTeal
        page.place(UIColorWell(), 160)
        await pause(0.4)
        await snap("color-well")
        let picker = UIColorPickerViewController()
        picker.selectedColor = .systemTeal
        page.present(picker, animated: false)
        await pause(2)
        await snap("color-picker")
        page.dismiss(animated: false)
        await pause(0.4)
        page.present(UIFontPickerViewController(), animated: false)
        await pause(2)
        await snap("font-picker")
    }

    private var sheets: [UIViewController] = []

    func pages() async {
        sheets = [UIColor.systemRed, .systemGreen, .systemBlue].map { color in
            let page = UIViewController()
            page.view.backgroundColor = color
            return page
        }
        for (name, style) in [("scroll", UIPageViewController.TransitionStyle.scroll), ("curl", .pageCurl)] {
            let pages = UIPageViewController(transitionStyle: style, navigationOrientation: .horizontal, options: style == .scroll ? [.interPageSpacing: 20] : nil)
            pages.dataSource = self
            pages.setViewControllers([sheets[0]], direction: .forward, animated: false)
            await show(pages)
            await snap("pages-" + name)
            await record("pages-\(name)-next", 1.2) { pages.setViewControllers([self.sheets[1]], direction: .forward, animated: true) }
        }
        // Under a bar: whether what turns pages gives it an edge.
        for orientation in [UIPageViewController.NavigationOrientation.horizontal, .vertical] {
            let pages = UIPageViewController(transitionStyle: .scroll, navigationOrientation: orientation)
            pages.title = "Pages"
            pages.navigationItem.rightBarButtonItem = UIBarButtonItem(systemItem: .action)
            pages.dataSource = self
            pages.setViewControllers([sheets[1]], direction: .forward, animated: false)
            await show(UINavigationController(rootViewController: pages))
            await snap("pages-bar-" + (orientation == .horizontal ? "horizontal" : "vertical"))
        }
    }

    func pageViewController(_ pages: UIPageViewController, viewControllerBefore controller: UIViewController) -> UIViewController? {
        sheets.firstIndex(of: controller).flatMap { $0 > 0 ? sheets[$0 - 1] : nil }
    }

    func pageViewController(_ pages: UIPageViewController, viewControllerAfter controller: UIViewController) -> UIViewController? {
        sheets.firstIndex(of: controller).flatMap { $0 + 1 < sheets.count ? sheets[$0 + 1] : nil }
    }

    func presentationCount(for pages: UIPageViewController) -> Int { sheets.count }
    func presentationIndex(for pages: UIPageViewController) -> Int { 0 }

    func actionSheet() async {
        let page = await page(.systemGroupedBackground)
        let button = UIButton(configuration: .gray(), primaryAction: UIAction(title: "Show") { _ in })
        button.frame = CGRect(x: 160, y: 700, width: 80, height: 36)
        page.view.addSubview(button)
        func fill(_ alert: UIAlertController) {
            alert.addAction(UIAlertAction(title: "Duplicate", style: .default))
            alert.addAction(UIAlertAction(title: "Delete", style: .destructive))
            alert.addAction(UIAlertAction(title: "Cancel", style: .cancel))
        }
        for anchored in [false, true] {
            let sheet = UIAlertController(title: "Delete Photo?", message: "It will be removed from every device.", preferredStyle: .actionSheet)
            fill(sheet)
            if anchored { sheet.popoverPresentationController?.sourceView = button }
            let name = anchored ? "sheet-anchored" : "sheet"
            await record(name + "-present", 1.2) { page.present(sheet, animated: true) }
            await snap(name)
            await record(name + "-dismiss", 1) { page.dismiss(animated: true) }
        }
        let alert = UIAlertController(title: "Sign In", message: "Enter your account.", preferredStyle: .alert)
        alert.addTextField { $0.placeholder = "Name" }
        alert.addTextField { $0.placeholder = "Password"; $0.isSecureTextEntry = true }
        fill(alert)
        page.present(alert, animated: false)
        await pause(1.2)
        await snap("alert-fields")
    }

    // Action sheets and popovers whose source is glass, which turns into them.
    func glassSources() async {
        let page = Page()
        page.background = .systemGroupedBackground
        page.title = "Sources"
        let item = UIBarButtonItem(systemItem: .action)
        page.navigationItem.rightBarButtonItem = item
        await show(UINavigationController(rootViewController: page))
        func sheet() -> UIAlertController {
            let sheet = UIAlertController(title: "Delete Photo?", message: "It will be removed from every device.", preferredStyle: .actionSheet)
            sheet.addAction(UIAlertAction(title: "Duplicate", style: .default))
            sheet.addAction(UIAlertAction(title: "Delete", style: .destructive))
            sheet.addAction(UIAlertAction(title: "Cancel", style: .cancel))
            return sheet
        }
        func open(_ content: UIViewController, _ name: String, _ source: (UIPopoverPresentationController) -> Void) async {
            content.popoverPresentationController.map(source)
            await record(name + "-present", 1.2) { page.present(content, animated: true) }
            await snap(name)
            await record(name + "-dismiss", 1) { page.dismiss(animated: true) }
        }
        await open(sheet(), "sheet-item") { $0.sourceItem = item }
        for (name, origin) in [("middle", CGPoint(x: 180, y: 420)), ("left", CGPoint(x: 16, y: 300)), ("bottom", CGPoint(x: 300, y: 780))] {
            let button = UIButton(configuration: .glass(), primaryAction: UIAction(image: UIImage(systemName: "trash")) { _ in })
            button.frame = CGRect(origin: origin, size: CGSize(width: 44, height: 44))
            page.view.addSubview(button)
            await open(sheet(), "sheet-glass-" + name) { $0.sourceView = button }
            let content = UIViewController()
            content.preferredContentSize = CGSize(width: 220, height: 160)
            content.modalPresentationStyle = .popover
            await open(content, "popover-glass-" + name) {
                $0.sourceView = button
                $0.delegate = self
            }
            button.removeFromSuperview()
        }
    }

    // Out of the glass of a bar's items: alone, one of a group, and at the bottom.
    func barSources() async {
        let page = Page()
        page.background = .systemGroupedBackground
        page.title = "Sources"
        let alone = UIBarButtonItem(systemItem: .action)
        let group = [UIBarButtonItem(systemItem: .add), UIBarButtonItem(systemItem: .trash)]
        let bottom = [UIBarButtonItem(systemItem: .bookmarks), UIBarButtonItem(systemItem: .flexibleSpace), UIBarButtonItem(systemItem: .compose)]
        page.navigationItem.leftBarButtonItem = alone
        page.navigationItem.rightBarButtonItems = group
        page.toolbarItems = bottom
        let navigation = UINavigationController(rootViewController: page)
        navigation.isToolbarHidden = false
        await show(navigation)
        await snap("bar-sources")
        for (name, item, size) in [
            ("alone", alone, CGSize(width: 220, height: 160)),
            ("group", group[1], CGSize(width: 220, height: 160)),
            ("bottom", bottom[0], CGSize(width: 220, height: 160)),
            ("compose", bottom[2], CGSize(width: 300, height: 400)),
        ] {
            let content = UIViewController()
            content.preferredContentSize = size
            content.modalPresentationStyle = .popover
            content.popoverPresentationController?.sourceItem = item
            content.popoverPresentationController?.delegate = self
            let label = UILabel()
            label.text = "Popover"
            label.sizeToFit()
            label.frame.origin = CGPoint(x: 20, y: 20)
            content.view.addSubview(label)
            await record("popover-bar-\(name)-present", 1.2) { page.present(content, animated: true) }
            await snap("popover-bar-\(name)")
            await record("popover-bar-\(name)-dismiss", 1) { page.dismiss(animated: true) }
        }
    }

    func buttons() async {
        let page = await page()
        let choices = ["Small", "Medium", "Large"].map { UIAction(title: $0, state: $0 == "Medium" ? .on : .off) { _ in } }
        for (index, configuration) in [UIButton.Configuration.plain(), .gray(), .tinted(), .filled(), .glass()].enumerated() {
            let popup = UIButton(configuration: configuration)
            popup.menu = UIMenu(children: choices)
            popup.showsMenuAsPrimaryAction = true
            popup.changesSelectionAsPrimaryAction = true
            page.place(popup, 100 + 60 * CGFloat(index))
            var pull = configuration
            pull.title = "Actions"
            pull.indicator = .popup
            let pulldown = UIButton(configuration: pull)
            pulldown.menu = UIMenu(children: choices)
            pulldown.showsMenuAsPrimaryAction = true
            page.place(pulldown, 100 + 60 * CGFloat(index), x: 180)
        }
        await pause(0.4)
        await snap("button-menus")
        // Wide ones, with an image, a subtitle and in other sizes.
        let wide = await self.page()
        for index in 0..<8 {
            var configuration = UIButton.Configuration.gray()
            configuration.title = "Actions"
            configuration.indicator = .popup
            if index == 1 || index == 3 { configuration.image = UIImage(systemName: "star.fill"); configuration.imagePadding = 6 }
            if index == 2 || index == 3 { configuration.subtitle = "A longer subtitle" }
            if index == 4 { configuration.buttonSize = .mini }
            if index == 5 { configuration.buttonSize = .large }
            let button = UIButton(configuration: configuration)
            button.menu = UIMenu(children: choices)
            button.showsMenuAsPrimaryAction = true
            if index == 6 { button.contentHorizontalAlignment = .leading }
            if index == 7 { button.contentHorizontalAlignment = .fill }
            button.frame = CGRect(x: 16, y: 90 + 80 * CGFloat(index), width: 300, height: 60)
            wide.view.addSubview(button)
        }
        await pause(0.4)
        await snap("button-popups")
    }
}
