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
        /// The mean; nil without a reading in that time.
        let celsius: Double?
        /// Minutes in the range, and minutes there are readings of.
        let right: Int
        let of: Int
        /// Its stretch of the main one's line, in the hours shown.
        let points: [Point]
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
    func marked(_ marks: [ProofingMark], hours: Int) -> [Marked] {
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
                          celsius: during.isEmpty ? nil : during.reduce(0, +) / Double(during.count),
                          right: during.filter { range.contains(Self.shown($0)) }.count, of: during.count,
                          // And the minute after it, or a line would break between two in a row.
                          points: line.filter { $0.at >= mark.from && $0.at < mark.to.addingTimeInterval(60) })
        }
    }
}
