import Foundation

/// What a small straight-sided jar with a piece of the same dough says: so many
/// percent higher than when it was filled.
public struct JarReading: Codable, Equatable, Sendable {
    public let at: Date
    public let risen: Int
}

/// When the bulk is over: so long in a warm box, counted from when the starter
/// went in, and risen so much by then.
///
/// At first The Sourdough Journey's for a dough of 27° that goes into the fridge
/// afterwards, with 20 % starter. How the rise comes about over that time is a
/// guess that ends as they say it does, with 20 % an hour: slowly for long.
public struct BulkAim: Codable, Equatable, Sendable {
    public internal(set) var minutes = 330
    public internal(set) var risen = 30

    private static let curve = 3.7
    /// Less than this can't be told by looking at a jar.
    static let leastRisen = 3.0

    /// The percent it has risen after so many minutes of a warm dough's.
    func risen(after done: Double) -> Double { Double(risen) * pow(max(0, done) / Double(minutes), Self.curve) }
    /// And the other way round.
    func done(risen: Int) -> Double {
        Double(minutes) * pow(max(Self.leastRisen, Double(risen)) / Double(self.risen), 1 / Self.curve)
    }
}

/// How far the bulk fermentation is, and when it should be over. An estimate:
/// by the clock, the box's warmth, the fridge, and by the jar once it was read.
public struct BulkProgress: Equatable, Sendable {
    public let aim: BulkAim
    /// In minutes of a warm dough.
    public let done: Double
    /// Of that, what it did in the box, warm.
    public let warm: Int
    /// And what it did while it cooled down and warmed up, to five
    /// minutes. None once a jar was read: that has counted it all.
    public let cooling: Int
    public let warmingUp: Int
    /// What it goes by.
    public let jar: JarReading?
    /// If it waits in the fridge, as if it came out now. nil: it is over.
    public let readyAt: Date?

    public var isReady: Bool { done >= Double(aim.minutes) }
    public var share: Double { min(1, done / Double(aim.minutes)) }
    /// How much it should have risen by now, in percent.
    public var risen: Int { Int(aim.risen(after: done).rounded()) }
    /// Enough for a jar to tell anything.
    public var canRead: Bool { aim.risen(after: done) >= BulkAim.leastRisen }
    /// Where on the way the jar put it.
    public var jarShare: Double? { jar.map { min(1, aim.done(risen: $0.risen) / Double(aim.minutes)) } }

    /// `box`: its minutes with the dough in it. `out`: how the dough warms up,
    /// if it is or will be out of the fridge.
    init(from: Date, now: Date, aim: BulkAim, jar: JarReading?, track: DoughTrack, out: DoughHeat?, isPaused: Bool,
         box: BoxReadings?) {
        let begins = jar?.at ?? from
        let known = (box?.minutes ?? []).filter { $0.at >= begins && $0.at <= now }
        func pace(_ celsius: Double) -> Double { box.map { BoxPace.pace(celsius, in: $0) } ?? 1 }
        var (sum, cooling, warmingUp) = (jar.map { aim.done(risen: $0.risen) } ?? 0, 0.0, 0.0)
        for (heat, from, to) in track.parts(from: begins, to: now) {
            let minutes = known.filter { $0.at >= from && $0.at < to }
            guard let heat else {
                // A minute that isn't known counts as one in a box that is right.
                sum += to.timeIntervalSince(from) / 60 + minutes.reduce(0) { $0 + pace($1.celsius) - 1 }
                continue
            }
            let own = heat.done(from: from, to: to)
            sum += own
            if heat.toward < DoughHeat.warmC {
                cooling += own
            } else {
                warmingUp += heat.done(from: from, to: min(to, heat.warmAt(from: from) ?? from))
                sum += minutes.reduce(0) { $0 + heat.pace(at: $1.at, box: pace($1.celsius)) - heat.pace(at: $1.at) }
            }
        }
        func five(_ minutes: Double) -> Int { Int((minutes / 5).rounded()) * 5 }
        self.aim = aim
        self.jar = jar
        done = max(0, sum)
        warm = Int((done - cooling - warmingUp).rounded())
        self.cooling = jar == nil ? five(cooling) : 0
        self.warmingUp = jar == nil ? five(warmingUp) : 0
        let left = Double(aim.minutes) - done
        guard left > 0 else {
            readyAt = nil
            return
        }
        // What is still to come goes on as these last minutes did.
        let recent = isPaused ? [] : known.filter { $0.at >= now.addingTimeInterval(-BoxPace.recentS) }.map(\.celsius)
        let goesOn = recent.isEmpty ? 1 : pace(recent.reduce(0, +) / Double(recent.count))
        let minutes = out.map { Double($0.minutes(toDo: left, from: now, box: goesOn)) } ?? left / goesOn
        readyAt = now.addingTimeInterval(minutes * 60)
    }
}
