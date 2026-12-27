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
    /// One beside the others.
    static let beside = Color(red: 0.90, green: 0.88, blue: 0.82)
    static let rule = Color(red: 0.42, green: 0.38, blue: 0.35)
}

extension ProofingReading.Place {
    var colour: Color { self == .box ? Look.box : Look.other }
}

private extension ProofingReading.State? {
    /// Blue, green or red, and grey for one that is quiet.
    var colour: Color {
        switch self {
        case .cold: Look.cold
        case .right: Look.right
        case .warm: Look.warm
        case nil: Look.dim
        }
    }
}

extension ProofingReading.Marked {
    var colour: Color { mark.isBeside ? Look.beside : Look.marks[place % Look.marks.count] }
}

/// The app's one screen: the main temperature large with the other one small
/// beside it, whether that is right, what is on now, and how both have gone.
public struct ProofingView: View {
    @ObservedObject var box: ProofingBox
    private let marks: [ProofingMark]
    @Binding private var isNumberAway: Bool
    @State private var hours = 3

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
        VStack(alignment: .leading, spacing: 12) {
            if let reading = box.reading {
                figure(reading)
                running(reading)
                history(reading)
            } else {
                searching
            }
            Spacer(minLength: 0)
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 8)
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

    /// Well, it says so by its colour and a lit lamp; else in words too, and since when when the
    /// box has gone quiet.
    private func figure(_ reading: ProofingReading) -> some View {
        let state = box.isFound ? reading.state : nil
        return VStack(alignment: .leading, spacing: 4) {
            HStack(alignment: .lastTextBaseline, spacing: 12) {
                Text(state == nil ? "–" : degrees(reading.main.celsius ?? 0))
                    .font(.system(size: state == nil ? 48 : 80, weight: .bold, design: .rounded).monospacedDigit())
                    .foregroundStyle(state.colour)
                    .lineLimit(1)
                    .minimumScaleFactor(0.6)
                    .accessibilityLabel("\(reading.main.name) \(state == nil ? "" : degrees(reading.main.celsius ?? 0))")
                    .onGeometryChange(for: Bool.self) {
                        $0.frame(in: .named(pageSpace)).maxY < barHeight
                    } action: { isNumberAway = $0 }
                ForEach(reading.others) { other($0) }
                Spacer(minLength: 0)
                if state != nil { Lamp(isLit: state == .right, size: 26) }
            }
            if state != .right {
                HStack(alignment: .firstTextBaseline) {
                    Verdict(reading: reading, isFound: box.isFound).font(.title2.weight(.semibold))
                    Spacer()
                    if state == nil { lastSeen(reading.main) }
                }
                .lineLimit(1)
                .minimumScaleFactor(0.7)
            }
        }
        .accessibilityElement(children: .combine)
    }

    /// What is on now, and how long it has left: the bake's step, and what
    /// goes on beside it.
    @ViewBuilder private func running(_ reading: ProofingReading) -> some View {
        let on = reading.marked(marks, hours: hours).filter { !$0.isOver }
        if !on.isEmpty {
            VStack(spacing: 8) {
                ForEach(on) { it in
                    HStack(spacing: 10) {
                        MarkBadge(it: it)
                        Text(it.mark.name).font(.headline)
                        Spacer()
                        Text(timerInterval: min(it.mark.from, it.mark.to)...it.mark.to, countsDown: true)
                            .font(.system(.title, design: .rounded).weight(.bold).monospacedDigit())
                            .multilineTextAlignment(.trailing)
                    }
                    .accessibilityElement(children: .combine)
                }
            }
            .foregroundStyle(.white)
            .lineLimit(1)
            .padding(.horizontal, 16)
            .padding(.vertical, 9)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
        }
    }

    /// Small beside the large number, and on its line, with the colour it has
    /// on the graph. Only one that has gone
    /// quiet says since when.
    private func other(_ sensor: ProofingReading.Sensor) -> some View {
        VStack(alignment: .leading, spacing: 2) {
            HStack(spacing: 5) {
                Capsule().fill(sensor.id.colour).frame(width: 10, height: 3)
                Text(sensor.name)
            }
            .font(.footnote)
            if box.isFound, let celsius = sensor.celsius {
                Text(degrees(celsius)).font(.title3.weight(.medium).monospacedDigit())
            } else if box.isFound {
                Text(silence(sensor, isFound: true)).font(.footnote)
                if let at = sensor.seenAt {
                    Text("since \(at.formatted(date: .omitted, time: .shortened))").font(.footnote.monospacedDigit())
                }
            } else {
                Text("–").font(.title3) // the large one says why
            }
        }
        .foregroundStyle(Look.dim)
        .lineLimit(1)
        .fixedSize()
    }

    @ViewBuilder private func lastSeen(_ sensor: ProofingReading.Sensor) -> some View {
        if let at = sensor.seenAt {
            let day: Date.FormatStyle.DateStyle = Calendar.current.isDateInToday(at) ? .omitted : .abbreviated
            Text("Last seen \(at.formatted(date: day, time: .shortened))")
                .font(.subheadline.monospacedDigit())
                .foregroundStyle(Look.dim)
        }
    }

    // MARK: How it has gone

    private func history(_ reading: ProofingReading) -> some View {
        VStack(alignment: .leading, spacing: 12) {
            Picker("Time shown", selection: $hours) {
                ForEach([1, 3, 12], id: \.self) { Text("\($0) h").tag($0) }
            }
            .pickerStyle(.segmented)
            .labelsHidden()
            ProofingGraph(reading: reading, marks: marks, hours: hours)
        }
        .padding()
        // Else the texts shrink to save height, with room to spare.
        .fixedSize(horizontal: false, vertical: true)
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }
}

func whole(_ celsius: Double) -> String { String(format: "%g", celsius) }
func degrees(_ celsius: Double) -> String { String(format: "%.1f°", ProofingReading.shown(celsius)) }

func silence(_ sensor: ProofingReading.Sensor, isFound: Bool) -> String {
    guard isFound else { return "Not in reach" }
    if sensor.isFaulty { return "Sensor fault" }
    return sensor.seenAt == nil ? "No reading yet" : "Silent"
}

/// Lit green while the box is where it should be, dark while it isn't.
public struct Lamp: View {
    private let isLit: Bool
    private let size: CGFloat

    public init(isLit: Bool, size: CGFloat = 16) {
        self.isLit = isLit
        self.size = size
    }

    public var body: some View {
        Circle()
            .fill(isLit ? Look.right : Look.grid)
            .overlay { Circle().strokeBorder(isLit ? .clear : Look.rule, lineWidth: 1.5) }
            .frame(width: size, height: size)
            .shadow(color: isLit ? Look.right.opacity(0.9) : .clear, radius: size * 0.45)
            .accessibilityLabel(isLit ? "Just right" : "")
            .accessibilityHidden(!isLit)
    }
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

private let pageSpace = "proofing"
private let barHeight: CGFloat = 48

/// The view, scrolling: for where marks make it longer than the phone. Once
/// the large number is out of sight, a bar at the top has it. The footer comes
/// after it all.
public struct ProofingScreen<Footer: View>: View {
    @ObservedObject var box: ProofingBox
    private let marks: [ProofingMark]
    private let footer: Footer
    @State private var isNumberAway = false

    public init(box: ProofingBox, marks: [ProofingMark] = [], @ViewBuilder footer: () -> Footer) {
        self.box = box
        self.marks = marks
        self.footer = footer()
    }

    public var body: some View {
        ScrollView {
            VStack(spacing: 0) {
                ProofingView(box: box, marks: marks, isNumberAway: $isNumberAway)
                footer
            }
        }
        .coordinateSpace(.named(pageSpace))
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
                .foregroundStyle((box.isFound ? reading.state : nil).colour)
            Spacer()
            Verdict(reading: reading, isFound: box.isFound).font(.headline)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .padding(.horizontal, 20)
        .frame(height: barHeight)
        // Up under the clock too, or the page would show there above it.
        .background(Look.card, ignoresSafeAreaEdges: .top)
        .overlay(alignment: .bottom) { Rectangle().fill(Look.rule).frame(height: 1) }
        .accessibilityElement(children: .combine)
    }
}

extension ProofingScreen where Footer == EmptyView {
    public init(box: ProofingBox, marks: [ProofingMark] = []) {
        self.init(box: box, marks: marks) { EmptyView() }
    }
}
