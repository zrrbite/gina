import Charts
import GinaKit
import ProofingKit
import SwiftUI

/// The dough through the fridge and back: how warm it should be, beside what the
/// box measured. A thermometer in the dough puts it right.
struct DoughCard: View {
    @ObservedObject var book: TimerBook
    let box: BoxReadings?
    let celsius: Double?
    let now: Date
    let onGraph: () -> Void
    /// What the thermometer says, while it is being set.
    @State private var measured: Double?

    init(book: TimerBook, box: BoxReadings?, celsius: Double?, now: Date, measured: Double? = nil,
         onGraph: @escaping () -> Void = {}) {
        self.book = book
        self.box = box
        self.celsius = celsius
        self.now = now
        self.onGraph = onGraph
        _measured = State(initialValue: measured)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 12) {
                fact("Dough, estimated") { Text("about \(Int(book.track.celsius(at: now).rounded()))°") }
                // In the fridge the box is empty.
                if book.pause == nil {
                    let state = BoxState(celsius: celsius, box: box)
                    Button(action: onGraph) {
                        HStack(spacing: 8) {
                            fact(state.name) {
                                HStack(spacing: 10) {
                                    Text(state.number).foregroundStyle(state.colour)
                                    if celsius != nil, box != nil { Lamp(isLit: state.isRight) }
                                }
                            }
                            Image(systemName: "chevron.right").fontWeight(.semibold).foregroundStyle(Look.coffee)
                        }
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityHint("Opens the proofing box")
                }
            }
            graph.equatable().frame(height: 150)
            DoughGraph.Key()
            if let set = measured {
                SetRow(name: "THERMOMETER IN THE DOUGH", value: String(format: "%.1f°", set), fill: Look.raised) {
                    measured = min(40, max(0, set + Double($0) * 0.5))
                }
                HStack(spacing: 10) {
                    StepButton(title: "CANCEL", strong: false) { measured = nil }
                    StepButton(title: "USE IT", strong: true) {
                        book.measured(set)
                        measured = nil
                    }
                }
            } else {
                HStack {
                    if let it = book.warming(at: now), book.pause == nil {
                        Text("Warm at \(PlanPage.time(it.warmAt, from: now))").foregroundStyle(.white)
                    }
                    Spacer()
                    Button { measured = (book.track.celsius(at: now) * 2).rounded() / 2 } label: {
                        Text("Enter measured").fontWeight(.semibold).foregroundStyle(Look.coffee)
                            .frame(minHeight: 44)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                }
                .font(.subheadline)
                .padding(.vertical, -8) // what is tapped is higher than its text
            }
        }
        // Else the texts shrink to save height, with room to spare.
        .fixedSize(horizontal: false, vertical: true)
        .padding(.horizontal, 16)
        .padding(.vertical, 12)
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    private func fact(_ name: String, @ViewBuilder _ value: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(name).font(.footnote).foregroundStyle(Look.dim)
            value().font(.system(size: 28, weight: .bold, design: .rounded).monospacedDigit()).foregroundStyle(.white)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .frame(maxWidth: .infinity, alignment: .leading)
        .accessibilityElement(children: .combine)
    }

    private var graph: DoughGraph {
        let from = book.bulkFrom ?? book.track.from ?? now
        // Not drawn anew each second, with the page.
        let minute = Date(timeIntervalSinceReferenceDate: (now.timeIntervalSinceReferenceDate / 60).rounded(.down) * 60)
        let fridge = book.timesInFridge + (book.pause.map { [DateInterval(start: $0.at, end: max($0.at, minute))] } ?? [])
        return DoughGraph(track: book.track, box: book.boxMinutes(box, from: from, without: fridge),
                          range: (box?.low ?? 25)...max(box?.low ?? 25, box?.high ?? 28), fridge: fridge, from: from,
                          now: max(from, minute), warmAt: book.pause == nil ? book.warming(at: minute)?.warmAt : nil)
    }
}

struct DoughGraph: View, Equatable {
    let track: DoughTrack
    let box: [BoxReadings.Minute]
    let range: ClosedRange<Double>
    let fridge: [DateInterval]
    let from: Date
    let now: Date
    let warmAt: Date?
    /// Of a bake that is over: when its folds were done and what its jar said.
    private var folds: [Fold] = []
    private var jars: [JarReading] = []
    private var isOver = false

    private struct Fold: Identifiable, Equatable {
        let id: Int
        let at: Date
    }

    init(track: DoughTrack, box: [BoxReadings.Minute], range: ClosedRange<Double>, fridge: [DateInterval], from: Date,
         now: Date, warmAt: Date?) {
        (self.track, self.box, self.range, self.fridge) = (track, box, range, fridge)
        (self.from, self.now, self.warmAt) = (from, now, warmAt)
    }

    /// A bake that is over, from its first step on. One that never waited in the
    /// cold has no track: the dough was as warm as the box, and that is drawn alone.
    init(_ bake: BakeRecord, _ track: DoughTrack, _ whole: DateInterval) {
        let readings = bake.readings
        self.init(track: track, box: readings?.minutes ?? [],
                  range: (readings?.low ?? 25)...max(readings?.low ?? 25, readings?.high ?? 28),
                  fridge: bake.pauses ?? [], from: whole.start, now: whole.end, warmAt: nil)
        folds = bake.foldsDone.map { Fold(id: $0.number, at: $0.at) }
        jars = bake.jars ?? []
        isOver = true
    }

    /// What its lines are.
    struct Key: View {
        private var hasBox = true
        private var hasDough = true
        private var rest: [String] = []

        init() {}
        init(of bake: BakeRecord) {
            hasBox = bake.readings?.minutes.isEmpty == false
            hasDough = bake.dough?.isEmpty == false
            if !bake.foldsDone.isEmpty { rest.append("below: folds done") }
            if bake.jars != nil { rest.append("on top: the jar") }
            if bake.dough?.readings.isEmpty == false { rest.append("white dot: dough, measured") }
        }

        var body: some View {
            VStack(alignment: .leading, spacing: 4) {
                HStack(spacing: 16) {
                    if hasBox { line("Box, measured", Look.coffee, []) }
                    if hasDough { line("Dough, estimated", Look.time, [5, 4]) }
                }
                if !rest.isEmpty {
                    let text = rest.joined(separator: ", ")
                    Text(text.prefix(1).uppercased() + text.dropFirst())
                }
            }
            .font(.footnote).foregroundStyle(Look.dim)
            .accessibilityHidden(true)
        }

        private func line(_ name: String, _ colour: Color, _ dash: [CGFloat]) -> some View {
            HStack(spacing: 6) {
                Path { $0.move(to: CGPoint(x: 0, y: 1)); $0.addLine(to: CGPoint(x: 18, y: 1)) }
                    .stroke(colour, style: StrokeStyle(lineWidth: 2, dash: dash))
                    .frame(width: 18, height: 2)
                Text(name)
            }
        }
    }

    private struct Point: Identifiable {
        let at: Date
        let celsius: Double
        let run: String
        var id: String { "\(run) \(at.timeIntervalSinceReferenceDate)" }
    }

    private var end: Date { max(now, warmAt ?? now, from.addingTimeInterval(1800)) }

    /// Whole hours, no more than five, and none so near the end that it has no room.
    private var hours: [Date] {
        let span = end.timeIntervalSince(from)
        let step = [0.5, 1, 2, 3, 6, 12, 24, 48].map { $0 * 3600 }.first { span / $0 <= 5 } ?? span
        let day = Calendar.current.startOfDay(for: from)
        let first = (from.timeIntervalSince(day) / step).rounded(.up) * step
        return Array(stride(from: day + first, to: end - span * 0.12, by: step))
    }

    private func dough(_ from: Date, _ to: Date, _ run: String) -> [Point] {
        guard from < to else { return [] }
        let step = max(300, end.timeIntervalSince(self.from) / 200)
        return (Array(stride(from: from, to: to, by: step)) + [to]).map { Point(at: $0, celsius: track.celsius(at: $0), run: run) }
    }

    private var measured: [Point] {
        var run = 0
        var last: Date?
        return box.map { minute in
            if let last, minute.at.timeIntervalSince(last) > 180 { run += 1 }
            last = minute.at
            return Point(at: minute.at, celsius: minute.celsius, run: "box \(run)")
        }
    }

    /// The graph's top: the range's own, and higher only where the box, the
    /// dough or a measurement went over it.
    private var top: Double {
        let dough = dough(max(from, track.from ?? now), now, "dough") + dough(now, warmAt ?? now, "to come")
        let all = box.map(\.celsius) + dough.map(\.celsius) + track.readings.filter { $0.at >= from }.map(\.celsius)
        return ProofingReading.top(all, over: range.upperBound)
    }

    /// Its foot: 0° with a fridge on the way. A dough that stayed in the box has
    /// only the degrees around the green, or its line would be flat.
    private func foot(under top: Double) -> Double {
        guard track.isEmpty else { return 0 }
        return min(top - 5, ((box.map(\.celsius) + [range.lowerBound]).min() ?? 0).rounded(.down))
    }

    var body: some View {
        let top = top, foot = foot(under: top)
        let room = folds.isEmpty ? 0 : track.isEmpty ? (top - foot) / 5 : 6 // for the folds' numbers
        return Chart {
            RectangleMark(yStart: .value("From", range.lowerBound), yEnd: .value("To", range.upperBound))
                .foregroundStyle(Look.on.opacity(0.18))
            ForEach(Array(fridge.enumerated()), id: \.offset) { _, time in
                RectangleMark(xStart: .value("In", max(from, time.start)), xEnd: .value("Out", max(from, time.end)),
                              yStart: .value("From", foot), yEnd: .value("To", top))
                    .foregroundStyle(Look.time.opacity(0.1))
                    .annotation(position: .overlay) {
                        if time.duration > end.timeIntervalSince(from) / 4 {
                            Text("in the fridge").font(.caption2).foregroundStyle(Look.dim)
                        }
                    }
            }
            ForEach(measured) { line($0, Look.coffee, StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round)) }
            ForEach(dough(max(from, track.from ?? now), now, "dough")) { line($0, Look.time, StrokeStyle(lineWidth: 2, dash: [5, 4])) }
            ForEach(dough(now, warmAt ?? now, "to come")) { line($0, Look.time.opacity(0.6), StrokeStyle(lineWidth: 1.5, dash: [2, 5])) }
            if !isOver {
                PointMark(x: .value("Time", now), y: .value("Temperature", track.celsius(at: now)))
                    .symbolSize(70).foregroundStyle(Look.time)
            }
            ForEach(folds) { fold in
                PointMark(x: .value("Time", fold.at), y: .value("Temperature", foot - room / 2))
                    .symbol { Text("\(fold.id)").font(.caption2.weight(.bold)).foregroundStyle(.white) }
                    .accessibilityLabel("Fold \(fold.id) done") // it isn't at a temperature
                    .accessibilityValue(fold.at.formatted(date: .omitted, time: .shortened))
            }
            ForEach(jars, id: \.at) { jar in
                RuleMark(x: .value("Time", jar.at))
                    .foregroundStyle(.white.opacity(0.5))
                    .lineStyle(StrokeStyle(lineWidth: 1, dash: [2, 3]))
                    .annotation(position: .top, spacing: 2, overflowResolution: .init(x: .fit(to: .chart), y: .disabled)) { Text("\(jar.risen) %").font(.caption2.weight(.bold)).foregroundStyle(.white) }
            }
            // On top: one just measured is where the dough is now.
            ForEach(track.readings.filter { $0.at >= from }) { reading in
                PointMark(x: .value("Time", reading.at), y: .value("Temperature", reading.celsius))
                    .symbolSize(24).foregroundStyle(.white)
            }
        }
        .chartXScale(domain: from...end)
        .chartYScale(domain: (foot - room)...top)
        .chartYAxis {
            AxisMarks(position: .leading, values: degrees(from: foot, to: top)) { mark in
                AxisGridLine().foregroundStyle(Look.thread)
                AxisValueLabel { Text("\(mark.as(Int.self) ?? 0)°").foregroundStyle(Look.dim) }
            }
        }
        .chartXAxis {
            AxisMarks(values: hours) { mark in
                AxisValueLabel(anchor: .top) {
                    Text((mark.as(Date.self) ?? now).formatted(date: .omitted, time: .shortened)).foregroundStyle(Look.dim)
                }
            }
        }
        .accessibilityLabel(track.isEmpty ? "The box's temperature" : "The dough's temperature, estimated")
        .accessibilityValue(isOver ? "" : "about \(Int(track.celsius(at: now).rounded())) degrees")
    }

    private func degrees(from foot: Double, to top: Double) -> [Double] {
        guard track.isEmpty else { return [0, 10, 20, 27] }
        let step = top - foot > 12 ? 5.0 : 2
        return Array(stride(from: (foot / step).rounded(.up) * step, through: top, by: step))
    }

    private func line(_ point: Point, _ colour: Color, _ style: StrokeStyle) -> some ChartContent {
        LineMark(x: .value("Time", point.at), y: .value("Temperature", point.celsius), series: .value("Run", point.run))
            .lineStyle(style)
            .foregroundStyle(colour)
    }
}
