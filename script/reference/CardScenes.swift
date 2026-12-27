//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// The card that the system shows over everything when a device is near, and the settings of its motion. No
// application can show it and the simulator finds no devices, so this presents the system's own controller. Only
// what it measures is of use: nothing of it belongs in this kit.

import MachO
import UIKit

private let frameworks = [
    "ProxCardKit", "SharingUI", "PlatterKit", "UserNotificationsUIKit", "CoverSheet", "MediaControls", "MediaRemoteUI",
    "SpringBoardFoundation", "BatteryCenterUI",
]

// Those of a framework that is loaded.
private func classes(of framework: String) -> [AnyClass] {
    dlopen("/System/Library/PrivateFrameworks/\(framework).framework/\(framework)", RTLD_NOW)
    for index in 0..<_dyld_image_count() {
        guard let path = _dyld_get_image_name(index), String(cString: path).hasSuffix("/\(framework).framework/\(framework)") else { continue }
        var count: UInt32 = 0
        guard let names = objc_copyClassNamesForImage(path, &count) else { return [] }
        defer { free(names) }
        return (0..<Int(count)).compactMap { objc_getClass(names[$0]) as? AnyClass }
    }
    return []
}

private func inherits(_ type: AnyClass, _ base: AnyClass) -> Bool {
    var parent = class_getSuperclass(type)
    while let current = parent, current != base { parent = class_getSuperclass(current) }
    return parent != nil
}

private func methods(of type: AnyClass?) -> [String] {
    var count: UInt32 = 0
    guard let list = class_copyMethodList(type, &count) else { return [] }
    defer { free(list) }
    return (0..<Int(count)).map { NSStringFromSelector(method_getName(list[$0])) }.sorted()
}

// Every value of the system's settings, which hold others: a spring is one with its response and damping.
private func settingValues(_ object: NSObject, _ depth: Int = 0) -> [String: Any] {
    guard let base = NSClassFromString("PTSettings"), depth < 5 else { return [:] }
    var result: [String: Any] = [:]
    var type: AnyClass? = Swift.type(of: object)
    while let current = type, current != base, current != NSObject.self {
        var count: UInt32 = 0
        let list = class_copyPropertyList(current, &count)
        for index in 0..<Int(count) {
            guard let property = list?[index], let attributes = property_getAttributes(property) else { continue }
            let name = String(cString: property_getName(property))
            let kind = String(cString: attributes).dropFirst().first ?? " "
            guard "@dfBcqiQI".contains(kind), object.responds(to: NSSelectorFromString(name)) else { continue }
            let value = object.value(forKey: name)
            if let inner = value as? NSObject, inner.isKind(of: base) {
                result[name] = settingValues(inner, depth + 1)
            } else if let number = value as? NSNumber {
                result[name] = number.doubleValue.isFinite ? number : "\(number)"
            } else if let value {
                result[name] = String("\(value)".prefix(200))
            }
        }
        free(list)
        type = class_getSuperclass(current)
    }
    return result
}

extension Driver {
    func cardClasses() async {
        for framework in frameworks {
            let found = classes(of: framework)
            var described: [String: Any] = [:]
            for type in found {
                let parent = class_getSuperclass(type).map { NSStringFromClass($0) } ?? ""
                described[NSStringFromClass(type)] = framework == "ProxCardKit" ? ["parent": parent, "methods": methods(of: type)] : parent
            }
            save(described, "classes-" + framework)
        }
        save(methods(of: UIViewController.self).filter { $0.lowercased().contains("prox") }, "classes-UIViewController")
    }

    func cardSettings() async {
        for framework in frameworks {
            var described: [String: Any] = [:]
            for type in classes(of: framework) {
                guard let base = NSClassFromString("PTSettings"), inherits(type, base),
                    let made = (type as AnyObject).perform(NSSelectorFromString("alloc"))?.takeUnretainedValue(),
                    let settings = made.perform(NSSelectorFromString("initWithDefaultValues"))?.takeUnretainedValue() as? NSObject
                else { continue }
                // The one that crashes is named by the last of the log.
                print(NSStringFromClass(type))
                described[NSStringFromClass(type)] = settingValues(settings)
                save(described, "settings-" + framework)
            }
        }
    }

    func deviceCard() async {
        _ = classes(of: "ProxCardKit")
        let present = NSSelectorFromString("presentProxCardFlowWithDelegate:initialViewController:")
        guard let type = NSClassFromString("PRXCardContentViewController") as? UIViewController.Type else { return }
        let page = await page(.systemGroupedBackground)
        guard page.responds(to: present) else { return }
        let card = type.init()
        card.title = "AirPods"
        await record("card-present", 2) { page.perform(present, with: page, with: card) }
        await snap("card")
        await record("card-dismiss", 1.5) { page.dismiss(animated: true) }
    }
}
