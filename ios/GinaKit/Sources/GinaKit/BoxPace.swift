import Foundation

/// When a step is really over, going by the proofing box: later in one that is
/// colder than it should be, sooner in one that is warmer. In the box's own
/// range the step's time holds.
public struct BoxPace: Equatable, Sendable {
    public enum Box: Sendable { case cold, right, warm }

    public let readyAt: Date
    /// What that is on top of the time it has; under 0, it is over sooner.
    public let moreMinutes: Int
    /// How the box is now.
    public let box: Box
    /// Less than this says little, of a step this long.
    public let leastMinutes: Int

    /// Dough takes about twice as long for each 5° it is colder, and half as
    /// long for each 5° warmer. A rough guide: it is the box that is measured,
    /// and not the dough.
    static let doublesC = 5.0
    /// So many minutes must be known: the lid was open just now.
    static let leastKnown = 10
    /// What is still to come goes on as these last minutes did.
    static let recentS = 15 * 60.0

    /// How fast a dough goes at that warmth: 1 in the box's own range. Never more
    /// than twice as slow or fast: it is a guess by then.
    static func pace(_ celsius: Double, in box: BoxReadings) -> Double {
        let off = min(0, celsius - box.low) + max(0, celsius - box.high)
        return min(2, max(0.5, pow(2, off / doublesC)))
    }

    /// As the dough's own warmth says, and not the box.
    init(readyAt: Date, moreMinutes: Int, leastMinutes: Int) {
        (self.readyAt, self.moreMinutes, self.leastMinutes) = (readyAt, moreMinutes, leastMinutes)
        box = moreMinutes > 0 ? .cold : .warm
    }

    /// nil: nothing worth moving, or too little is known. `meant` is the time
    /// of the step in a box that is right; the timer may have been given another.
    public init?(_ readings: BoxReadings, timer: KitchenTimer, meant: Int, now: Date) {
        let known = readings.minutes.filter { $0.at >= timer.startedAt && $0.at <= now }
        let recent = known.filter { $0.at >= now.addingTimeInterval(-Self.recentS) }.map(\.celsius)
        guard known.count >= Self.leastKnown, !recent.isEmpty, !timer.isDone(at: now) else { return nil }
        func pace(_ celsius: Double) -> Double { Self.pace(celsius, in: readings) }
        let celsius = recent.reduce(0, +) / Double(recent.count)
        let gone = now.timeIntervalSince(timer.startedAt) / 60
        // A minute that isn't known counts as one in a box that is right.
        let done = gone + known.reduce(0) { $0 + pace($1.celsius) - 1 }
        let inAll = gone + max(0, Double(meant) - done) / pace(celsius)
        var more = Int(((inAll - Double(timer.minutes)) / 5).rounded()) * 5
        // An alarm can't be set for what has been.
        while timer.endsAt.addingTimeInterval(Double(more) * 60) < now.addingTimeInterval(60) { more += 5 }
        leastMinutes = max(5, meant / 12)
        guard abs(more) >= leastMinutes else { return nil }
        moreMinutes = more
        readyAt = timer.endsAt.addingTimeInterval(Double(more) * 60)
        box = celsius < readings.low ? .cold : celsius > readings.high ? .warm : .right
    }

    /// Whether this is news to someone who kept the alarm where it was when
    /// told of `kept` minutes.
    public func isNews(after kept: Int?) -> Bool {
        kept.map { abs(moreMinutes - $0) >= 2 * leastMinutes } ?? true
    }
}
