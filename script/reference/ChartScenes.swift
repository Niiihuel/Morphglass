//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// The charts of ChartPages.swift, still, moving and under a finger.

import SwiftUI

extension Driver {
    func charts() async {
        for (name, page) in chartPages {
            await show(UIHostingController(rootView: page))
            await snap("chart-" + name)
        }
    }

    func chartNumbers() async {
        let host = UIHostingController(rootView: AnyView(EmptyView()))
        await show(host)
        save(measureCharts { view in
            host.rootView = view
            host.view.setNeedsLayout()
            host.view.layoutIfNeeded()
        }, "chart-numbers")
    }

    func chartMotion() async {
        let model = ChartModel()
        await show(UIHostingController(rootView: ChangingChart(model: model)))
        await record("chart-change", 1.2) { withAnimation(.linear(duration: 0.8)) { model.amounts = [80, 20, 60, 30, 95, 10] } }
        await record("chart-larger", 1.2) { withAnimation(.linear(duration: 0.8)) { model.amounts = [160, 40, 120, 60, 190, 20] } }
        await record("chart-insert", 1.2) { withAnimation(.linear(duration: 0.8)) { model.amounts += [100, 130] } }
        await record("chart-remove", 1.2) { withAnimation(.linear(duration: 0.8)) { model.amounts = Array(model.amounts.prefix(4)) } }
        await record("chart-default", 1.2) { withAnimation { model.amounts = [30, 90, 50, 70] } }
    }

    func chartSelection() async {
        let model = ChartModel()
        await show(UIHostingController(rootView: SelectingChart(model: model)))
        await snap("chart-selection")
        let charts = window.safeAreaInsets.top + 8
        await record("chart-select-drag", 0.6) {
            model.note("event", "horizontal drag")
            let finger = Finger(CGPoint(x: 80, y: charts + 100))
            await finger.move(to: CGPoint(x: 250, y: charts + 100), 0.8)
            await finger.hold(0.3)
            await ask("shot chart-selected")
            model.note("event", "lift")
            finger.lift()
        }
        model.note("event", "tap")
        await tap(CGPoint(x: 150, y: charts + 100))
        await pause(0.8)
        model.note("event", "hold")
        let finger = Finger(CGPoint(x: 150, y: charts + 100))
        await finger.hold(0.8)
        model.note("event", "vertical after the hold")
        await finger.move(to: CGPoint(x: 220, y: charts + 160), 0.4)
        model.note("event", "lift")
        finger.lift()
        await pause(0.8)
        model.note("event", "drag of a range")
        let first = Finger(CGPoint(x: 100, y: charts + 324))
        await first.hold(0.6)
        await first.move(to: CGPoint(x: 240, y: charts + 324), 0.5)
        await first.hold(0.3)
        await ask("shot chart-range")
        model.note("event", "lift")
        first.lift()
        await pause(0.6)
        model.note("event", "two fingers")
        let left = Finger(CGPoint(x: 100, y: charts + 324)), right = Finger(CGPoint(x: 220, y: charts + 324))
        for step in 0..<40 {
            await left.move(to: CGPoint(x: 100 - Double(step), y: charts + 324), 0.016)
            await right.move(to: CGPoint(x: 220 + Double(step), y: charts + 324), 0.016)
        }
        await ask("shot chart-range-two")
        left.lift()
        right.lift()
        await pause(0.6)
        model.note("event", "tap of a sector")
        await tap(CGPoint(x: 255, y: charts + 520))
        await pause(0.5)
        model.note("event", "drag over sectors")
        let round = Finger(CGPoint(x: 255, y: charts + 520))
        await round.move(to: CGPoint(x: 150, y: charts + 560), 0.6)
        round.lift()
        await pause(0.5)
        save(model.log, "chart-selection-log")
    }

    func chartScrolling() async {
        let model = ChartModel()
        await show(UIHostingController(rootView: ScrollingChart(model: model)))
        await snap("chart-scroll")
        let charts = window.safeAreaInsets.top + 8
        for (index, name) in ["free", "aligned", "days"].enumerated() {
            let y = charts + 80 + 224 * Double(index)
            await record("chart-scroll-" + name, 1.6) {
                let finger = Finger(CGPoint(x: 300, y: y))
                await finger.move(to: CGPoint(x: 180, y: y), 0.2)
                finger.lift()
            }
        }
        await snap("chart-scrolled")
        save(model.log, "chart-scroll-log")
    }
}
