import Charts
import GinaKit
import ProofingKit
import SwiftUI

/// Five stars to press; the same one again takes them back.
struct Stars: View {
    let stars: Int?
    let rate: (Int) -> Void

    var body: some View {
        HStack(spacing: 0) {
            ForEach(1...5, id: \.self) { n in
                Button { rate(n) } label: {
                    Image(systemName: n <= stars ?? 0 ? "star.fill" : "star")
                        .font(.title2)
                        .foregroundStyle(n <= stars ?? 0 ? Look.coffee : Look.ring)
                        .frame(width: 44, height: 44)
                        .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel(n == 1 ? "1 star" : "\(n) stars")
                .accessibilityAddTraits(n == stars ? .isSelected : [])
            }
        }
    }
}

/// Two bakes side by side: how warm the box was on one graph, and under it
/// what each was.
struct BakeCompare: View {
    let bakes: [BakeRecord]
    @State private var left: UUID?
    @State private var right: UUID?

    // Told apart by colour-blind eyes too, and neither is the green.
    private static let colours = (left: Color(red: 0.79, green: 0.51, blue: 0.22), right: Color(red: 0.36, green: 0.56, blue: 0.82))

    /// The newest two at first, the older one to the left.
    init(bakes: [BakeRecord]) {
        self.bakes = bakes
        _left = State(initialValue: bakes.dropFirst().first?.id)
        _right = State(initialValue: bakes.first?.id)
    }

    var body: some View {
        if let a = bakes.first(where: { $0.id == left }), let b = bakes.first(where: { $0.id == right }) {
            let both = BakeComparison(a, b)
            VStack(alignment: .leading, spacing: 18) {
                HStack(alignment: .top, spacing: 12) {
                    column(a, $left, but: b, Self.colours.left)
                    column(b, $right, but: a, Self.colours.right)
                }
                if both.left.isEmpty && both.right.isEmpty {
                    Text("No temperature data from the proofing box.").font(.subheadline).foregroundStyle(Look.dim)
                } else {
                    graph(both, a.box ?? b.box)
                }
                table(both)
            }
            .padding()
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
        }
    }

    /// Which bake it is, with its colour on the graph, to be changed for another.
    private func column(_ bake: BakeRecord, _ choice: Binding<UUID?>, but other: BakeRecord, _ colour: Color) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Capsule().fill(colour).frame(height: 4)
            Menu {
                Picker("Bake", selection: choice) {
                    ForEach(bakes.filter { $0.id != other.id }) { Text(day($0)).tag(Optional($0.id)) }
                }
            } label: {
                HStack(spacing: 4) {
                    Text(day(bake)).font(.headline).foregroundStyle(.white)
                    if bakes.count > 2 { Image(systemName: "chevron.up.chevron.down").font(.caption2).foregroundStyle(Look.dim) }
                }
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
            }
            .buttonStyle(.plain)
            .allowsHitTesting(bakes.count > 2) // not disabled: that would fade the day
            Text(bake.stars.map { String(repeating: "★", count: $0) + String(repeating: "☆", count: 5 - $0) } ?? "no stars yet")
                .font(.subheadline).foregroundStyle(bake.stars == nil ? Look.dim : Look.coffee)
                .accessibilityLabel(bake.stars.map { $0 == 1 ? "1 star" : "\($0) stars" } ?? "no stars yet")
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    private func day(_ bake: BakeRecord) -> String {
        "\(bake.fridgeAt.formatted(.dateTime.day().month(.abbreviated))), \(bake.fridgeAt.formatted(date: .omitted, time: .shortened))"
    }

    private func graph(_ both: BakeComparison, _ box: BoxReadings?) -> some View {
        let lines = (both.left + both.right).map(\.celsius)
        let low = ((lines + [box?.low].compactMap { $0 }).min() ?? 20) - 0.5
        // The top is the range's own, and higher only where a bake went over it.
        let top = box.map { ProofingReading.top(lines, over: $0.high) } ?? ((lines.max() ?? 30) + 0.5).rounded(.up)
        let scale = low.rounded(.down)...top
        return Chart {
            if let box {
                RectangleMark(yStart: .value("From", box.low), yEnd: .value("To", box.high))
                    .foregroundStyle(Look.on.opacity(0.14))
                    .accessibilityHidden(true)
            }
            line(both.left, "left", Self.colours.left)
            line(both.right, "right", Self.colours.right)
        }
        .chartYScale(domain: scale)
        .chartYAxis {
            AxisMarks(values: Array(Set([scale.lowerBound, box?.low, box?.high, scale.upperBound].compactMap { $0 }))) { mark in
                AxisGridLine().foregroundStyle(Look.thread)
                AxisValueLabel { Text("\(String(format: "%g", mark.as(Double.self) ?? 0))°").foregroundStyle(Look.dim) }
            }
        }
        .chartXAxis {
            AxisMarks(values: .automatic(desiredCount: 5)) { mark in
                AxisValueLabel { Text("\(String(format: "%g", mark.as(Double.self) ?? 0)) h").foregroundStyle(Look.dim) }
            }
        }
        .frame(height: 200)
        .accessibilityLabel("Temperature in the proofing box, both bakes")
    }

    @ChartContentBuilder private func line(_ points: [BakeComparison.Point], _ name: String, _ colour: Color) -> some ChartContent {
        ForEach(points) { point in
            LineMark(x: .value("Hours", point.hours), y: .value("Temperature", point.celsius),
                     series: .value("Bake", "\(name) \(point.run)"))
                .lineStyle(StrokeStyle(lineWidth: 2.5, lineCap: .round, lineJoin: .round))
                .foregroundStyle(colour)
        }
    }

    /// What differs stands out; what doesn't is quiet.
    private func table(_ both: BakeComparison) -> some View {
        VStack(spacing: 0) {
            ForEach(both.lines) { line in
                VStack(alignment: .leading, spacing: 1) {
                    Text(line.name).font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
                    HStack(spacing: 12) {
                        value(line.left, line.isSame)
                        value(line.right, line.isSame)
                    }
                }
                .padding(.vertical, 7)
                .overlay(alignment: .top) { Rectangle().fill(Look.thread).frame(height: 1) }
                .accessibilityElement(children: .combine)
            }
        }
    }

    private func value(_ text: String?, _ isSame: Bool) -> some View {
        Text(text ?? "–")
            .font(.title3.weight(isSame ? .regular : .semibold).monospacedDigit())
            .foregroundStyle(isSame || text == nil ? Look.dim : .white)
            .frame(maxWidth: .infinity, alignment: .leading)
    }
}
