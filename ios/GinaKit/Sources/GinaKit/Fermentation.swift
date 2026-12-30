import Foundation

/// The whole fermentation of a dough: from its first step, the preferment too,
/// until it goes into the oven. It runs by the clock alone: between two steps
/// with no timer set, and in the fridge, where the cold retards it and doesn't
/// stop it.
public struct Fermentation: Equatable, Sendable {
    public let from: Date
    /// The oven, or now.
    public let to: Date
    /// It is in the oven, or baked.
    public let isOver: Bool
    /// Of it, in the fridge: the pauses on the way and the cold retard.
    public let coldS: TimeInterval
    /// What it did in that time, in minutes of a warm dough's, to five. An
    /// estimate: fast at first, and slower as the dough nears the fridge's cold.
    public let coldWorth: Int

    public var wholeS: TimeInterval { to.timeIntervalSince(from) }
    public var warmS: TimeInterval { max(0, wholeS - coldS) }

    /// `cold`: when it was in the fridge. `dough`: how warm it was by then, if
    /// that was counted. `grams`: what it weighs, for one that wasn't.
    init(from: Date, to: Date, isOver: Bool, cold: [DateInterval], dough: DoughTrack?, grams: Double) {
        let whole = DateInterval(start: from, end: max(from, to))
        let spans = cold.compactMap { $0.intersection(with: whole) }
        let worth = spans.reduce(0.0) { sum, span in
            let before = dough?.heats.last { $0.at <= span.start }
            let tauS = before?.tauS ?? dough?.heats.last?.tauS
                ?? DoughHeat.tauS(warmMinutes: DoughHeat.warmMinutes(grams: grams))
            let heat = DoughHeat(at: span.start, celsius: dough?.celsius(at: span.start) ?? DoughHeat.boxC,
                                 toward: DoughHeat.fridgeC, tauS: tauS)
            return sum + heat.done(from: span.start, to: span.end)
        }
        self.from = whole.start
        self.to = whole.end
        self.isOver = isOver
        coldS = spans.reduce(0) { $0 + $1.duration }
        coldWorth = Int((worth / 5).rounded()) * 5
    }
}

extension BakeRecord {
    /// From its first step until the oven, or until now: it goes on in the
    /// fridge and out of it. nil: it has no steps to count from.
    public func fermentation(at now: Date) -> Fermentation? {
        guard let from = laps.first?.run.from else { return nil }
        let end = ovenAt ?? bakedAt
        let to = max(from, end ?? now)
        // The cold retard: until it came out, or is in there still.
        let retard = DateInterval(start: fridgeAt, end: max(fridgeAt, min(to, outAt ?? ovenAt ?? to)))
        // Flour, water, a fifth of starter and the salt.
        let grams = Double(flourG) * (1.22 + Double(waterPct) / 100)
        return Fermentation(from: from, to: to, isOver: end != nil, cold: (pauses ?? []) + [retard], dough: dough,
                            grams: grams)
    }
}
