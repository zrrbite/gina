import Charts
import SwiftUI

private func clock(_ at: Date) -> String { at.formatted(date: .omitted, time: .shortened) }
private func length(_ minutes: Int) -> String {
    minutes < 60 ? "\(minutes) min" : "\(minutes / 60) h \(minutes % 60) min"
}

extension ProofingReading.Summary {
    /// "26.4° to 27.6°, up 0.5°"
    var extent: String {
        let change = rise == 0 ? "ended as it began" : "\(rise > 0 ? "up" : "down") \(degrees(abs(rise)))"
        return "\(degrees(lowest)) to \(degrees(highest)), \(change)"
    }

    /// "52 min in the green, 8 min too cold", without what there was none of.
    var minutes: String {
        [(right, "in the green"), (cold, "too cold"), (warm, "too warm")]
            .filter { $0.0 > 0 }.map { "\(length($0.0)) \($0.1)" }.joined(separator: ", ")
    }
}

extension ProofingReading.Marked {
    /// What the bar's colours come to: "17 min too warm", "✓ all in the green".
    var verdict: String {
        guard let summary else { return isOver ? "No readings then" : "" }
        let (cold, warm) = (summary.cold, summary.warm)
        // "too" twice doesn't fit between the times.
        if cold > 0, warm > 0 { return "\(length(cold)) cold, \(length(warm)) warm" }
        if cold > 0 { return "\(length(cold)) too cold" }
        if warm > 0 { return "\(length(warm)) too warm" }
        let missing = Int((mark.to.timeIntervalSince(mark.from) / 60).rounded()) - summary.of
        if isOver, missing > 2 { return "\(length(missing)) without readings" }
        return "✓ all in the green" + (isOver ? "" : " so far")
    }
}

/// A while as a bar: green, blue where the box was too cold and red where too
/// warm; dark where there is no reading, or none yet.
private struct GreenBar: View {
    let spans: [ProofingReading.Span]
    let from: Date
    let to: Date

    var body: some View {
        Canvas { canvas, size in
            let whole = to.timeIntervalSince(from)
            guard whole > 0 else { return }
            func x(_ at: Date) -> CGFloat { size.width * min(max(at.timeIntervalSince(from) / whole, 0), 1) }
            for (i, span) in spans.enumerated() where span.to > from && span.from < to {
                let touches = i + 1 < spans.count && spans[i + 1].from == span.to
                let width = max(x(span.to) - x(span.from) - (touches ? 2 : 0), 1.5)
                canvas.fill(Path(CGRect(x: x(span.from), y: 0, width: width, height: size.height)),
                            with: .color(colour(span.state)))
            }
        }
        .background(Look.grid)
        .clipShape(RoundedRectangle(cornerRadius: 4))
        .accessibilityHidden(true) // what it says is beside it in words
    }

    private func colour(_ state: ProofingReading.State) -> Color {
        switch state {
        case .right: Look.right
        case .cold: Look.cold
        case .warm: Look.warm
        }
    }
}

/// How warm the box was in a while that is over, a bake: summed up, with its
/// graph and its marks. The same as on the box's own page, but kept.
public struct PastProofing: View {
    private let reading: ProofingReading
    private let marks: [ProofingMark]

    /// The box's minutes, oldest first, and where they should have been.
    public init(minutes: [(at: Date, celsius: Double)], range: ClosedRange<Double>, marks: [ProofingMark]) {
        reading = ProofingReading(past: minutes, range: range)
        self.marks = marks
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            if let summary = ProofingReading.Summary(reading.main.points.map(\.celsius), range: reading.range) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("\(degrees(summary.mean)) in the box on average").font(.headline).foregroundStyle(.white)
                    Text(summary.extent)
                    Text(summary.minutes).fixedSize(horizontal: false, vertical: true)
                }
                .font(.subheadline.monospacedDigit())
                .foregroundStyle(Look.dim)
                .accessibilityElement(children: .combine)
            }
            ProofingGraph(reading: reading, marks: marks, hours: nil)
        }
    }
}

/// The graph, and what its numbers are.
struct ProofingGraph: View {
    let reading: ProofingReading
    let marks: [ProofingMark]
    /// The last so many; nil: all there is, of a while that is over.
    let hours: Int?
    @State private var touched: Date?

    var body: some View {
        let shown = hours ?? 24 * 365
        let lines = reading.lines(hours: shown).filter { $0.points.count > 1 }
        let marked = reading.marked(marks, hours: shown)
        VStack(alignment: .leading, spacing: 12) {
            if !lines.isEmpty {
                if hours != nil { right(reading.minutesRight(hours: shown)) }
                graph(lines, marked, reading.range, reading.scale(lines), reading.span(lines, marked))
            } else if hours != nil {
                Text("The graph starts after a couple of minutes.").foregroundStyle(Look.dim)
            }
            if !lines.isEmpty { ForEach(marked) { during($0) } }
        }
    }

    /// A mark's number or letter, the same on the graph and in the list.
    private func badge(_ it: ProofingReading.Marked) -> some View {
        Text(it.label).font(.caption2.weight(.bold).monospacedDigit()).foregroundStyle(.black)
            .padding(.horizontal, 5)
            .frame(minWidth: 17, minHeight: 17)
            .background(it.colour, in: Capsule())
    }

    /// What a number on the graph is, and how warm the box was then: summed up
    /// once it is over, and until then how it goes.
    private func during(_ it: ProofingReading.Marked) -> some View {
        HStack(alignment: .firstTextBaseline, spacing: 8) {
            badge(it)
            VStack(alignment: .leading, spacing: 2) {
                HStack {
                    Text(it.mark.name)
                    Spacer()
                    if let summary = it.summary {
                        Text("\(degrees(summary.mean)) \(it.isOver ? "on average" : "so far")")
                    }
                }
                .foregroundStyle(.white)
                GreenBar(spans: it.spans, from: it.mark.from, to: it.mark.to).frame(height: 12).padding(.vertical, 3)
                HStack {
                    Text(clock(it.mark.from))
                    Spacer()
                    Text(it.verdict)
                    Spacer()
                    Text(clock(it.mark.to))
                }
                if it.isOver, let summary = it.summary { Text(summary.extent) }
            }
            .foregroundStyle(Look.dim)
        }
        .font(.subheadline.monospacedDigit())
        .lineLimit(1)
        .minimumScaleFactor(0.8)
        .accessibilityElement(children: .combine)
    }

    /// How long the box was in the green part of the graph.
    @ViewBuilder private func right(_ minutes: (right: Int, of: Int)) -> some View {
        if minutes.of > 0 {
            HStack(spacing: 8) {
                Text("Box in the green").foregroundStyle(Look.dim)
                Spacer()
                Text(length(minutes.right)).fontWeight(.semibold).foregroundStyle(.white)
                    + Text(" of \(length(minutes.of))").foregroundStyle(Look.dim)
            }
            .font(.subheadline.monospacedDigit())
            .lineLimit(1)
            .minimumScaleFactor(0.8)
            .accessibilityElement(children: .combine)
        }
    }

    /// What a line has at the time touched.
    private struct Touched: Identifiable {
        let id: ProofingReading.Place
        let name: String
        let point: ProofingReading.Point
    }

    private func graph(_ lines: [ProofingReading.Line], _ marked: [ProofingReading.Marked], _ range: ClosedRange<Double>,
                       _ scale: ClosedRange<Double>, _ span: ClosedRange<Date>) -> some View {
        let shown: [Touched] = touched.map { at in
            lines.compactMap { line in nearest(line.points, at).map { Touched(id: line.id, name: line.name, point: $0) } }
        } ?? []
        // A time is written from its place rightwards: past here it would be cut off.
        let lastLabel = span.lowerBound.addingTimeInterval(0.82 * span.upperBound.timeIntervalSince(span.lowerBound))
        let row = marked.filter { !$0.mark.isBeside }
        // The foot of the graph, for what goes on beside them.
        let foot = scale.lowerBound + 0.05 * (scale.upperBound - scale.lowerBound)
        // Above the graph stand the marks' numbers, and over them the bar: room
        // for both under the readout.
        let above: CGFloat = row.isEmpty ? 8 : 28
        let spans = reading.spans(lines.first { $0.id == reading.main.id }?.points ?? [])
        return VStack(alignment: .leading, spacing: above + 16) {
            readout(shown)
            Chart {
                RectangleMark(yStart: .value("From", range.lowerBound), yEnd: .value("To", range.upperBound))
                    .foregroundStyle(Look.right.opacity(0.14))
                    .accessibilityHidden(true)
                ForEach(lines) { line in
                    ForEach(line.points) { point in
                        LineMark(x: .value("Time", point.at), y: .value("Temperature", point.celsius),
                                 series: .value("Run", "\(line.id.rawValue) \(point.run)"))
                            .lineStyle(StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round))
                            .foregroundStyle(line.id.colour)
                            .accessibilityLabel(line.name)
                    }
                }
                // Each mark's stretch of the box's line, in its colour.
                ForEach(row) { it in
                    ForEach(it.points) { point in
                        LineMark(x: .value("Time", point.at), y: .value("Temperature", point.celsius),
                                 series: .value("Run", "mark \(it.id) \(point.run)"))
                            .lineStyle(StrokeStyle(lineWidth: 4, lineCap: .round, lineJoin: .round))
                            .foregroundStyle(it.colour)
                            .accessibilityHidden(true)
                    }
                }
                // Where each began; one from before the graph has only its line in the list.
                ForEach(row.filter { span.contains($0.mark.from) }) { it in
                    RuleMark(x: .value("Time", it.mark.from))
                        .foregroundStyle(it.colour)
                        .lineStyle(StrokeStyle(lineWidth: 1.5, dash: [4, 3]))
                        .annotation(position: .top, spacing: 2) { badge(it) }
                        .accessibilityLabel(it.mark.name)
                }
                ForEach(marked.filter(\.mark.isBeside)) { it in
                    let from = max(it.mark.from, span.lowerBound)
                    RuleMark(xStart: .value("From", from), xEnd: .value("To", max(from, min(it.mark.to, span.upperBound))),
                             y: .value("Beside", foot))
                        .foregroundStyle(it.colour)
                        .lineStyle(StrokeStyle(lineWidth: 5, lineCap: .round))
                        .annotation(position: .overlay, alignment: .leading) { badge(it) }
                        .accessibilityLabel(it.mark.name)
                }
                if let first = shown.first {
                    RuleMark(x: .value("Time", first.point.at)).foregroundStyle(Look.rule)
                        .lineStyle(StrokeStyle(lineWidth: 1))
                }
                ForEach(shown) { it in
                    PointMark(x: .value("Time", it.point.at), y: .value("Temperature", it.point.celsius))
                        .symbolSize(70)
                        .foregroundStyle(it.id.colour)
                }
            }
            .chartXScale(domain: span)
            .chartYScale(domain: scale)
            .chartYAxis {
                AxisMarks(values: [scale.lowerBound, range.lowerBound, range.upperBound, scale.upperBound]) { mark in
                    AxisGridLine().foregroundStyle(Look.grid)
                    AxisValueLabel { Text("\(whole(mark.as(Double.self) ?? 0))°").foregroundStyle(Look.dim) }
                }
            }
            .chartXAxis {
                AxisMarks(values: .automatic(desiredCount: 4)) { mark in
                    AxisValueLabel {
                        if let at = mark.as(Date.self), at <= lastLabel { Text(clock(at)).foregroundStyle(Look.dim) }
                    }
                }
            }
            .chartXSelection(value: $touched)
            // As wide as the graph's own plot, so that it lines up with the line.
            .chartOverlay { chart in
                GeometryReader { box in
                    if let plot = chart.plotFrame.map({ box[$0] }) {
                        GreenBar(spans: spans, from: span.lowerBound, to: span.upperBound)
                            .frame(width: plot.width, height: 12)
                            .offset(x: plot.minX, y: plot.minY - above - 8)
                    }
                }
                .allowsHitTesting(false)
            }
            .frame(height: 220)
            .accessibilityLabel("Temperature in the proofing box")
        }
    }

    /// The one nearest in time; nil where that is in a gap, or before the line starts.
    private func nearest(_ points: [ProofingReading.Point], _ at: Date) -> ProofingReading.Point? {
        points.min { abs($0.at.timeIntervalSince(at)) < abs($1.at.timeIntervalSince(at)) }
            .flatMap { abs($0.at.timeIntervalSince(at)) <= 180 ? $0 : nil }
    }

    private func readout(_ shown: [Touched]) -> some View {
        HStack(spacing: 14) {
            if let first = shown.first {
                Text(clock(first.point.at)).foregroundStyle(Look.dim)
                ForEach(shown) { it in
                    HStack(spacing: 6) {
                        Capsule().fill(it.id.colour).frame(width: 12, height: 4)
                        Text(degrees(it.point.celsius)).foregroundStyle(.white)
                    }
                    .accessibilityElement(children: .ignore)
                    .accessibilityLabel("\(it.name) \(degrees(it.point.celsius))")
                }
            } else {
                Text("Touch the graph for a time").foregroundStyle(Look.dim)
            }
        }
        .font(.subheadline.monospacedDigit())
    }
}
