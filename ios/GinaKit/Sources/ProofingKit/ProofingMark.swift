import Foundation

/// Something that went on while the box was measured, to see on its graph: a
/// timer, say. The box doesn't know of any: whoever shows it brings them.
public struct ProofingMark: Equatable, Sendable {
    public let name: String
    public let from: Date
    /// When it was over, or will be.
    public let to: Date

    public init(name: String, from: Date, to: Date) {
        self.name = name
        self.from = from
        self.to = to
    }
}

extension ProofingReading {
    /// A mark, and how warm the box was meanwhile.
    struct Marked: Equatable, Identifiable {
        /// Its number on the graph and in the list, from 1.
        let id: Int
        /// Its place among all the marks, shown or not, for its colour: that
        /// stays the same whichever hours are shown.
        let place: Int
        let mark: ProofingMark
        /// It is over, and so summed up; else this is how it goes so far.
        let isOver: Bool
        /// nil without a reading in that time.
        let summary: Summary?
        /// Its stretch of the main one's line, in the hours shown.
        let points: [Point]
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
    /// One that is still on counts what there is of it.
    func marked(_ marks: [ProofingMark], hours: Int, now: Date = .now) -> [Marked] {
        guard let last = sensors.compactMap(\.points.last?.at).max() else { return [] }
        let start = last.addingTimeInterval(-Double(hours) * 3600)
        // Up to a minute after the newest reading: one just begun is on the graph.
        let shown = marks.sorted { ($0.from, $0.to, $0.name) < ($1.from, $1.to, $1.name) }.enumerated()
            .filter { $0.element.to >= start && $0.element.from <= last.addingTimeInterval(120) }
        let line = lines(hours: hours).first?.points ?? []
        return zip(1..., shown).map { number, it in
            let mark = it.element
            let during = main.points.filter { $0.at >= mark.from && $0.at < mark.to }.map(\.celsius)
            return Marked(id: number, place: it.offset, mark: mark,
                          isOver: mark.to <= now, summary: Summary(during, range: range),
                          // And the minute after it, or a line would break between two in a row.
                          points: line.filter { $0.at >= mark.from && $0.at < mark.to.addingTimeInterval(60) })
        }
    }
}
