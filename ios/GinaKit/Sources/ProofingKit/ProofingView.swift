import Charts
import SwiftUI

/// Dark, large and few, to be read across a kitchen.
enum Look {
    static let paper = Color(red: 0.07, green: 0.06, blue: 0.05)
    static let card = Color(red: 0.15, green: 0.13, blue: 0.11)
    // The two lines, told apart by colour-blind eyes too.
    static let box = Color(red: 0.79, green: 0.51, blue: 0.22)
    static let other = Color(red: 0.36, green: 0.56, blue: 0.82)
    static let warm = Color(red: 0.95, green: 0.36, blue: 0.30)
    static let unsure = Color(red: 0.97, green: 0.80, blue: 0.30)
    static let right = Color(red: 0.42, green: 0.82, blue: 0.45)
    static let cold = Color(red: 0.53, green: 0.69, blue: 0.87)
    static let dim = Color(white: 0.62)
    static let grid = Color(red: 0.29, green: 0.26, blue: 0.23)
    /// The marks', in turn: light and dark by turns, so that neighbours are
    /// told apart by colour-blind eyes too. None is a line's, or the green.
    static let marks = [
        Color(red: 0.95, green: 0.82, blue: 0.24), Color(red: 0.71, green: 0.37, blue: 0.84),
        Color(red: 0.37, green: 0.85, blue: 0.88), Color(red: 0.93, green: 0.36, blue: 0.58),
    ]
    static let rule = Color(red: 0.42, green: 0.38, blue: 0.35)
}

extension ProofingReading.Place {
    var colour: Color { self == .box ? Look.box : Look.other }
}

extension ProofingReading.Marked {
    var colour: Color { Look.marks[place % Look.marks.count] }
}

/// The app's one screen: the main temperature large, whether that is right,
/// the other one, and how both have gone.
public struct ProofingView: View {
    @ObservedObject var box: ProofingBox
    private let marks: [ProofingMark]
    @Binding private var isNumberAway: Bool
    @State private var hours = 3
    @State private var touched: Date?

    public init(box: ProofingBox, marks: [ProofingMark] = []) {
        self.init(box: box, marks: marks, isNumberAway: .constant(false))
    }

    /// `isNumberAway` is told whether the large number is scrolled out of sight.
    init(box: ProofingBox, marks: [ProofingMark], isNumberAway: Binding<Bool>) {
        self.box = box
        self.marks = marks
        _isNumberAway = isNumberAway
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 24) {
            Text("PROOFING BOX").font(.headline).foregroundStyle(Look.dim)
            if let reading = box.reading {
                figure(reading)
                ForEach(reading.others) { other($0) }
                history(reading)
            } else {
                searching
            }
            Spacer(minLength: 0)
        }
        .padding(20)
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        .background(Look.paper)
    }

    private var searching: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Looking for the box…").font(.title2.weight(.semibold)).foregroundStyle(.white)
            Text("The Shimmer's dock has to be plugged into the Mac or the Pi, with proofing_box.py running there, and the phone on the same Wi-Fi. If the phone asked about the local network, it needs a yes (Settings → Privacy & Security → Local Network).")
                .foregroundStyle(Look.dim)
        }
    }

    // MARK: The temperature

    private func figure(_ reading: ProofingReading) -> some View {
        let state = box.isFound ? reading.state : nil
        return VStack(alignment: .leading, spacing: 4) {
            name(reading.main)
            Text(state == nil ? "–" : degrees(reading.main.celsius ?? 0))
                .font(.system(size: 96, weight: .bold, design: .rounded).monospacedDigit())
                .foregroundStyle(state == nil ? Look.dim : .white)
                .lineLimit(1)
                .minimumScaleFactor(0.6)
                .onGeometryChange(for: Bool.self) {
                    $0.frame(in: .named(ProofingScreen.space)).maxY < ProofingScreen.barHeight
                } action: { isNumberAway = $0 }
            Verdict(reading: reading, isFound: box.isFound).font(.title2.weight(.semibold))
            Text("Should be \(whole(reading.range.lowerBound)) to \(whole(reading.range.upperBound)) °C")
                .foregroundStyle(Look.dim)
            lastSeen(reading.main)
        }
        .accessibilityElement(children: .combine)
    }

    /// Its name, with the colour of its line: the graph's legend.
    private func name(_ sensor: ProofingReading.Sensor) -> some View {
        HStack(spacing: 8) {
            Capsule().fill(sensor.id.colour).frame(width: 16, height: 4)
            Text(sensor.name).foregroundStyle(Look.dim)
        }
    }

    private func other(_ sensor: ProofingReading.Sensor) -> some View {
        HStack {
            VStack(alignment: .leading, spacing: 4) {
                name(sensor)
                lastSeen(sensor)
            }
            Spacer()
            if box.isFound, let celsius = sensor.celsius {
                Text(degrees(celsius)).font(.title2.weight(.semibold).monospacedDigit()).foregroundStyle(.white)
            } else {
                Text(silence(sensor, isFound: box.isFound)).foregroundStyle(Look.dim)
            }
        }
        .accessibilityElement(children: .combine)
    }

    /// To the second: one that is well is seen every few.
    @ViewBuilder private func lastSeen(_ sensor: ProofingReading.Sensor) -> some View {
        if let at = sensor.seenAt {
            let day: Date.FormatStyle.DateStyle = Calendar.current.isDateInToday(at) ? .omitted : .abbreviated
            Text("Last seen \(at.formatted(date: day, time: .standard))")
                .font(.subheadline.monospacedDigit())
                .foregroundStyle(Look.dim)
        }
    }

    // MARK: How it has gone

    private func history(_ reading: ProofingReading) -> some View {
        let lines = reading.lines(hours: hours).filter { $0.points.count > 1 }
        let marked = reading.marked(marks, hours: hours)
        return VStack(alignment: .leading, spacing: 12) {
            Picker("Time shown", selection: $hours) {
                ForEach([1, 3, 12], id: \.self) { Text("\($0) h").tag($0) }
            }
            .pickerStyle(.segmented)
            .labelsHidden()
            if lines.isEmpty {
                Text("The graph starts after a couple of minutes.").foregroundStyle(Look.dim)
            } else {
                right(reading.minutesRight(hours: hours))
                graph(lines, marked, reading.range, reading.scale(lines), reading.span(lines, marked))
                ForEach(marked) { during($0) }
            }
        }
        .padding()
        // Else the texts shrink to save height, with room to spare.
        .fixedSize(horizontal: false, vertical: true)
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    /// A mark's number, the same on the graph and in the list.
    private func badge(_ it: ProofingReading.Marked) -> some View {
        Text("\(it.id)").font(.caption2.weight(.bold).monospacedDigit()).foregroundStyle(.black)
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
                Text("\(clock(it.mark.from)) to \(clock(it.mark.to))")
                // Lines of their own: beside the times they are too wide for a small phone.
                if let summary = it.summary {
                    if it.isOver {
                        Text("\(degrees(summary.lowest)) to \(degrees(summary.highest)), \(change(summary.rise))")
                        Text(minutes(summary)).lineLimit(2)
                    } else {
                        Text("\(length(summary.right)) of \(length(summary.of)) in the green")
                    }
                } else if it.isOver {
                    Text("No readings then")
                }
            }
            .foregroundStyle(Look.dim)
        }
        .font(.subheadline.monospacedDigit())
        .lineLimit(1)
        .minimumScaleFactor(0.8)
        .accessibilityElement(children: .combine)
    }

    private func change(_ rise: Double) -> String {
        rise == 0 ? "ended as it began" : "\(rise > 0 ? "up" : "down") \(degrees(abs(rise)))"
    }

    /// "52 min in the green, 8 min too cold", without what there was none of.
    private func minutes(_ summary: ProofingReading.Summary) -> String {
        [(summary.right, "in the green"), (summary.cold, "too cold"), (summary.warm, "too warm")]
            .filter { $0.0 > 0 }.map { "\(length($0.0)) \($0.1)" }.joined(separator: ", ")
    }

    /// How long the box was in the green part of the graph.
    @ViewBuilder private func right(_ minutes: (right: Int, of: Int)) -> some View {
        if minutes.of > 0 {
            HStack(spacing: 8) {
                RoundedRectangle(cornerRadius: 3).fill(Look.right.opacity(0.5)).frame(width: 16, height: 12)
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
        // The marks' numbers stand above the graph: room for them under the readout.
        return VStack(alignment: .leading, spacing: marked.isEmpty ? 8 : 28) {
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
                ForEach(marked) { it in
                    ForEach(it.points) { point in
                        LineMark(x: .value("Time", point.at), y: .value("Temperature", point.celsius),
                                 series: .value("Run", "mark \(it.id) \(point.run)"))
                            .lineStyle(StrokeStyle(lineWidth: 4, lineCap: .round, lineJoin: .round))
                            .foregroundStyle(it.colour)
                            .accessibilityHidden(true)
                    }
                }
                // Where each began; one from before the graph has only its line in the list.
                ForEach(marked.filter { span.contains($0.mark.from) }) { it in
                    RuleMark(x: .value("Time", it.mark.from))
                        .foregroundStyle(it.colour)
                        .lineStyle(StrokeStyle(lineWidth: 1.5, dash: [4, 3]))
                        .annotation(position: .top, spacing: 2) { badge(it) }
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

    private func clock(_ at: Date) -> String { at.formatted(date: .omitted, time: .shortened) }
    private func length(_ minutes: Int) -> String {
        minutes < 60 ? "\(minutes) min" : "\(minutes / 60) h \(minutes % 60) min"
    }
    private func whole(_ celsius: Double) -> String { String(format: "%g", celsius) }
}

private func degrees(_ celsius: Double) -> String { String(format: "%.1f°", ProofingReading.shown(celsius)) }

private func silence(_ sensor: ProofingReading.Sensor, isFound: Bool) -> String {
    guard isFound else { return "Not in reach" }
    if sensor.isFaulty { return "Sensor fault" }
    return sensor.seenAt == nil ? "No reading yet" : "Silent"
}

/// Whether the main one is right, or why there is nothing to say of it.
private struct Verdict: View {
    let reading: ProofingReading
    let isFound: Bool

    var body: some View {
        switch isFound ? reading.state : nil {
        case .right: word("Just right", "checkmark.circle.fill", Look.right)
        case .cold: word("Too cold", "thermometer.snowflake", Look.cold)
        case .warm: word("Too warm", "thermometer.sun.fill", Look.warm)
        case nil: word(silence(reading.main, isFound: isFound), "exclamationmark.triangle.fill", Look.unsure)
        }
    }

    private func word(_ text: String, _ symbol: String, _ colour: Color) -> some View {
        HStack(spacing: 8) {
            Image(systemName: symbol).foregroundStyle(colour)
            Text(text).foregroundStyle(.white)
        }
    }
}

/// The view, scrolling: for where marks make it longer than the phone. Once
/// the large number is out of sight, a bar at the top has it.
public struct ProofingScreen: View {
    static let space = "proofing"
    static let barHeight: CGFloat = 48

    @ObservedObject var box: ProofingBox
    private let marks: [ProofingMark]
    @State private var isNumberAway = false

    public init(box: ProofingBox, marks: [ProofingMark] = []) {
        self.box = box
        self.marks = marks
    }

    public var body: some View {
        ScrollView { ProofingView(box: box, marks: marks, isNumberAway: $isNumberAway) }
            .coordinateSpace(.named(Self.space))
            .background(Look.paper)
            .overlay(alignment: .top) {
                if isNumberAway, let reading = box.reading { bar(reading).transition(.opacity) }
            }
            .animation(.easeOut(duration: 0.15), value: isNumberAway)
    }

    private func bar(_ reading: ProofingReading) -> some View {
        HStack(spacing: 14) {
            Text(box.isFound ? reading.main.celsius.map(degrees) ?? "–" : "–")
                .font(.system(.title, design: .rounded).weight(.bold).monospacedDigit())
                .foregroundStyle(.white)
            Spacer()
            Verdict(reading: reading, isFound: box.isFound).font(.headline)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .padding(.horizontal, 20)
        .frame(height: Self.barHeight)
        // Up under the clock too, or the page would show there above it.
        .background(Look.card, ignoresSafeAreaEdges: .top)
        .overlay(alignment: .bottom) { Rectangle().fill(Look.rule).frame(height: 1) }
        .accessibilityElement(children: .combine)
    }
}
