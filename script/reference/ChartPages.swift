//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Charts of Apple's framework, for the recorders of the simulator and of the Mac.

import Charts
import SwiftUI

struct Sale: Identifiable {
    let id: Int
    let kind: String
    let month: Int
    let amount: Double

    var date: Date { day(2026, month, 1) }
    var name: String { ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"][month - 1] }
}

func day(_ year: Int, _ month: Int, _ day: Int, _ hour: Int = 0, _ minute: Int = 0) -> Date {
    DateComponents(calendar: Calendar(identifier: .gregorian), year: year, month: month, day: day, hour: hour, minute: minute).date!
}

let amounts: [Double] = [34, 52, 41, 78, 66, 93, 87, 71, 58, 62, 45, 80]
let kinds = ["Cakes", "Cookies", "Pies"]

func sales(_ series: Int, _ months: Int, from first: Int = 1) -> [Sale] {
    var result: [Sale] = []
    for kind in 0..<series {
        let name: String = kind > 2 ? "\(kinds[kind % 3]) \(kind)" : kinds[kind]
        for index in 0..<months {
            let place: Int = index * (kind + 1) + kind * 4
            result.append(Sale(id: kind * 100 + index, kind: name, month: first + index, amount: amounts[place % 12]))
        }
    }
    return result
}

private struct Column<Content: View>: View {
    var height: CGFloat = 200
    @ViewBuilder let content: Content
    var body: some View {
        VStack(spacing: 24) { Group { content }.frame(width: 361, height: height) }
            .padding(.top, 8).frame(maxHeight: .infinity, alignment: .top)
    }
}

// MARK: - Marks

private struct BarsPage: View {
    var body: some View {
        Column {
            Chart(sales(1, 6)) { BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)) }
            Chart(sales(1, 6)) { BarMark(x: .value("Month", $0.date, unit: .month), y: .value("Amount", $0.amount)) }
            Chart(sales(1, 6)) { BarMark(x: .value("Amount", $0.amount), y: .value("Month", $0.name)) }
        }
    }
}

private struct StacksPage: View {
    var body: some View {
        Column {
            Chart(sales(3, 5)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
            }
            Chart(sales(3, 5)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount))
                    .foregroundStyle(by: .value("Kind", $0.kind)).position(by: .value("Kind", $0.kind))
            }
            Chart(sales(3, 5)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount), stacking: .normalized)
                    .foregroundStyle(by: .value("Kind", $0.kind))
            }
        }
    }
}

private struct BarShapesPage: View {
    var body: some View {
        Column(height: 150) {
            Chart(sales(1, 6)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount), width: .fixed(12)).cornerRadius(6)
            }
            Chart(sales(1, 6)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount), width: .ratio(0.3)).cornerRadius(0)
            }
            Chart(sales(1, 6)) {
                BarMark(x: .value("Month", $0.name), yStart: .value("Low", $0.amount / 2), yEnd: .value("High", $0.amount), width: .inset(6))
                    .clipShape(Capsule())
            }
            Chart(sales(1, 6)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.month % 3 == 0 ? -$0.amount : $0.amount))
            }
        }
    }
}

private struct LinesPage: View {
    var body: some View {
        Column {
            Chart(sales(1, 8)) { LineMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)) }
            Chart(sales(3, 6)) {
                LineMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
                    .symbol(by: .value("Kind", $0.kind))
            }
            Chart(sales(1, 8)) {
                LineMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)).interpolationMethod(.catmullRom)
                PointMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount))
            }
        }
    }
}

private struct AreasPage: View {
    var body: some View {
        Column {
            Chart(sales(1, 8)) { AreaMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)) }
            Chart(sales(3, 6)) {
                AreaMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
            }
            Chart(sales(1, 8)) {
                AreaMark(x: .value("Month", $0.date), yStart: .value("Low", $0.amount - 20), yEnd: .value("High", $0.amount + 20)).opacity(0.3)
                LineMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount))
            }
        }
    }
}

private struct PointsPage: View {
    var body: some View {
        Column {
            Chart(sales(1, 12)) { PointMark(x: .value("Month", $0.month), y: .value("Amount", $0.amount)) }
            Chart(sales(3, 9)) {
                PointMark(x: .value("Month", $0.month), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
                    .symbol(by: .value("Kind", $0.kind))
            }
            Chart(sales(1, 9)) {
                PointMark(x: .value("Month", $0.month), y: .value("Amount", $0.amount)).symbolSize(by: .value("Amount", $0.amount))
            }
        }
    }
}

private struct RulesPage: View {
    var body: some View {
        Column {
            Chart {
                ForEach(sales(1, 6)) { BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)) }
                RuleMark(y: .value("Average", 60)).foregroundStyle(.red)
                    .annotation(position: .top, alignment: .trailing) { Text("Average 60").font(.caption) }
            }
            Chart(sales(1, 6)) { RuleMark(xStart: .value("From", $0.amount / 2), xEnd: .value("To", $0.amount), y: .value("Month", $0.name)) }
            Chart(sales(3, 6)) {
                RectangleMark(x: .value("Month", $0.name), y: .value("Kind", $0.kind)).foregroundStyle(by: .value("Amount", $0.amount))
            }
        }
    }
}

private struct SectorsPage: View {
    var body: some View {
        Column {
            Chart(sales(1, 5)) { SectorMark(angle: .value("Amount", $0.amount)).foregroundStyle(by: .value("Month", $0.name)) }
            Chart(sales(1, 5)) {
                SectorMark(angle: .value("Amount", $0.amount), innerRadius: .ratio(0.618), angularInset: 1.5).cornerRadius(5)
                    .foregroundStyle(by: .value("Month", $0.name))
            }
            Chart(sales(1, 5)) {
                SectorMark(angle: .value("Amount", $0.amount), innerRadius: .fixed(30), outerRadius: .inset(10), angularInset: 6).cornerRadius(20)
                    .foregroundStyle(by: .value("Month", $0.name))
                    .annotation(position: .overlay) { Text("a").font(.caption) }
            }
            .chartLegend(position: .trailing, alignment: .center)
        }
    }
}

private struct SingleStackPage: View {
    var body: some View {
        Column(height: 90) {
            Chart(sales(3, 1)) { BarMark(x: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind)) }
            Chart(sales(3, 1)) { BarMark(x: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind)) }.chartXAxis(.hidden)
            Chart(sales(3, 1)) { BarMark(x: .value("Amount", $0.amount), stacking: .normalized).foregroundStyle(by: .value("Kind", $0.kind)) }
                .chartXAxis(.hidden).chartLegend(.hidden)
            Chart(sales(1, 12)) { PointMark(x: .value("Amount", $0.amount)) }
            Chart(sales(1, 12)) { RuleMark(x: .value("Amount", $0.amount)) }
        }
    }
}

// MARK: - Styles

private struct CurvesPage: View {
    private let curves: [(String, InterpolationMethod)] = [
        ("linear", .linear), ("monotone", .monotone), ("catmullRom", .catmullRom), ("catmullRom 1", .catmullRom(alpha: 1)),
        ("cardinal", .cardinal), ("cardinal 0.5", .cardinal(tension: 0.5)), ("stepStart", .stepStart), ("stepCenter", .stepCenter), ("stepEnd", .stepEnd),
    ]
    var body: some View {
        Column(height: 60) {
            ForEach(curves, id: \.0) { curve in
                Chart(sales(1, 8)) {
                    LineMark(x: .value("Month", $0.month == 5 ? 5.6 : Double($0.month)), y: .value("Amount", $0.amount)).interpolationMethod(curve.1)
                }
                .chartXAxis(.hidden).chartYAxis(.hidden).chartXScale(domain: 1...8).chartYScale(domain: 20...100)
            }
        }
    }
}

private struct SymbolsPage: View {
    private let shapes: [BasicChartSymbolShape] = [.circle, .square, .triangle, .diamond, .pentagon, .plus, .cross, .asterisk]
    private func row(_ size: CGFloat, _ stroke: CGFloat?) -> some View {
        Chart(0..<8, id: \.self) { index in
            if let stroke {
                PointMark(x: .value("x", index), y: .value("y", 0)).symbol(shapes[index].strokeBorder(lineWidth: stroke)).symbolSize(size)
            } else {
                PointMark(x: .value("x", index), y: .value("y", 0)).symbol(shapes[index]).symbolSize(size)
            }
        }
        .chartXAxis(.hidden).chartYAxis(.hidden).chartXScale(domain: -0.5...7.5).chartYScale(domain: -1...1)
    }
    var body: some View {
        Column(height: 60) {
            row(30, nil)
            row(100, nil)
            row(400, nil)
            row(900, nil)
            row(400, 2)
            row(900, 4)
            Chart(sales(8, 1)) {
                PointMark(x: .value("x", $0.kind), y: .value("y", 0)).foregroundStyle(by: .value("Kind", $0.kind)).symbol(by: .value("Kind", $0.kind))
            }
            .chartXAxis(.hidden).chartYAxis(.hidden)
        }
    }
}

private struct ColorsPage: View {
    var body: some View {
        Column(height: 160) {
            Chart(0..<16, id: \.self) { index in
                BarMark(x: .value("x", index), y: .value("y", 1), width: 20).foregroundStyle(by: .value("Kind", "Kind \(index)"))
            }
            Chart(sales(1, 9)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Amount", $0.amount))
            }
            Chart(sales(3, 5)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
            }
            .chartForegroundStyleScale(["Cakes": Color.pink, "Cookies": Color.indigo, "Pies": Color.mint])
            Chart(sales(3, 6)) {
                LineMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)).lineStyle(by: .value("Kind", $0.kind))
            }
        }
    }
}

private struct FillsPage: View {
    var body: some View {
        Column(height: 160) {
            Chart(sales(1, 6)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)).foregroundStyle(.linearGradient(colors: [.red, .yellow], startPoint: .bottom, endPoint: .top))
            }
            Chart(sales(1, 6)) {
                BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount))
                    .foregroundStyle(.linearGradient(colors: [.red, .yellow], startPoint: .bottom, endPoint: .top)).alignsMarkStylesWithPlotArea()
            }
            Chart(sales(1, 8)) {
                LineMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount))
                    .foregroundStyle(.linearGradient(colors: [.red, .blue], startPoint: .leading, endPoint: .trailing)).lineStyle(StrokeStyle(lineWidth: 5, lineCap: .round))
                AreaMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount))
                    .foregroundStyle(.linearGradient(colors: [.blue.opacity(0.5), .clear], startPoint: .top, endPoint: .bottom))
            }
            Chart(sales(1, 6)) { BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)).foregroundStyle(Color.blue.gradient) }
                .chartPlotStyle { $0.background(.quaternary.opacity(0.5)).border(.red, width: 1) }
        }
    }
}

private struct AnnotationsPage: View {
    private let positions: [(String, AnnotationPosition)] = [
        ("A", .top), ("B", .bottom), ("C", .leading), ("D", .trailing), ("E", .overlay), ("F", .topLeading), ("G", .topTrailing), ("H", .bottomLeading), ("I", .automatic),
    ]
    var body: some View {
        Column {
            Chart(positions, id: \.0) { item in
                PointMark(x: .value("x", item.0), y: .value("y", 50)).annotation(position: item.1) { Text(item.0).font(.caption).border(.red) }
            }
            .chartYScale(domain: 0...100)
            Chart(positions, id: \.0) { item in
                BarMark(x: .value("x", item.0), y: .value("y", 50)).annotation(position: item.1) { Text(item.0).font(.caption).border(.red) }
            }
            .chartYScale(domain: 0...100)
            Chart(sales(1, 6)) { sale in
                BarMark(x: .value("Month", sale.name), y: .value("Amount", sale.amount))
                    .annotation { Text("\(Int(sale.amount))").font(.caption).foregroundStyle(.secondary) }
            }
        }
    }
}

// MARK: - Axes and legends

private struct AxesPage: View {
    var body: some View {
        Column {
            Chart(sales(1, 6)) { BarMark(x: .value("Month", $0.date, unit: .month), y: .value("Amount", $0.amount)) }
                .chartXAxis {
                    AxisMarks(values: .stride(by: .month)) { _ in
                        AxisGridLine()
                        AxisTick()
                        AxisValueLabel(format: .dateTime.month(.abbreviated), centered: true)
                    }
                }
                .chartYAxis { AxisMarks(position: .leading) }
                .chartXAxisLabel("Month").chartYAxisLabel("Amount")
            Chart(sales(1, 6)) { LineMark(x: .value("Month", $0.month), y: .value("Amount", $0.amount * 1000)) }
                .chartXAxis { AxisMarks(preset: .extended, position: .top) }
                .chartYAxis { AxisMarks(preset: .inset) }
            Chart(sales(1, 6)) { LineMark(x: .value("Month", $0.month), y: .value("Amount", $0.amount)) }
                .chartXAxis {
                    AxisMarks(values: [1, 2, 4, 6]) { value in
                        AxisTick(length: 10, stroke: StrokeStyle(lineWidth: 2)).foregroundStyle(.red)
                        AxisGridLine(stroke: StrokeStyle(lineWidth: 1, dash: [4, 2])).foregroundStyle(.blue)
                        AxisValueLabel("n \(value.index)", orientation: .vertical)
                    }
                }
                .chartYAxis { AxisMarks(values: .automatic(desiredCount: 10)) }
        }
    }
}

private struct AxisPartsPage: View {
    private func chart() -> some View { Chart(sales(1, 6)) { LineMark(x: .value("Month", $0.month), y: .value("Amount", $0.amount)) } }
    var body: some View {
        Column(height: 150) {
            chart().chartXAxis { AxisMarks(preset: .aligned) }.chartYAxis { AxisMarks(preset: .aligned) }
            chart().chartXAxis { AxisMarks(preset: .extended) }.chartYAxis { AxisMarks(preset: .extended) }
            chart().chartXAxis { AxisMarks { AxisTick(); AxisValueLabel() } }
                .chartYAxis { AxisMarks { AxisTick(length: .longestLabel(extendPastBy: 4)); AxisGridLine(); AxisValueLabel() } }
            chart().chartXAxisLabel("Below", alignment: .center).chartYAxisLabel("Left", position: .leading, alignment: .center)
                .chartXAxisLabel("Above", position: .top, alignment: .trailing, spacing: 12)
        }
    }
}

private struct ScalesPage: View {
    var body: some View {
        Column(height: 150) {
            Chart(1..<7, id: \.self) { PointMark(x: .value("x", $0), y: .value("y", pow(10, Double($0)))) }.chartYScale(type: .log)
            Chart(1..<7, id: \.self) { PointMark(x: .value("x", $0), y: .value("y", Double($0 * $0) * 10)) }.chartYScale(type: .squareRoot)
            Chart(sales(1, 6)) { LineMark(x: .value("Month", $0.month), y: .value("Amount", $0.amount)) }
                .chartYScale(domain: .automatic(includesZero: false, reversed: true)).chartXScale(range: .plotDimension(padding: 20))
            Chart(-3..<4, id: \.self) { PointMark(x: .value("x", $0), y: .value("y", $0 < 0 ? -pow(10, Double(-$0)) : pow(10, Double($0)))) }.chartYScale(type: .symmetricLog)
        }
    }
}

private struct LegendsPage: View {
    private func chart(_ series: Int = 3) -> some View {
        Chart(sales(series, 5)) {
            BarMark(x: .value("Month", $0.name), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
        }
    }
    var body: some View {
        Column(height: 125) {
            chart().chartLegend(position: .top)
            chart().chartLegend(position: .trailing)
            chart().chartLegend(position: .leading, alignment: .bottom, spacing: 20)
            chart(8)
            chart().chartLegend(position: .overlay, alignment: .topTrailing)
        }
    }
}

private struct MixedLegendsPage: View {
    var body: some View {
        Column {
            Chart(sales(3, 6)) {
                LineMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
            }
            Chart(sales(3, 6)) {
                LineMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)).foregroundStyle(by: .value("Kind", $0.kind))
                PointMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)).symbol(by: .value("Type", $0.kind + "s"))
            }
            Chart(sales(3, 6)) {
                PointMark(x: .value("Month", $0.date), y: .value("Amount", $0.amount)).symbol(by: .value("Type", $0.kind)).symbolSize(by: .value("Amount", $0.amount))
            }
        }
    }
}

private struct FunctionsPage: View {
    var body: some View {
        Column {
            Chart {
                LinePlot(x: "x", y: "y") { x in sin(x) }
                AreaPlot(x: "x", y: "y") { x in cos(x) / 2 }.opacity(0.3)
            }
            .chartXScale(domain: -6...6).chartYScale(domain: -1.5...1.5)
            Chart { LinePlot(x: "x", y: "y") { x in 1 / x } }.chartXScale(domain: -4...4).chartYScale(domain: -4...4)
            Chart { LinePlot(x: "x", y: "y", t: "t", domain: 0...(2 * .pi)) { t in (x: cos(3 * t), y: sin(2 * t)) } }
        }
    }
}

// Automatic labels of dates, for spans from an hour to many years.
private struct DatesPage: View {
    let widths: CGFloat
    private let spans: [(Date, Date)] = [
        (day(2026, 3, 3, 9), day(2026, 3, 3, 10)), (day(2026, 3, 3, 9), day(2026, 3, 3, 15)), (day(2026, 3, 3), day(2026, 3, 4)),
        (day(2026, 3, 3), day(2026, 3, 6)), (day(2026, 3, 3), day(2026, 3, 10)), (day(2026, 3, 3), day(2026, 3, 24)), (day(2026, 3, 3), day(2026, 5, 12)),
        (day(2026, 1, 1), day(2026, 7, 1)), (day(2026, 1, 1), day(2026, 12, 31)), (day(2025, 1, 1), day(2027, 1, 1)), (day(2020, 1, 1), day(2026, 1, 1)),
        (day(1990, 1, 1), day(2026, 1, 1)),
    ]
    var body: some View {
        VStack(spacing: 12) {
            ForEach(0..<spans.count, id: \.self) { index in
                Chart {
                    PointMark(x: .value("Date", spans[index].0), y: .value("y", 0))
                    PointMark(x: .value("Date", spans[index].1), y: .value("y", 0))
                }
                .chartYAxis(.hidden).frame(width: widths, height: 46)
            }
        }
        .padding(.top, 8).frame(maxHeight: .infinity, alignment: .top)
    }
}

@MainActor let chartPages: [(String, AnyView)] = [
    ("bars", AnyView(BarsPage())), ("stacks", AnyView(StacksPage())), ("barshapes", AnyView(BarShapesPage())), ("lines", AnyView(LinesPage())),
    ("areas", AnyView(AreasPage())), ("points", AnyView(PointsPage())), ("rules", AnyView(RulesPage())), ("sectors", AnyView(SectorsPage())),
    ("single", AnyView(SingleStackPage())), ("curves", AnyView(CurvesPage())), ("symbols", AnyView(SymbolsPage())), ("colors", AnyView(ColorsPage())),
    ("fills", AnyView(FillsPage())), ("annotations", AnyView(AnnotationsPage())), ("axes", AnyView(AxesPage())), ("axisparts", AnyView(AxisPartsPage())),
    ("scales", AnyView(ScalesPage())), ("legends", AnyView(LegendsPage())), ("mixedlegends", AnyView(MixedLegendsPage())),
    ("functions", AnyView(FunctionsPage())), ("dates", AnyView(DatesPage(widths: 361))), ("datesnarrow", AnyView(DatesPage(widths: 200))),
]

// MARK: - Numbers

// What the framework decides on its own: the domain, the values of its axes and where the plot goes.
final class ChartNumbers {
    nonisolated(unsafe) static let shared = ChartNumbers()
    var rows: [[String: Any]] = []
    var x: [Double] = [], y: [Double] = [], domain: [String: [Double]] = [:], plot: [Double] = []

    func finish(_ name: String) {
        var row: [String: Any] = ["name": name, "x": x, "y": y, "plot": plot]
        for (key, value) in domain { row[key] = value }
        rows.append(row)
        (x, y, domain, plot) = ([], [], [:], [])
    }

    func note(_ value: AxisValue, vertical: Bool) {
        guard let number = value.as(Double.self) ?? value.as(Date.self)?.timeIntervalSince1970 else { return }
        if vertical { if !y.contains(number) { y.append(number) } } else if !x.contains(number) { x.append(number) }
    }

    func note(_ proxy: ChartProxy, _ frame: CGRect?) {
        domain["domainX"] = proxy.xDomain(dataType: Double.self)
        if domain["domainX"]?.isEmpty ?? true { domain["domainX"] = proxy.xDomain(dataType: Date.self).map(\.timeIntervalSince1970) }
        domain["domainY"] = proxy.yDomain(dataType: Double.self)
        if let frame {
            let sides: [Double] = [frame.minX, frame.minY, frame.width, frame.height].map { Double($0) }
            plot = sides.map { (side: Double) -> Double in (side * 1000).rounded() / 1000 }
        }
    }
}

struct MeasuredChart<Content: ChartContent>: View {
    let size: CGSize
    @ChartContentBuilder let content: Content
    var body: some View {
        Chart { content }
            .chartXAxis {
                AxisMarks { value in
                    let _ = ChartNumbers.shared.note(value, vertical: false)
                    AxisGridLine()
                    AxisValueLabel()
                }
            }
            .chartYAxis {
                AxisMarks { value in
                    let _ = ChartNumbers.shared.note(value, vertical: true)
                    AxisGridLine()
                    AxisValueLabel()
                }
            }
            .chartBackground { proxy in
                GeometryReader { geometry in
                    let _ = ChartNumbers.shared.note(proxy, proxy.plotFrame.map { geometry[$0] })
                    Color.clear
                }
            }
            .frame(width: size.width, height: size.height)
    }
}

// Every chart to measure, by name; `show` puts it on the screen and lays it out.
@MainActor func measureCharts(_ show: (AnyView) -> Void) -> [[String: Any]] {
    func measure(_ name: String, _ view: some View) {
        show(AnyView(view.id(name)))
        ChartNumbers.shared.finish(name)
    }
    let tops: [Double] = [0.03, 0.7, 1, 1.5, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15, 16, 18, 20, 21, 24, 25, 26, 30, 31, 35, 40, 41, 45, 50, 51, 60, 61, 70, 75, 80, 81, 90, 93, 99, 100, 101, 110, 120, 150, 199, 200, 201, 250, 320, 400, 499, 510, 640, 800, 999, 1000, 1234, 5678, 12345, 999999, 3.2e6]
    for height in [80.0, 120, 200, 300, 500] {
        for top in tops {
            measure("bar \(top) \(height)", MeasuredChart(size: CGSize(width: 361, height: height)) { BarMark(x: .value("x", "A"), y: .value("y", top)) })
        }
    }
    let spans: [(Double, Double)] = [
        (0, 1), (0, 10), (1, 12), (3, 7), (20, 80), (34, 93), (50, 60), (90, 100), (95, 100), (99, 101), (100, 110), (100, 200), (-5, 5), (-30, 80), (-93, 0),
        (-93, -40), (1000, 1100), (1500, 9000), (0.1, 0.35), (1e6, 4e6), (12, 48), (7, 63), (2000, 2026), (65, 72), (40, 90), (45, 90), (-1, 1),
    ]
    for size in [CGSize(width: 361, height: 200), CGSize(width: 200, height: 120), CGSize(width: 700, height: 400), CGSize(width: 361, height: 300)] {
        for (low, high) in spans {
            measure("line \(low) \(high) \(Int(size.width)) \(Int(size.height))", MeasuredChart(size: size) {
                LineMark(x: .value("x", low), y: .value("y", low))
                LineMark(x: .value("x", high), y: .value("y", high))
            })
        }
    }
    let hour = 3600.0, whole = 86400.0
    for start in [day(2026, 3, 3), day(2026, 1, 1), day(2026, 5, 17, 9, 20)] {
        for length in [0.25 * hour, hour, 3 * hour, 6 * hour, 12 * hour, whole, 2 * whole, 3 * whole, 5 * whole, 7 * whole, 10 * whole, 14 * whole, 21 * whole, 31 * whole, 45 * whole, 61 * whole, 92 * whole, 150 * whole, 181 * whole, 270 * whole, 364 * whole, 500 * whole, 731 * whole, 1200 * whole, 2000 * whole, 4000 * whole, 9000 * whole, 13000 * whole] {
            for width in [200.0, 361, 700] {
                measure("date \(start.timeIntervalSince1970) \(length) \(Int(width))", MeasuredChart(size: CGSize(width: width, height: 120)) {
                    PointMark(x: .value("x", start), y: .value("y", 0))
                    PointMark(x: .value("x", start.addingTimeInterval(length)), y: .value("y", 1))
                })
            }
        }
    }
    return ChartNumbers.shared.rows
}

// MARK: - Motion

@MainActor final class ChartModel: ObservableObject {
    @Published var amounts: [Double] = [34, 52, 41, 78, 66, 93]
    @Published var shown = false
    @Published var month: String?
    @Published var range: ClosedRange<Double>?
    @Published var angle: Double?
    @Published var position = 1.0
    var log: [[String: Any]] = []
    let start = Date()

    func note(_ name: String, _ value: Any?) {
        log.append(["time": Date().timeIntervalSince(start), name: value.map { "\($0)" } ?? "none"])
    }
}

private func month(_ index: Int) -> String { ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug"][index] }

// The numbers change under an animation, one bar arrives and another leaves.
struct ChangingChart: View {
    @ObservedObject var model: ChartModel
    var body: some View {
        Column {
            Chart(Array(model.amounts.enumerated()), id: \.offset) { item in
                BarMark(x: .value("Month", month(item.offset)), y: .value("Amount", item.element))
            }
            Chart(Array(model.amounts.enumerated()), id: \.offset) { item in
                LineMark(x: .value("Month", month(item.offset)), y: .value("Amount", item.element)).symbol(.circle)
            }
            Chart(Array(model.amounts.enumerated()), id: \.offset) { item in
                SectorMark(angle: .value("Amount", item.element), innerRadius: .ratio(0.6), angularInset: 1).foregroundStyle(by: .value("Month", month(item.offset)))
            }
        }
    }
}

struct SelectingChart: View {
    @ObservedObject var model: ChartModel
    var body: some View {
        Column {
            Chart {
                ForEach(0..<6, id: \.self) { BarMark(x: .value("Month", month($0)), y: .value("Amount", model.amounts[$0])) }
                if let chosen = model.month {
                    RuleMark(x: .value("Month", chosen)).foregroundStyle(.gray.opacity(0.3)).zIndex(-1)
                        .annotation(position: .top, spacing: 0, overflowResolution: .init(x: .fit(to: .chart), y: .disabled)) {
                            Text(chosen).padding(6).background(.quaternary, in: .rect(cornerRadius: 6))
                        }
                }
            }
            .chartXSelection(value: $model.month)
            Chart {
                ForEach(0..<6, id: \.self) { LineMark(x: .value("Month", Double($0)), y: .value("Amount", model.amounts[$0])) }
                if let range = model.range {
                    RectangleMark(xStart: .value("From", range.lowerBound), xEnd: .value("To", range.upperBound)).foregroundStyle(.gray.opacity(0.2))
                }
            }
            .chartXSelection(range: $model.range)
            Chart(0..<5, id: \.self) {
                SectorMark(angle: .value("Amount", model.amounts[$0]), innerRadius: .ratio(0.5)).foregroundStyle(by: .value("Month", month($0)))
            }
            .chartAngleSelection(value: $model.angle)
        }
        .onChange(of: model.month) { model.note("month", model.month) }
        .onChange(of: model.range) { model.note("range", model.range) }
        .onChange(of: model.angle) { model.note("angle", model.angle) }
    }
}

struct ScrollingChart: View {
    @ObservedObject var model: ChartModel
    private func value(_ index: Int) -> Double { amounts[index % 12] + Double(index % 5) }
    var body: some View {
        Column {
            Chart(0..<60, id: \.self) { BarMark(x: .value("Day", $0), y: .value("Amount", value($0))) }
                .chartScrollableAxes(.horizontal).chartXVisibleDomain(length: 12)
            Chart(0..<60, id: \.self) { BarMark(x: .value("Day", $0), y: .value("Amount", value($0))) }
                .chartScrollableAxes(.horizontal).chartXVisibleDomain(length: 10).chartScrollPosition(x: $model.position)
                .chartScrollTargetBehavior(.valueAligned(unit: 10))
            Chart(0..<90, id: \.self) { BarMark(x: .value("Day", day(2026, 1, 1 + $0), unit: .day), y: .value("Amount", value($0))) }
                .chartScrollableAxes(.horizontal).chartXVisibleDomain(length: 14 * 86400)
        }
        .onChange(of: model.position) { model.note("position", model.position) }
    }
}
