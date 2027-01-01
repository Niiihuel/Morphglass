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
    private func dismissOthers() async {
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
