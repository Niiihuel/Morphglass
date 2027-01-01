//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

// An application with an icon and a window, that does what Reference asks of it: it is what the Dock shows while it is recorded.

import AppKit

@main final class Tile: NSObject, NSApplicationDelegate {
    var window: NSWindow?

    static func main() {
        let tile = Tile()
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
        case "quit": NSApp.terminate(nil)
        default: break
        }
    }
}
