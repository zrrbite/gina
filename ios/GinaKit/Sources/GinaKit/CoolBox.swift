import Foundation

/// How much longer a step needs in a proofing box that is colder than it
/// should be. In the box's own range, and above it, the step's time holds.
public struct CoolBox: Equatable, Sendable {
    /// The box's mean since the step began.
    public let celsius: Double
    /// To give it on top of what it has.
    public let moreMinutes: Int

    /// Dough takes about twice as long for each 5° it is colder. A rough
    /// guide: it is the box that is measured, and not the dough.
    static let doublesC = 5.0
    /// Fewer minutes than this say little: the lid was open just now.
    static let leastMinutes = 10

    /// nil: nothing worth adding, or too little is known. `meant` is the time
    /// of the step in a box that is right; the timer may have been given more.
    public init?(_ box: BoxReadings, timer: KitchenTimer, meant: Int, now: Date) {
        let temps = box.minutes.filter { $0.at >= timer.startedAt && $0.at <= now }.map(\.celsius)
        guard temps.count >= Self.leastMinutes, !timer.isDone(at: now) else { return nil }
        let mean = temps.reduce(0, +) / Double(temps.count)
        // Never more than twice the time: it is a guess by then.
        let slower = min(2, pow(2, max(0, box.low - mean) / Self.doublesC))
        let more = Int(((Double(meant) * slower - Double(timer.minutes)) / 5).rounded()) * 5
        guard more >= max(5, meant / 12) else { return nil }
        celsius = mean
        moreMinutes = more
    }
}
