//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// What every recorder of the simulator shares: how a view is described, how its motion is recorded, and the
// application, which runs the scenes of the `Driver` that is built with it.

import UIKit

// MARK: - Description

func number(_ value: CGFloat) -> Double {
    // The largest number, which UIKit uses for no limit, overflows; JSON has no infinity.
    let rounded = (Double(value) * 1000).rounded() / 1000
    return rounded.isFinite ? rounded : -1
}

func numbers(_ rect: CGRect) -> [Double] {
    [number(rect.minX), number(rect.minY), number(rect.width), number(rect.height)]
}

func hex(_ color: UIColor?, _ traits: UITraitCollection) -> String? {
    guard let color else { return nil }
    var (r, g, b, a): (CGFloat, CGFloat, CGFloat, CGFloat) = (0, 0, 0, 0)
    guard color.resolvedColor(with: traits).getRed(&r, green: &g, blue: &b, alpha: &a) else { return "\(color)" }
    let bytes = [r, g, b, a].map { Int((min(max($0, 0), 1) * 255).rounded()) }
    return String(format: "#%02X%02X%02X%02X", bytes[0], bytes[1], bytes[2], bytes[3])
}

func describe(_ font: UIFont?) -> [String: Any]? {
    guard let font else { return nil }
    let traits = font.fontDescriptor.object(forKey: .traits) as? [UIFontDescriptor.TraitKey: Any]
    return [
        "name": font.fontName, "size": number(font.pointSize), "line": number(font.lineHeight),
        "weight": number((traits?[.weight] as? CGFloat) ?? 0),
    ]
}

func describe(_ layer: CALayer, into result: inout [String: Any], _ traits: UITraitCollection) {
    if layer.cornerRadius != 0 { result["radius"] = number(layer.cornerRadius) }
    if layer.cornerRadius != 0 { result["curve"] = layer.cornerCurve.rawValue }
    if layer.borderWidth != 0 { result["border"] = number(layer.borderWidth) }
    if layer.shadowOpacity != 0 {
        result["shadow"] = [
            number(CGFloat(layer.shadowOpacity)), number(layer.shadowRadius),
            number(layer.shadowOffset.width), number(layer.shadowOffset.height),
        ]
    }
    if let filters = layer.filters, !filters.isEmpty { result["filters"] = filters.map { "\($0)" } }
    if let shape = layer as? CAShapeLayer, let path = shape.path {
        var parts: [String] = []
        path.applyWithBlock { element in
            let kind = element.pointee.type
            let count = [CGPathElementType.moveToPoint: 1, .addLineToPoint: 1, .addQuadCurveToPoint: 2, .addCurveToPoint: 3][kind] ?? 0
            parts.append("\(kind.rawValue) " + (0..<count).map { "\(number(element.pointee.points[$0].x)) \(number(element.pointee.points[$0].y))" }.joined(separator: " "))
        }
        result["path"] = parts.prefix(400).joined(separator: "|")
        result["fill"] = shape.fillColor.flatMap { hex(UIColor(cgColor: $0), traits) }
        result["stroke"] = shape.strokeColor.flatMap { hex(UIColor(cgColor: $0), traits) }
        result["line"] = [number(shape.lineWidth), number(shape.miterLimit)]
        result["ends"] = [shape.lineCap.rawValue, shape.lineJoin.rawValue]
    }
    if !CATransform3DIsIdentity(layer.transform) {
        let t = layer.transform
        result["transform"] = [number(t.m11), number(t.m12), number(t.m21), number(t.m22), number(t.m41), number(t.m42)]
    }
}

@MainActor func describe(_ view: UIView, in window: UIWindow) -> [String: Any] {
    let traits = view.traitCollection
    var result: [String: Any] = [
        "class": NSStringFromClass(type(of: view)), "frame": numbers(view.convert(view.bounds, to: window)),
    ]
    if view.isHidden { result["hidden"] = true }
    if view.alpha != 1 { result["alpha"] = number(view.alpha) }
    if view.clipsToBounds { result["clips"] = true }
    if let color = hex(view.backgroundColor, traits), !color.hasSuffix("00") { result["background"] = color }
    describe(view.layer, into: &result, traits)
    if let label = view as? UILabel {
        result["text"] = label.text ?? ""
        result["font"] = describe(label.font)
        result["color"] = hex(label.textColor, traits)
    }
    if let field = view as? UITextField {
        result["text"] = field.text ?? ""
        result["font"] = describe(field.font)
        result["color"] = hex(field.textColor, traits)
    }
    if let text = view as? UITextView {
        result["font"] = describe(text.font)
        result["color"] = hex(text.textColor, traits)
        let inset = text.textContainerInset
        result["inset"] = [number(inset.top), number(inset.left), number(inset.bottom), number(inset.right)]
        result["padding"] = number(text.textContainer.lineFragmentPadding)
    }
    if let image = view as? UIImageView, let picture = image.image {
        result["image"] = [number(picture.size.width), number(picture.size.height)]
        result["symbol"] = picture.isSymbolImage ? "\(picture)" : nil
        result["tint"] = hex(image.tintColor, traits)
    }
    if let effect = view as? UIVisualEffectView { result["effect"] = effect.effect.map { "\($0)" } ?? "none" }
    if let scroll = view as? UIScrollView {
        result["offset"] = [number(scroll.contentOffset.x), number(scroll.contentOffset.y)]
        result["content"] = [number(scroll.contentSize.width), number(scroll.contentSize.height)]
        let inset = scroll.adjustedContentInset
        result["adjusted"] = [number(inset.top), number(inset.left), number(inset.bottom), number(inset.right)]
    }
    let bare = (view.layer.sublayers ?? []).filter { !($0.delegate is UIView) }
    if !bare.isEmpty {
        result["layers"] = bare.map { layer -> [String: Any] in
            var entry: [String: Any] = [
                "class": NSStringFromClass(type(of: layer)), "frame": numbers(view.layer.convert(layer.frame, to: window.layer)),
            ]
            if let color = layer.backgroundColor { entry["background"] = hex(UIColor(cgColor: color), traits) }
            if layer.opacity != 1 { entry["alpha"] = number(CGFloat(layer.opacity)) }
            describe(layer, into: &entry, traits)
            return entry
        }
    }
    if !view.subviews.isEmpty { result["children"] = view.subviews.map { describe($0, in: window) } }
    return result
}

func describe(_ animation: CAAnimation) -> [String: Any] {
    var result: [String: Any] = [
        "class": NSStringFromClass(type(of: animation)), "duration": number(animation.duration),
        "delay": number(animation.beginTime), "additive": (animation as? CAPropertyAnimation)?.isAdditive ?? false,
    ]
    if let property = animation as? CAPropertyAnimation { result["path"] = property.keyPath }
    if let basic = animation as? CABasicAnimation {
        result["from"] = basic.fromValue.map { "\($0)" }
        result["to"] = basic.toValue.map { "\($0)" }
    }
    if let spring = animation as? CASpringAnimation {
        result["spring"] = [number(spring.mass), number(spring.stiffness), number(spring.damping), number(spring.initialVelocity)]
    }
    if let frames = animation as? CAKeyframeAnimation {
        result["values"] = frames.values?.map { "\($0)" }
        result["times"] = frames.keyTimes
    }
    if let group = animation as? CAAnimationGroup { result["group"] = group.animations?.map { describe($0) } }
    if let timing = animation.timingFunction {
        var points: [Double] = []
        for index in 1...2 {
            var point: [Float] = [0, 0]
            timing.getControlPoint(at: index, values: &point)
            points += point.map { number(CGFloat($0)) }
        }
        result["curve"] = points
    }
    return result
}

// MARK: - Recording

let output = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]

func save(_ object: Any, _ name: String) {
    let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys])
    try? data?.write(to: output.appendingPathComponent(name + ".json"))
}

@MainActor func pause(_ seconds: Double) async {
    try? await Task.sleep(nanoseconds: UInt64(seconds * 1e9))
}

@MainActor func windows() -> [UIWindow] {
    UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.flatMap(\.windows)
}

// run.sh carries out `request` and answers with a file.
@MainActor func ask(_ request: String) async {
    let answer = output.appendingPathComponent("done-" + request.replacingOccurrences(of: " ", with: "-"))
    try? request.write(to: output.appendingPathComponent("ask"), atomically: true, encoding: .utf8)
    for _ in 0..<200 where !FileManager.default.fileExists(atPath: answer.path) { await pause(0.05) }
}

@MainActor func snap(_ name: String) async {
    save(windows().map { describe($0, in: $0) }, name)
    await ask("shot " + name)
}

// Samples what every layer presents in each frame, keeping only changes, and the animations it finds.
@MainActor final class Recorder: NSObject {
    private var names: [ObjectIdentifier: String] = [:]
    private var last: [ObjectIdentifier: [Double]] = [:]
    private var kept: [CALayer] = []
    private var frames: [[String: Any]] = []
    private var animations: [String: Any] = [:]
    private var start: CFTimeInterval = 0
    private var link: CADisplayLink?

    func begin() {
        sample(0)
        start = CACurrentMediaTime()
        link = CADisplayLink(target: self, selector: #selector(tick))
        link?.add(to: .main, forMode: .common)
    }

    func end() -> [String: Any] {
        link?.invalidate()
        return ["frames": frames, "animations": animations]
    }

    @objc private func tick(_ link: CADisplayLink) {
        sample(link.timestamp - start)
    }

    private func sample(_ time: Double) {
        var changes: [String: Any] = [:]
        for window in windows() { visit(window.layer, &changes) }
        if !changes.isEmpty { frames.append(["time": number(time), "layers": changes]) }
    }

    private func visit(_ layer: CALayer, _ changes: inout [String: Any]) {
        let id = ObjectIdentifier(layer)
        if names[id] == nil {
            let owner = (layer.delegate as? UIView).map { NSStringFromClass(type(of: $0)) } ?? NSStringFromClass(type(of: layer))
            names[id] = "\(owner)#\(names.count)"
            kept.append(layer)
        }
        let name = names[id]!
        let shown = layer.presentation() ?? layer
        let t = shown.transform
        let state = [
            shown.position.x, shown.position.y, shown.bounds.width, shown.bounds.height, shown.bounds.minY,
            CGFloat(shown.opacity), t.m11, t.m12, t.m22, t.m41, t.m42, shown.cornerRadius,
            CGFloat(shown.shadowOpacity), shown.shadowRadius, shown.shadowOffset.height, t.m13, t.m23, t.m14, t.m24, t.m34,
        ].map(number)
        if last[id] != state {
            last[id] = state
            changes[name] = state
        }
        for key in layer.animationKeys() ?? [] {
            if animations[name + " " + key] == nil, let animation = layer.animation(forKey: key) {
                animations[name + " " + key] = describe(animation)
            }
        }
        for sublayer in layer.sublayers ?? [] { visit(sublayer, &changes) }
    }
}

@MainActor func record(_ name: String, _ seconds: Double, _ action: @MainActor () async -> Void) async {
    await ask("start " + name)
    let recorder = Recorder()
    recorder.begin()
    await action()
    await pause(seconds)
    save(recorder.end(), name + "-motion")
    await ask("stop " + name)
}

// MARK: - Helpers

@MainActor func all<T: UIView>(_ type: T.Type, in view: UIView) -> [T] {
    ((view as? T).map { [$0] } ?? []) + view.subviews.flatMap { all(type, in: $0) }
}

@MainActor func named(_ part: String) -> [UIView] {
    func visit(_ view: UIView) -> [UIView] {
        (NSStringFromClass(type(of: view)).contains(part) ? [view] : []) + view.subviews.flatMap(visit)
    }
    return windows().flatMap(visit)
}

@MainActor func press(_ part: String, _ index: Int = 0) {
    let found = named(part)
    guard found.indices.contains(index) else { return }
    if let control = found[index] as? UIControl { control.sendActions(for: [.touchDown, .touchUpInside, .primaryActionTriggered]) }
    _ = found[index].accessibilityActivate()
}

let date = DateComponents(calendar: Calendar(identifier: .gregorian), year: 2026, month: 12, day: 25, hour: 9, minute: 41).date!

// MARK: - Application

@main final class Application: UIResponder, UIApplicationDelegate {
    func application(_ application: UIApplication, configurationForConnecting session: UISceneSession, options: UIScene.ConnectionOptions) -> UISceneConfiguration {
        let configuration = UISceneConfiguration(name: nil, sessionRole: session.role)
        configuration.delegateClass = SceneDelegate.self
        return configuration
    }
}

final class SceneDelegate: UIResponder, UIWindowSceneDelegate {
    var window: UIWindow?
    private var driver: Driver?

    func scene(_ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions) {
        guard let scene = scene as? UIWindowScene else { return }
        let settings = UserDefaults.standard.string(forKey: "settings") ?? ""
        settings.split(separator: ",").forEach { SyntheticSetting.enable(String($0)) }
        let window = UIWindow(windowScene: scene)
        // For a system without a command for it.
        if UIDevice.current.userInterfaceIdiom == .tv {
            window.overrideUserInterfaceStyle = UserDefaults.standard.string(forKey: "style") == "dark" ? .dark : .light
        }
        window.rootViewController = UIViewController()
        window.makeKeyAndVisible()
        self.window = window
        let driver = Driver(window)
        self.driver = driver
        let wanted = UserDefaults.standard.string(forKey: "scenes") ?? ""
        Task { @MainActor in
            await pause(1)
            if !settings.isEmpty {
                print("motion \(UIAccessibility.isReduceMotionEnabled), fades \(UIAccessibility.prefersCrossFadeTransitions),",
                      "transparency \(UIAccessibility.isReduceTransparencyEnabled), contrast \(UIAccessibility.isDarkerSystemColorsEnabled)")
            }
            await driver.run(Set(wanted.split(separator: ",").map(String.init)))
            await ask("finish")
        }
    }
}
