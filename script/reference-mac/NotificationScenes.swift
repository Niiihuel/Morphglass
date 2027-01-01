//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

// Notifications of applications of ours: how they arrive, leave, and are kept in the notification center.

import AppKit
import SwiftUI

extension Recorder {
    private func banners() -> [Shown] {
        widgetElements().filter { $0.line.contains("AXNotificationCenter") || $0.line.contains("alert") || $0.line.contains("banner") || ($0.role == "AXGroup" && $0.frame.width > 300 && $0.frame.width < 400) }
    }

    private func banner(_ words: String) -> Shown? { banners().first { $0.line.contains(words) } }

    private func clickAt(_ place: CGPoint) async { await play([.move(place, 0.2), .wait(0.3), .down, .wait(0.05), .up, .wait(1)], into: folder) }

    // Those of the system, by the round button that they show under the pointer.
    func dismissOthers() async {
        for _ in 0..<8 {
            guard let other = banners().first(where: { $0.role == "AXGroup" && $0.name.contains(",") && !$0.name.contains("Red") && !$0.name.contains("Blue") }) else { return }
            await play([.move(middle(other.frame), 0.2), .wait(0.8)], into: folder)
            guard let close = widgetElements().first(where: { $0.role == "AXButton" && $0.name.contains("Close") }) else { continue }
            await clickAt(middle(close.frame))
            await pause(0.8)
        }
    }

    private func notify(_ application: String, _ words: String) { ask(application, "notify " + words) }

    private func prepareNotifications() async {
        makeTiles()
        await prepareWidgets()
        for service in ["com.apple.usernoted", "com.apple.usernotificationsd"] {
            for words in [["enable", "gui/\(getuid())/\(service)"], ["bootstrap", "gui/\(getuid())", "/System/Library/LaunchAgents/\(service).plist"], ["kickstart", "-p", "gui/\(getuid())/\(service)"]] {
                lines.append("launchctl \(words[0]) \(service): " + run("/bin/launchctl", words))
            }
        }
        lines.append(run("/usr/bin/pgrep", ["-lf", "usernoted|NotificationCenter|usernotificationsd"]))
        for name in ["Red", "Blue"] {
            open(name)
            await pause(2)
            ask(name, "allow")
            await pause(2)
            await snapshot("notifications-allow-\(name)")
            // The question shows its button under the pointer.
            if let question = banner("“\(name)” Notifications") {
                await play([.move(middle(question.frame), 0.2), .wait(1), .still("notifications-allow-\(name)-hover")], into: folder)
                if let options = widgetElements().first(where: { $0.role == "AXMenuButton" && $0.name.contains("Options") }) {
                    await clickAt(middle(options.frame))
                    await play([.still("notifications-allow-\(name)-options")], into: folder)
                    lines += ["== options \(name)"] + widgetElements().filter { $0.frame.width > 0 }.map(\.line)
                    if let allow = widgetElements().first(where: { $0.role == "AXMenuItem" && $0.name.hasPrefix("Allow") && $0.frame.width > 0 }) {
                        await clickAt(middle(allow.frame))
                    } else if let menu = windowFrames(of: "Notification Center", level: 101).first {
                        await clickAt(CGPoint(x: menu.midX, y: menu.minY + 17))
                    }
                }
            }
            await pause(1)
        }
        await dismissOthers()
        await play([.move(desktopPoint, 0.1), .wait(6)], into: folder)
    }

    func notifications() async {
        await prepareNotifications()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + allWindows() + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line) }
        // One comes, waits and leaves.
        await record("notifications-banner", 10) {
            notify("Red", "one|Dinner|Tonight|Shall we meet at eight?")
            await pause(1.5)
            await play([.still("notifications-banner")], into: folder)
            await pause(7)
        }
        notify("Blue", "two|Only a title||")
        await pause(1.5)
        await play([.still("notifications-title")], into: folder)
        note("title")
        await pause(6)
        notify("Blue", "two|A long one|With a subtitle|This text has many more words than what fits in the width of a banner, so that it goes on for two, three and even four or more lines before it ends somewhere, if it ever does.")
        await pause(1.5)
        await play([.still("notifications-long")], into: folder)
        note("long")
        // Under the pointer it stays, and shows what it can do.
        notify("Red", "one|With a picture||And two buttons.|picture|actions")
        await pause(1.5)
        await play([.still("notifications-picture")], into: folder)
        note("picture")
        if let banner = banner("With a picture") {
            await record("notifications-hover", 8) {
                await play([.move(middle(banner.frame), 0.3), .wait(1), .still("notifications-hover"), .wait(5)], into: folder)
            }
            note("hover")
            await record("notifications-throw", 5) {
                await play([.move(middle(banner.frame), 0.1), .down, .wait(0.1), .move(CGPoint(x: banner.frame.midX + 200, y: banner.frame.midY), 0.25), .up, .wait(2)], into: folder)
            }
        }
        await play([.move(desktopPoint, 0.1), .wait(6)], into: folder)
        // Two at once.
        await record("notifications-two", 9) {
            notify("Red", "one|First||The one before.")
            await pause(1)
            notify("Blue", "two|Second||The one after.")
            await pause(1.5)
            await play([.still("notifications-two")], into: folder)
            await pause(5)
        }
        for index in 1...2 { notify("Red", "one|Again||The number \(index)."); await pause(0.6) }
        await pause(7)
        // In the center, where those of an application are one over the other.
        await pressClock()
        await play([.move(desktopPoint, 0.1), .wait(0.5), .still("notifications-center")], into: folder)
        note("center")
        let first = { self.banner("stacked") }
        if let stack = first() {
            await play([.move(middle(stack.frame), 0.2), .wait(1), .still("notifications-center-hover")], into: folder)
            note("center hover")
            await record("notifications-expand", 6) {
                await play([.down, .wait(0.05), .up, .wait(2), .still("notifications-expanded"), .wait(1)], into: folder)
            }
            note("expanded")
            let buttons = widgetElements().filter { $0.role == "AXButton" && $0.frame.minX > 600 }
            all += ["buttons"] + buttons.map(\.line)
            if let less = buttons.first(where: { $0.name.contains("Show Less") }) {
                await record("notifications-less", 5) {
                    await play([.move(middle(less.frame), 0.2), .wait(0.4), .still("notifications-less-hover"), .down, .wait(0.05), .up, .wait(2)], into: folder)
                }
            }
            note("less")
            await play([.move(desktopPoint, 0.1), .wait(0.5), .still("notifications-less")], into: folder)
            if let one = banner("Blue,") {
                await play([.move(middle(one.frame), 0.2), .wait(0.8), .secondary, .wait(1), .still("notifications-menu")], into: folder)
                press(key: 53)
                await pause(0.5)
                // The round button at its corner.
                await record("notifications-clear", 6) {
                    await play([.move(CGPoint(x: one.frame.minX + 2, y: one.frame.minY + 2), 0.3), .wait(0.8), .still("notifications-clear-hover"), .down, .wait(0.05), .up, .wait(1.5), .still("notifications-cleared")], into: folder)
                }
                note("cleared")
            }
        } else {
            all.append("no stack")
        }
        await play([.move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        for name in ["Red", "Blue"] { ask(name, "quit") }
        lines = all + ["== tiles", (try? String(contentsOfFile: "/tmp/tiles.log", encoding: .utf8)) ?? ""]
        save("notifications")
    }

    // How banners come, how long they stay and how far they are thrown. Nothing comes while the screen is filmed,
    // so these are pictures one after the other, with a bar that is as long as half the milliseconds that passed.
    func bannerTimes() async {
        await prepareNotifications()
        var all = lines
        let bar = NSWindow(contentRect: NSRect(x: 0, y: 120, width: 0, height: 12), styleMask: .borderless, backing: .buffered, defer: false)
        bar.isReleasedWhenClosed = false
        bar.level = .floating
        bar.backgroundColor = .green
        bar.orderFrontRegardless()
        var start = 0.0
        func since() -> Double { ProcessInfo.processInfo.systemUptime - start }
        let timer = Timer(timeInterval: 1.0 / 120, repeats: true) { _ in
            MainActor.assumeIsolated { bar.setFrame(NSRect(x: 0, y: 120, width: min(1000, since() * 500), height: 12), display: true) }
        }
        RunLoop.main.add(timer, forMode: .common)
        func shows(_ words: String) -> Bool { widgetElements().contains { $0.role == "AXGroup" && $0.name.contains(words) } }
        // Until it is there, or is there no more.
        func wait(_ words: String, _ there: Bool, _ most: Double) async -> Double {
            let first = since()
            while since() < first + most && shows(words) != there { await pause(0.03) }
            return since()
        }
        for turn in 0..<4 {
            start = ProcessInfo.processInfo.systemUptime
            notify("Red", "one|Turn \(turn)||It comes.")
            await pause(0.1 + Double(turn) * 0.03)
            for index in 0..<14 {
                _ = capture([folder.appendingPathComponent("bannertimes-\(turn)-\(index).png").path])
                await pause(0.12)
            }
            let came = since()
            all.append("turn \(turn): there \(shows("Turn \(turn)")) at \(came), gone at \(await wait("Turn \(turn)", false, 12))")
            await pause(1)
        }
        for turn in 0..<2 {
            start = ProcessInfo.processInfo.systemUptime
            notify("Red", "one|Stay \(turn)||It waits.")
            let came = await wait("Stay \(turn)", true, 4)
            let gone = await wait("Stay \(turn)", false, 12)
            all.append("stay \(turn): came \(came), gone \(gone)")
            await pause(1)
        }
        // The pointer over it, and away.
        start = ProcessInfo.processInfo.systemUptime
        notify("Red", "one|Over||It waits.")
        _ = await wait("Over", true, 4)
        await pause(1)
        if let banner = banner("Over") {
            await play([.move(middle(banner.frame), 0.2), .wait(7)], into: folder)
            all.append("over: there \(shows("Over")) at \(since())")
            await play([.move(desktopPoint, 0.1)], into: folder)
            let away = since()
            all.append("over: away at \(away), gone at \(await wait("Over", false, 12))")
        }
        for (way, time) in [(40.0, 0.5), (80, 0.5), (115, 0.5), (150, 0.5), (190, 0.5), (240, 0.5), (40, 0.05), (80, 0.05)] {
            let words = "Way \(Int(way)) \(Int(time * 100))"
            notify("Red", "one|\(words)||It is thrown.")
            _ = await wait(words, true, 4)
            await pause(0.8)
            guard let banner = banner(words) else { all.append("\(words): none"); continue }
            let from = middle(banner.frame)
            // Without a stop before it is let go if it is fast.
            let stop: [Step] = time < 0.1 ? [] : [.wait(0.4)]
            await play([.move(from, 0.2), .down, .wait(0.1), .move(CGPoint(x: from.x + way, y: from.y), time)] + stop + [.up, .wait(0.7)], into: folder)
            all.append("\(words): there \(shows(words))")
            await play([.move(desktopPoint, 0.1)], into: folder)
            _ = await wait(words, false, 9)
        }
        timer.invalidate()
        bar.close()
        // A group that is spread as the first of all, and what its buttons become under the pointer.
        await dismissOthers()
        await pressClock()
        await play([.move(desktopPoint, 0.1), .wait(0.5), .still("bannertimes-center")], into: folder)
        func note(_ name: String) { all += ["== \(name)"] + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line) }
        note("center")
        if let stack = banner("stacked") {
            await play([.move(middle(stack.frame), 0.2), .wait(0.5), .down, .wait(0.05), .up, .wait(1.5), .still("bannertimes-spread")], into: folder)
            note("spread")
            if let card = banner("Red,") {
                await play([.move(middle(card.frame), 0.2), .wait(0.8), .move(CGPoint(x: card.frame.minX + 4, y: card.frame.minY + 6), 0.2), .wait(1), .still("bannertimes-one")], into: folder)
            }
            if let clear = widgetElements().first(where: { $0.role == "AXButton" && $0.name.hasPrefix("Clear") && $0.frame.minX > 900 }) {
                await play([.move(middle(clear.frame), 0.2), .wait(1), .still("bannertimes-clear")], into: folder)
                note("clear")
            }
        }
        await play([.move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        for name in ["Red", "Blue"] { ask(name, "quit") }
        lines = all + ["== tiles", (try? String(contentsOfFile: "/tmp/tiles.log", encoding: .utf8)) ?? ""]
        save("bannertimes")
    }

    // How long a banner stays once the pointer leaves it, and what the buttons of a heading do under the pointer.
    func bannerLeave() async {
        await prepareNotifications()
        var all = lines
        func now() -> Double { ProcessInfo.processInfo.systemUptime }
        func shows(_ words: String) -> Bool { widgetElements().contains { $0.role == "AXGroup" && $0.name.contains(words) } }
        func wait(_ words: String, _ there: Bool, _ most: Double) async {
            let first = now()
            while now() < first + most && shows(words) != there { await pause(0.03) }
        }
        for turn in 0..<2 {
            for stay in [1.0, 3.0, 4.5, 7.0] {
                let words = "Leave \(turn) \(Int(stay * 10))"
                notify("Red", "one|\(words)||It waits.")
                await wait(words, true, 4)
                let came = now()
                await pause(0.4)
                guard let banner = banner(words) else { all.append("\(words): none"); continue }
                await play([.move(CGPoint(x: banner.frame.midX + 20, y: banner.frame.midY), 0.1)], into: folder)
                while now() < came + stay { await pause(0.02) }
                let there = shows(words)
                await play([.move(desktopPoint, 0.05)], into: folder)
                let away = now()
                await wait(words, false, 12)
                all.append(String(format: "%@: over until %.2f, there %@, gone %.2f after", words, away - came, there ? "yes" : "no", now() - away))
                await pause(1)
            }
        }
        await dismissOthers()
        await pressClock()
        await play([.move(desktopPoint, 0.1), .wait(0.5), .still("bannerleave-center")], into: folder)
        func headings() -> [Shown] { widgetElements().filter { $0.role == "AXHeading" && $0.frame.minX > 600 } }
        func hover(_ name: String, _ place: CGPoint) async {
            await record("bannerleave-\(name)", 4) {
                await play([.move(CGPoint(x: place.x - 20, y: place.y - 40), 0.1), .wait(0.5), .move(place, 0.1), .wait(1.1), .still("bannerleave-\(name)"), .move(desktopPoint, 0.1), .wait(0.9)], into: folder)
            }
        }
        if let seen = headings().first(where: { $0.name.contains("Notification") }) { await hover("seen", CGPoint(x: 998, y: seen.frame.midY)) }
        if let stack = banner("stacked") {
            await play([.move(middle(stack.frame), 0.2), .wait(0.5), .down, .wait(0.05), .up, .wait(1.5)], into: folder)
            if let heading = headings().first {
                await hover("group", CGPoint(x: 998, y: heading.frame.midY))
                await hover("less", CGPoint(x: 940, y: heading.frame.midY))
                all += ["== group"] + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line)
            }
        }
        await play([.move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        for name in ["Red", "Blue"] { ask(name, "quit") }
        lines = all + ["== tiles", (try? String(contentsOfFile: "/tmp/tiles.log", encoding: .utf8)) ?? ""]
        save("bannerleave")
    }

    // What is beside "Edit Widgets" when there are notifications and no widgets.
    func clearMenu() async {
        await prepareNotifications()
        var all = lines
        for name in ["Red", "Blue"] { notify(name, "one|Dinner||It waits."); await pause(1) }
        await pause(6)
        await pressClock()
        func button() -> Shown? { widgetElements().first { $0.role == "AXMenuButton" && $0.line.contains("Clear Notifications") } }
        func note(_ name: String) { all += ["== \(name)"] + widgetElements().filter { !$0.role.hasPrefix("AXMenuBar") }.map(\.line) + allWindows() }
        note("center")
        if let found = button() {
            let place = middle(found.frame)
            await record("clearmenu-hover", 3) {
                await play([.move(desktopPoint, 0.1), .wait(0.5), .still("clearmenu-before"), .move(place, 0.2), .wait(1), .still("clearmenu-over"), .move(desktopPoint, 0.1), .wait(0.6)], into: folder)
            }
            await record("clearmenu-open", 4) {
                await play([.move(place, 0.2), .wait(0.4), .down, .wait(0.05), .up, .wait(1.2), .still("clearmenu-menu")], into: folder)
                note("menu")
            }
            await play([.move(CGPoint(x: place.x, y: place.y + 30), 0.2), .wait(0.5), .still("clearmenu-item"), .down, .wait(0.05), .up, .wait(1.5), .still("clearmenu-after")], into: folder)
            note("after")
        }
        press(key: 53, [])
        for name in ["Red", "Blue"] { ask(name, "quit") }
        lines = all
        save("clearmenu")
    }

    // One of them over what is behind it, and several that fill the center.
    func notificationsGlass() async {
        await prepareNotifications()
        var all = lines
        func note(_ name: String) { all += ["== \(name)"] + widgetElements().filter { !$0.role.hasPrefix("AXMenu") }.map(\.line) }
        let wallpapers: [(String, AnyView)] = [
            ("black", AnyView(Color.black)), ("white", AnyView(Color.white)), ("blue", AnyView(Color(.sRGB, red: 0.1, green: 0.3, blue: 0.9))),
            ("stripes", AnyView(Stripes())), ("gray", AnyView(Color(.sRGB, white: 0.5))),
        ]
        for (name, wallpaper) in wallpapers {
            setWallpaper(name, wallpaper)
            await pause(1)
            notify("Red", "one|Dinner|Tonight|Shall we meet at eight? \(name)")
            await pause(1.5)
            await play([.still("notificationsglass-\(name)")], into: folder)
            await pause(5)
        }
        for index in 0..<5 {
            notify("Blue", "thread\(index)|Message \(index)||With a few words.")
            await pause(0.5)
        }
        await pause(6)
        for (name, wallpaper) in wallpapers {
            setWallpaper(name, wallpaper)
            await pause(1)
            if name == "black" { await pressClock(); await play([.move(desktopPoint, 0.1), .wait(0.5)], into: folder) }
            await play([.still("notificationsglass-center-\(name)")], into: folder)
        }
        note("center")
        let stacks = banners().filter { $0.name.contains("Blue,") }
        if let stack = stacks.last {
            await play([.move(middle(stack.frame), 0.2), .down, .wait(0.05), .up, .wait(2), .still("notificationsglass-expanded")], into: folder)
            note("expanded")
            await record("notificationsglass-scroll", 7) {
                await play([.scroll(300, 0.3), .wait(1), .still("notificationsglass-scrolled"), .scroll(900, 0.4), .wait(1), .still("notificationsglass-end"), .scroll(-2000, 0.4), .wait(1)], into: folder)
            }
            note("scrolled")
        }
        await play([.move(clock, 0.2), .down, .wait(0.1), .up, .wait(1)], into: folder)
        for name in ["Red", "Blue"] { ask(name, "quit") }
        lines = all + ["== tiles", (try? String(contentsOfFile: "/tmp/tiles.log", encoding: .utf8)) ?? ""]
        save("notificationsglass")
    }
}
