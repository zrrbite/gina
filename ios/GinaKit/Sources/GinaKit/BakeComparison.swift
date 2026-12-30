import Foundation

/// Two bakes side by side: what each was, a line at a time, and how warm the
/// box was, counted from when their doughs were begun.
public struct BakeComparison: Equatable, Sendable {
    public struct Line: Equatable, Identifiable, Sendable {
        public let name: String
        /// nil: that bake doesn't have it.
        public let left: String?
        public let right: String?
        public var id: String { name }
        public var isSame: Bool { left == right }
    }

    /// A minute of the box, so many hours into the bake.
    public struct Point: Equatable, Identifiable, Sendable {
        public let hours: Double
        public let celsius: Double
        /// Counts the gaps before it: a line isn't drawn over one.
        public let run: Int
        public var id: Double { hours }
    }

    public let lines: [Line]
    public let left: [Point]
    public let right: [Point]

    public init(_ left: BakeRecord, _ right: BakeRecord) {
        (self.left, self.right) = (Self.curve(left), Self.curve(right))
        let (a, b) = (Self.facts(left), Self.facts(right))
        lines = (Self.names + Self.steps(left, right)).compactMap { name in
            a[name] == nil && b[name] == nil ? nil : Line(name: name, left: a[name], right: b[name])
        }
    }

    private static let names = ["BULK", "FRIDGE PAUSE", "RISEN AS IF WARM", "RISEN IN THE JAR", "COIL FOLDS", "BOX AVERAGE", "IN THE GREEN", "FLOUR", "WATER"]

    /// The steps of both in the bake's order, a fold that only one has too.
    private static func steps(_ left: BakeRecord, _ right: BakeRecord) -> [String] {
        var seen: Set<String> = []
        // The folds go by their numbers: 10 after 9.
        return (left.laps + right.laps)
            .sorted { ($0.step, $0.run.title.count, $0.run.title) < ($1.step, $1.run.title.count, $1.run.title) }
            .map(\.run.title).filter { seen.insert($0).inserted }
    }

    private static func facts(_ bake: BakeRecord) -> [String: String] {
        func length(_ s: TimeInterval) -> String { Kitchen.length(minutes: Int((s / 60).rounded())) }
        var facts = ["COIL FOLDS": "\(bake.folds)", "FLOUR": "\(bake.flourG) g", "WATER": "\(bake.waterPct) %"]
        facts["BULK"] = bake.bulkS.map(length)
        if bake.pausedS > 0 { facts["FRIDGE PAUSE"] = length(bake.pausedS) }
        if let progress = bake.progress {
            facts["RISEN AS IF WARM"] = "about " + Kitchen.length(minutes: Int((progress.done / 5).rounded()) * 5)
        } else if let rise = bake.rise { facts["RISEN AS IF WARM"] = "about " + Kitchen.length(minutes: rise.total) }
        if let jar = bake.jars?.last { facts["RISEN IN THE JAR"] = "\(jar.risen) %" }
        let minutes = Self.minutes(bake)
        if let box = bake.readings, !minutes.isEmpty {
            // To a tenth, as the box's own page judges it.
            let shown = minutes.map { ($0.celsius * 10).rounded() / 10 }
            facts["BOX AVERAGE"] = String(format: "%.1f°", minutes.map(\.celsius).reduce(0, +) / Double(shown.count))
            let right = shown.filter { $0 >= box.low && $0 <= box.high }.count
            facts["IN THE GREEN"] = "\(Int((100 * Double(right) / Double(shown.count)).rounded())) %"
        }
        // One step started twice over, after going back: all of its time.
        for (title, laps) in Dictionary(grouping: bake.laps, by: \.run.title) {
            facts[title] = length(laps.map { $0.run.to.timeIntervalSince($0.run.from) }.reduce(0, +))
        }
        return facts
    }

    /// The box's, without the preferment's: it isn't of the bulk that is compared.
    private static func minutes(_ bake: BakeRecord) -> [BoxReadings.Minute] {
        let from = bake.bulk?.start ?? .distantPast
        return (bake.readings?.minutes ?? []).filter { $0.at >= from }
    }

    private static func curve(_ bake: BakeRecord) -> [Point] {
        guard let begun = bake.bulk?.start else { return [] }
        var points: [Point] = []
        var last: Date?
        for minute in minutes(bake) {
            let isGap = last.map { minute.at.timeIntervalSince($0) > 180 } ?? false
            // A pause is a gap, and no longer than that: what comes after is beside the other's.
            let paused = (bake.pauses ?? []).seconds(within: DateInterval(start: begun, end: max(begun, minute.at)))
            points.append(Point(hours: (minute.at.timeIntervalSince(begun) - paused) / 3600, celsius: minute.celsius,
                                run: (points.last?.run ?? 0) + (isGap ? 1 : 0)))
            last = minute.at
        }
        return points
    }
}
