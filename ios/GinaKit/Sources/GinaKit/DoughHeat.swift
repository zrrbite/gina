import Foundation

/// How warm the dough is on its way into the fridge's cold or out of it. An
/// estimate: only the box is measured, and not the dough.
///
/// It nears what is around it fast at first and slower and slower. How fast was
/// worked out for a round tub of dough 18 cm across in still air (0.42 W/m K,
/// 2.9 kJ/kg K, 8 W/m² K at its surface), from 3° to 27°: half a kilo is at 25°
/// after 3 hours, one kilo after 5 and two after 8½.
struct DoughHeat: Codable, Equatable, Sendable {
    /// What it was then, and what it nears.
    let at: Date
    let celsius: Double
    let toward: Double
    /// In this time it goes 63 % of the way.
    let tauS: Double

    static let fridgeC = 3.0
    static let boxC = 27.0
    /// From here on it ferments as fast as the steps count on: the box's own range.
    static let warmC = 25.0
    /// From the fridge's cold to that.
    private static let taus = log((boxC - fridgeC) / (boxC - warmC))

    /// The minutes a dough of so many grams takes from the fridge's cold to 25°.
    static func warmMinutes(grams: Double) -> Double { 2 * 60 * pow(max(grams, 100) / 1000, 0.8) * taus }
    static func tauS(warmMinutes: Double) -> Double { warmMinutes * 60 / taus }

    func celsius(at now: Date) -> Double {
        toward + (celsius - toward) * exp(-max(0, now.timeIntervalSince(at)) / tauS)
    }

    /// When it is warm again; nil: it is, or won't be.
    func warmAt(from now: Date) -> Date? {
        guard toward > Self.warmC, celsius(at: now) < Self.warmC - 0.05 else { return nil }
        return at + tauS * log((toward - celsius) / (toward - Self.warmC))
    }

    /// Twice as slow for each 5° colder, as in BoxPace.
    private func pace(at now: Date) -> Double { min(1, pow(2, (celsius(at: now) - Self.warmC) / BoxPace.doublesC)) }

    /// How many minutes of a warm dough's fermentation it does in a while.
    func done(from: Date, to: Date) -> Double {
        var (at, sum) = (from, 0.0)
        // Slower than this it doesn't get in a fridge: days of it needn't be added up.
        while at < to {
            let step = min(at < from + 24 * 3600 ? 60 : 3600, to.timeIntervalSince(at))
            sum += pace(at: at + step / 2) * step / 60
            at += step
        }
        return sum
    }

    /// How much longer than so many minutes a step begun now takes, until the
    /// dough has done as much as a warm one. In whole five minutes.
    func extraMinutes(for minutes: Int, from now: Date) -> Int {
        guard toward > Self.warmC, warmAt(from: now) != nil else { return 0 }
        var (gone, done) = (0, 0.0)
        while done < Double(minutes), gone < 48 * 60 {
            done += pace(at: now + (Double(gone) + 0.5) * 60)
            gone += 1
        }
        return Int((Double(max(0, gone - minutes)) / 5).rounded()) * 5
    }
}

/// A bake that waits in the fridge, to go on later.
public struct Pause: Codable, Equatable, Sendable {
    public let at: Date
    /// The step it broke off, and what that had left with the dough warm; nil:
    /// it came between two steps.
    public let title: String?
    public let step: Int?
    public let minutesLeft: Int
}

extension [DateInterval] {
    /// How much of a time they take up.
    func seconds(within time: DateInterval) -> TimeInterval {
        reduce(0) { $0 + ($1.intersection(with: time)?.duration ?? 0) }
    }
}
