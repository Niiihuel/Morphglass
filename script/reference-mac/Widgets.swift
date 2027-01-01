//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

// A widget that writes what the system gives it: its size, its margins and how it is drawn, over bands of known colors.

import SwiftUI
import WidgetKit

struct Moment: TimelineEntry {
    let date: Date
}

struct Moments: TimelineProvider {
    func placeholder(in context: Context) -> Moment { Moment(date: .now) }

    func getSnapshot(in context: Context, completion: @escaping (Moment) -> Void) { completion(Moment(date: .now)) }

    // A new one every 20 seconds, to see how one gives way to the next.
    func getTimeline(in context: Context, completion: @escaping (Timeline<Moment>) -> Void) {
        completion(Timeline(entries: (0..<60).map { Moment(date: .now + Double($0) * 20) }, policy: .atEnd))
    }
}

struct Measures: View {
    @Environment(\.widgetFamily) var family
    @Environment(\.widgetContentMargins) var margins
    @Environment(\.widgetRenderingMode) var mode
    @Environment(\.showsWidgetContainerBackground) var background
    let entry: Moment

    var body: some View {
        GeometryReader { place in
            VStack(alignment: .leading, spacing: 2) {
                Text("\(family) \(Int(entry.date.timeIntervalSince1970) / 20 % 100)").font(.headline).contentTransition(.numericText())
                Text("\(place.size.width, specifier: "%.1f") x \(place.size.height, specifier: "%.1f")")
                Text("\(margins.top, specifier: "%.1f") \(margins.leading, specifier: "%.1f") \(margins.bottom, specifier: "%.1f") \(margins.trailing, specifier: "%.1f")")
                Text("\(mode.description) \(background ? "filled" : "bare")")
                HStack(spacing: 0) {
                    Color.red
                    Color.green
                    Color.blue.widgetAccentable()
                    Color.white
                    Color.gray
                    Color.black
                }
                .frame(height: 24)
                Spacer(minLength: 0)
            }
            .font(.system(size: 11))
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        }
        .border(.pink, width: 1)
    }
}

struct MeasuresWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "measures", provider: Moments()) { entry in
            Measures(entry: entry).containerBackground(.orange, for: .widget)
        }
        .configurationDisplayName("Measures")
        .description("What the system gives to a widget.")
        .supportedFamilies([.systemSmall, .systemMedium, .systemLarge, .systemExtraLarge])
    }
}

@main struct Widgets: WidgetBundle {
    var body: some Widget { MeasuresWidget() }
}
