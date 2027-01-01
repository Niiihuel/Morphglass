//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

// An application with an icon and a window, that does what Reference asks of it: it is what the Dock shows while it is recorded.

import AppKit
import UserNotifications

@main final class Tile: NSObject, NSApplicationDelegate, UNUserNotificationCenterDelegate {
    var window: NSWindow?

    static func main() {
        let tile = Tile()
        freopen("/tmp/tiles.log", "a", stdout)
        setvbuf(stdout, nil, _IOLBF, 0)
        // One that takes its time to open, while the Dock waits for it.
        if Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String == "Gray" { sleep(5) }
        NSApplication.shared.setActivationPolicy(.regular)
        NSApplication.shared.delegate = tile
        withExtendedLifetime(tile) { NSApplication.shared.run() }
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        let name = Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? ""
        DistributedNotificationCenter.default().addObserver(
            self, selector: #selector(asked), name: Notification.Name("me.niihuel.reference-mac." + name), object: nil, suspensionBehavior: .deliverImmediately
        )
    }

    static func picture() -> UNNotificationAttachment? {
        let image = NSImage(size: NSSize(width: 300, height: 200), flipped: false) { rect in
            NSColor.systemOrange.setFill()
            rect.fill()
            return true
        }
        let file = FileManager.default.temporaryDirectory.appendingPathComponent("\(UUID().uuidString).png")
        guard let data = image.tiffRepresentation, let png = NSBitmapImageRep(data: data)?.representation(using: .png, properties: [:]), (try? png.write(to: file)) != nil else { return nil }
        return try? UNNotificationAttachment(identifier: "picture", url: file)
    }

    @objc func asked(_ notification: Notification) {
        let words = (notification.object as? String ?? "").split(separator: " ", maxSplits: 1).map(String.init)
        switch words.first {
        case "badge": NSApp.dockTile.badgeLabel = words.count > 1 ? words[1] : nil
        case "attention": NSApp.requestUserAttention(words.last == "critical" ? .criticalRequest : .informationalRequest)
        case "window":
            let window = NSWindow(contentRect: NSRect(x: 300, y: 330, width: 420, height: 260), styleMask: [.titled, .closable, .miniaturizable], backing: .buffered, defer: false)
            window.isReleasedWhenClosed = false
            window.title = "Window"
            window.backgroundColor = .systemTeal
            window.makeKeyAndOrderFront(nil)
            NSApp.activate(ignoringOtherApps: true)
            self.window = window
        case "minimize": window?.miniaturize(nil)
        case "restore": window?.deminiaturize(nil)
        case "close": window?.close()
        case "allow":
            UNUserNotificationCenter.current().delegate = self
            UNUserNotificationCenter.current().requestAuthorization(options: [.alert, .sound, .badge]) { allowed, error in
                print("allowed \(allowed) \(error.map { "\($0)" } ?? "")")
            }
        // thread | title | subtitle | body, with "picture", "actions" or "late" after them.
        case "notify":
            let parts = (words.last ?? "").components(separatedBy: "|")
            guard parts.count >= 4 else { return }
            let content = UNMutableNotificationContent()
            content.threadIdentifier = parts[0]
            content.title = parts[1]
            content.subtitle = parts[2]
            content.body = parts[3]
            let center = UNUserNotificationCenter.current()
            if parts.contains("actions") {
                let actions = ["Reply", "Archive"].map { UNNotificationAction(identifier: $0, title: $0) }
                center.setNotificationCategories([UNNotificationCategory(identifier: "two", actions: actions, intentIdentifiers: [])])
                content.categoryIdentifier = "two"
            }
            if parts.contains("picture"), let picture = Self.picture() { content.attachments = [picture] }
            center.add(UNNotificationRequest(identifier: UUID().uuidString, content: content, trigger: nil)) { if let error = $0 { print("notify: \(error)") } }
        case "quit": NSApp.terminate(nil)
        default: break
        }
    }

    // Shown while it is the active one too.
    func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification, withCompletionHandler done: @escaping (UNNotificationPresentationOptions) -> Void) {
        done([.banner, .list])
    }
}
