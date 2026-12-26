import Foundation

/// Something that went on while the box was measured, to see on its graph: a
/// timer, say. The box doesn't know of any: whoever shows it brings them.
public struct ProofingMark: Equatable, Sendable {
    public let name: String
    public let from: Date
    /// When it was over, or will be.
    public let to: Date
    /// Goes on beside the others and isn't one of their row, as a starter is
    /// beside a dough: it goes by its letter, and colours the box's line only
    /// where none of the others does.
    public let isBeside: Bool

    public init(name: String, from: Date, to: Date, isBeside: Bool = false) {
        self.isBeside = isBeside
        self.name = name
        self.from = from
        self.to = to
    }
}

extension ProofingReading {
    /// A mark, and how warm the box was meanwhile.
    struct Marked: Equatable, Identifiable {
        /// Its number on the graph and in the list, from 1; below zero for one
        /// beside the others, which goes by its first letter.
        let id: Int
        var label: String { mark.isBeside ? String(mark.name.prefix(1)) : "\(id)" }
        /// Its place among all the marks, shown or not, for its colour: that
        /// stays the same whichever hours are shown.
        let place: Int
        let mark: ProofingMark
        /// It is over, and so summed up; else this is how it goes so far.
        let isOver: Bool
        /// nil without a reading in that time.
        let summary: Summary?
        /// How it went, for its bar.
        let spans: [Span]
        /// Its stretch of the main one's line, in the hours shown.
        let points: [Point]
    }

    /// Minutes in a row that were all right, or all too cold or too warm.
    struct Span: Equatable {
        let from: Date
        let to: Date
        let state: State
    }

    /// How it went minute by minute, as the numbers are shown. As on the line,
    /// a minute or two missed isn't a gap; a longer one has nothing.
    func spans(_ points: [Point]) -> [Span] {
        var spans: [Span] = []
        var run: Int?
        for point in points {
            let c = Self.shown(point.celsius)
            let state: State = c < range.lowerBound ? .cold : c > range.upperBound ? .warm : .right
            let end = point.at.addingTimeInterval(60)
            if let last = spans.last, run == point.run {
                spans[spans.count - 1] = Span(from: last.from, to: last.state == state ? end : point.at, state: last.state)
                if last.state != state { spans.append(Span(from: point.at, to: end, state: state)) }
            } else {
                spans.append(Span(from: point.at, to: end, state: state))
            }
            run = point.run
        }
        return spans
    }

    /// How warm the box was in a while, from its mean a minute.
    struct Summary: Equatable {
        let mean: Double
        let lowest: Double
        let highest: Double
        /// From its first minute to its last, below zero if it fell.
        let rise: Double
        /// Minutes in the range, below it and above it.
        let right: Int
        let cold: Int
        let warm: Int
        var of: Int { right + cold + warm }

        /// As they are shown, to a tenth: what is said here adds up with it.
        init?(_ celsius: [Double], range: ClosedRange<Double>) {
            let shown = celsius.map(ProofingReading.shown)
            guard let first = shown.first, let last = shown.last,
                  let lowest = shown.min(), let highest = shown.max() else { return nil }
            mean = celsius.reduce(0, +) / Double(celsius.count)
            (self.lowest, self.highest) = (lowest, highest)
            rise = ProofingReading.shown(last - first)
            cold = shown.filter { $0 < range.lowerBound }.count
            warm = shown.filter { $0 > range.upperBound }.count
            right = shown.count - cold - warm
        }
    }

    /// What the graph goes from and to in time. With marks there is room after
    /// the newest reading, or one just begun would be lost against the edge.
    func span(_ lines: [Line], _ marked: [Marked]) -> ClosedRange<Date> {
        let times = lines.flatMap(\.points).map(\.at)
        let from = times.min() ?? .now
        let to = times.max() ?? from
        guard let newest = marked.map(\.mark.from).max() else { return from...to }
        let end = max(to, newest)
        return from...end.addingTimeInterval(0.05 * end.timeIntervalSince(from))
    }

    /// The marks that touch the last so many hours, the first begun first.
    /// One that is still on counts what there is of it. The ones beside them
    /// come last, and take no number or colour from the others.
    func marked(_ marks: [ProofingMark], hours: Int, now: Date = .now) -> [Marked] {
        row(marks.filter { !$0.isBeside }, 1, hours: hours, now: now)
            + row(marks.filter(\.isBeside), -1, hours: hours, now: now)
    }

    private func row(_ marks: [ProofingMark], _ sign: Int, hours: Int, now: Date) -> [Marked] {
        guard let last = sensors.compactMap(\.points.last?.at).max() else { return [] }
        let start = last.addingTimeInterval(-Double(hours) * 3600)
        // Up to a minute after the newest reading: one just begun is on the graph.
        let shown = marks.sorted { ($0.from, $0.to, $0.name) < ($1.from, $1.to, $1.name) }.enumerated()
            .filter { $0.element.to >= start && $0.element.from <= last.addingTimeInterval(120) }
        let line = lines(hours: hours).first?.points ?? []
        return zip(1..., shown).map { number, it in
            let mark = it.element
            let during = main.points.filter { $0.at >= mark.from && $0.at < mark.to }
            return Marked(id: sign * number, place: it.offset, mark: mark,
                          isOver: mark.to <= now, summary: Summary(during.map(\.celsius), range: range),
                          spans: spans(during),
                          // And the minute after it, or a line would break between two in a row.
                          points: line.filter { $0.at >= mark.from && $0.at < mark.to.addingTimeInterval(60) })
        }
    }
}
