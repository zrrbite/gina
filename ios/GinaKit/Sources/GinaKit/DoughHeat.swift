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
    static func warmMinutes(tauS: Double) -> Double { tauS / 60 * taus }

    func celsius(at now: Date) -> Double {
        toward + (celsius - toward) * exp(-max(0, now.timeIntervalSince(at)) / tauS)
    }

    /// When it is warm again; nil: it is, or won't be.
    func warmAt(from now: Date) -> Date? {
        guard toward > Self.warmC, celsius(at: now) < Self.warmC - 0.05 else { return nil }
        return at + tauS * log((toward - celsius) / (toward - Self.warmC))
    }

    /// Twice as slow for each 5° colder, as in BoxPace.
    func pace(at now: Date) -> Double { min(1, pow(2, (celsius(at: now) - Self.warmC) / BoxPace.doublesC)) }

    /// In a box that is itself so slow or fast: that tells once the dough is warm.
    func pace(at now: Date, box: Double) -> Double {
        let own = pace(at: now)
        return own < 1 ? min(own, box) : box
    }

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
        return Int((Double(max(0, self.minutes(toDo: Double(minutes), from: now) - minutes)) / 5).rounded()) * 5
    }

    /// The clock's minutes until it has done so many of a warm dough's.
    func minutes(toDo minutes: Double, from now: Date, box: Double = 1) -> Int {
        var (gone, done) = (0, 0.0)
        while done < minutes, gone < 48 * 60 {
            done += pace(at: now + (Double(gone) + 0.5) * 60, box: box)
            gone += 1
        }
        return gone
    }
}

/// A dough since it first went into the cold: how warm it was all the way, by
/// the estimate and by what a thermometer said of it.
public struct DoughTrack: Codable, Equatable, Sendable {
    public struct Reading: Codable, Equatable, Identifiable, Sendable {
        public let at: Date
        public let celsius: Double
        public var id: Date { at }
    }

    /// Into the cold, out of it, and so on: each until the next begins.
    var heats: [DoughHeat] = []
    public internal(set) var readings: [Reading] = []

    /// Of a dough that never was in the cold.
    public static let none = DoughTrack()
    public var isEmpty: Bool { heats.isEmpty }
    /// When it first went into the cold.
    public var from: Date? { heats.first?.at }

    /// Before that it was as warm as the box.
    public func celsius(at now: Date) -> Double {
        heats.last { $0.at <= now }?.celsius(at: now) ?? DoughHeat.boxC
    }

    /// What it has risen, in minutes of a warm dough.
    public struct Rise: Equatable, Sendable {
        /// By the clock: it was warm.
        public let warm: Int
        /// By the estimate, to five minutes.
        public let cooling: Int
        public let warmingUp: Int
        public var total: Int { warm + cooling + warmingUp }
    }

    public func rise(from: Date, to: Date) -> Rise {
        var (warm, cooling, warmingUp) = (0.0, 0.0, 0.0)
        for (heat, from, to) in parts(from: from, to: to) {
            guard let heat else { warm += to.timeIntervalSince(from) / 60; continue }
            if heat.toward < DoughHeat.warmC {
                cooling += heat.done(from: from, to: to)
            } else {
                let isWarmAt = min(to, heat.warmAt(from: from) ?? from)
                warmingUp += heat.done(from: from, to: isWarmAt)
                warm += to.timeIntervalSince(isWarmAt) / 60
            }
        }
        func five(_ minutes: Double) -> Int { Int((minutes / 5).rounded()) * 5 }
        return Rise(warm: Int(warm.rounded()), cooling: five(cooling), warmingUp: five(warmingUp))
    }

    /// The minutes of a warm dough's fermentation in a while.
    func done(from: Date, to: Date) -> Double {
        parts(from: from, to: to).reduce(0) { $0 + ($1.0?.done(from: $1.1, to: $1.2) ?? $1.2.timeIntervalSince($1.1) / 60) }
    }

    func parts(from: Date, to: Date) -> [(DoughHeat?, Date, Date)] {
        let starts: [(DoughHeat?, Date)] = [(nil, .distantPast)] + heats.map { ($0, $0.at) }
        return starts.indices.compactMap { i in
            let begins = max(from, starts[i].1), ends = min(to, i + 1 < starts.count ? starts[i + 1].1 : to)
            return begins < ends ? (starts[i].0, begins, ends) : nil
        }
    }

    /// A thermometer in the dough says so. Well on its way it tells how fast the
    /// dough goes, and what came before is put right as well; else the dough goes on
    /// from there. The time it goes by, if it is of one that warms up: the next
    /// dough will be like it.
    mutating func measure(_ celsius: Double, at now: Date) -> Double? {
        guard let last = heats.last, now >= last.at else { return nil }
        readings.append(Reading(at: now, celsius: celsius))
        let isWarming = last.toward > DoughHeat.warmC
        let gone = now.timeIntervalSince(last.at), way = last.toward - last.celsius
        let left = way == 0 ? 1 : (last.toward - celsius) / way
        // Near the end a tenth of a degree would say hours. And it isn't known how cold the fridge is.
        if abs(way) >= 5, gone >= 20 * 60, left < 0.95, left > (isWarming ? 0.1 : 0.25) {
            let tauS = min(12 * 3600, max(15 * 60, -gone / log(left)))
            heats[heats.count - 1] = DoughHeat(at: last.at, celsius: last.celsius, toward: last.toward, tauS: tauS)
            return isWarming ? tauS : nil
        }
        heats.append(DoughHeat(at: now, celsius: celsius, toward: last.toward, tauS: last.tauS))
        return nil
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
