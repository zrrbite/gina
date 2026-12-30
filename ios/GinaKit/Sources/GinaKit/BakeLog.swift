import Foundation

/// A bake that went into the fridge: what it was, and how warm the proofing
/// box was meanwhile.
public struct BakeRecord: Codable, Equatable, Identifiable, Sendable {
    /// A step of it, from its start to its end, or to when the next began.
    public struct Lap: Codable, Equatable, Sendable {
        public let step: Int
        public internal(set) var run: TimerRun

        public init(step: Int, run: TimerRun) {
            self.step = step
            self.run = run
        }
    }

    public let id: UUID
    public let flourG: Int
    public let waterPct: Int
    public let folds: Int
    public let laps: [Lap]
    public let fridgeAt: Date
    /// nil: the box hasn't been asked yet.
    public internal(set) var box: BoxReadings?
    /// When it waited in the fridge and then went on; nil: it never did.
    public let pauses: [DateInterval]?
    /// The box's minutes up to the last pause, until the rest are here.
    public internal(set) var early: BoxReadings?
    /// How warm the dough was, by the estimate; nil: it was never paused.
    public internal(set) var dough: DoughTrack?
    /// What a jar of the dough said in the bulk; nil: none was read.
    public internal(set) var jars: [JarReading]?
    /// How long the bulk was to be; nil: kept before that was known.
    public internal(set) var aim: BulkAim?
    /// How it came out, 1 to 5 stars; nil: not said.
    public internal(set) var stars: Int?
    /// What it is to be, as it was typed: "Rolls". nil: not said.
    public internal(set) var name: String?
    /// Out of the fridge, to be baked; nil: not yet, or kept before that was told.
    public internal(set) var outAt: Date?
    /// Into the oven.
    public internal(set) var ovenAt: Date?
    /// Out of the oven: it is baked.
    public internal(set) var bakedAt: Date?
    /// true: put away, with the rest untold. false: brought back to be told,
    /// however old it is.
    public internal(set) var isAway: Bool?

    public init(id: UUID = UUID(), flourG: Int, waterPct: Int, folds: Int, laps: [Lap], fridgeAt: Date,
                box: BoxReadings? = nil, stars: Int? = nil, pauses: [DateInterval]? = nil, early: BoxReadings? = nil) {
        self.pauses = pauses
        self.early = early
        self.stars = stars
        self.id = id
        self.flourG = flourG
        self.waterPct = waterPct
        self.folds = folds
        self.laps = laps
        self.fridgeAt = fridgeAt
        self.box = box
    }

    /// The bulk fermentation: from the dough's first step to the fridge. The
    /// preferment, the step before the dough, isn't of it.
    public var bulk: DateInterval? {
        laps.first { $0.step > 0 }.map { DateInterval(start: $0.run.from, end: max(fridgeAt, $0.run.from)) }
    }

    /// How long that was, without the pauses in the fridge.
    public var bulkS: TimeInterval? { bulk.map { $0.duration - pausedS } }
    /// How long the bulk waited in the fridge.
    public var pausedS: TimeInterval { bulk.map { (pauses ?? []).seconds(within: $0) } ?? 0 }
    /// How far it rose in the bulk, in minutes of a warm dough; nil: the clock tells.
    public var rise: DoughTrack.Rise? { bulk.flatMap { time in dough?.rise(from: time.start, to: time.end) } }
    /// What is known of the box.
    public var readings: BoxReadings? { box ?? early }

    /// From its first step, the preferment too, to the fridge.
    public var whole: DateInterval? {
        laps.first.map { DateInterval(start: $0.run.from, end: max(fridgeAt, $0.run.from)) }
    }

    /// How far the bulk had come when it went into the fridge, as the bake's page
    /// had it: from the first step on. nil: that wasn't counted yet.
    public var progress: BulkProgress? {
        guard let aim, let whole else { return nil }
        return BulkProgress(from: whole.start, now: whole.end, aim: aim, jar: jars?.last { $0.at <= whole.end },
                            track: dough ?? DoughTrack(), out: nil, isPaused: false, box: readings)
    }

    /// Where it is, after the bulk.
    public enum Stage: Equatable, Sendable { case fridge, out, oven, baked }

    public var stage: Stage { bakedAt != nil ? .baked : ovenAt != nil ? .oven : outAt != nil ? .out : .fridge }
    /// Since when it is there.
    public var stageAt: Date { bakedAt ?? ovenAt ?? outAt ?? fridgeAt }
    /// The cold retard: from the fridge's door closing to its opening. nil: it is in there still.
    public var coldS: TimeInterval? { (outAt ?? ovenAt).map { max(0, $0.timeIntervalSince(fridgeAt)) } }
    /// Out of the fridge until it went into the oven.
    public var outS: TimeInterval? {
        guard let outAt, let ovenAt else { return nil }
        return max(0, ovenAt.timeIntervalSince(outAt))
    }
    /// In the oven.
    public var ovenS: TimeInterval? {
        guard let ovenAt, let bakedAt else { return nil }
        return max(0, bakedAt.timeIntervalSince(ovenAt))
    }

    /// Something that happened in it.
    public struct Event: Equatable, Identifiable, Sendable {
        public enum What: Equatable, Sendable {
            case step(String)
            /// A fold that the fridge came before.
            case notDone(String)
            /// In the fridge, and then it went on.
            case pause
            /// The jar had risen so many percent.
            case jar(Int)
            /// A thermometer in the dough.
            case dough(Double)
            /// Into the fridge: the bulk is over. As long as the cold retard, once it is out.
            case over
            /// Out of the fridge, until the oven.
            case out
            /// Into the oven, until it is baked.
            case oven
            case baked
        }

        public let at: Date
        public let what: What
        /// How long it was; nil: a moment.
        public let minutes: Int?
        public var id: String { "\(at.timeIntervalSinceReferenceDate) \(what)" }

        public init(at: Date, what: What, minutes: Int?) {
            (self.at, self.what, self.minutes) = (at, what, minutes)
        }
    }

    /// All of it, one after another.
    public var events: [Event] {
        func minutes(_ from: Date, _ to: Date) -> Int { Int((to.timeIntervalSince(from) / 60).rounded()) }
        var all = laps.map { lap in
            let isCut = lap.step == BakeLine.fold && (Self.fold(lap.run.title) ?? 0) > folds
            return Event(at: lap.run.from, what: isCut ? .notDone(lap.run.title) : .step(lap.run.title),
                         minutes: minutes(lap.run.from, lap.run.to))
        }
        all += (pauses ?? []).map { Event(at: $0.start, what: .pause, minutes: minutes($0.start, $0.end)) }
        all += (jars ?? []).map { Event(at: $0.at, what: .jar($0.risen), minutes: nil) }
        all += (dough?.readings ?? []).map { Event(at: $0.at, what: .dough($0.celsius), minutes: nil) }
        // Those of one moment stay as they are here.
        return all.filter { $0.at <= fridgeAt }.enumerated().sorted { ($0.element.at, $0.offset) < ($1.element.at, $1.offset) }.map(\.element)
            + afterBulk
    }

    /// From the fridge on: the cold retard, out of it, the oven and baked, as far as it has come.
    public var afterBulk: [Event] {
        func minutes(_ seconds: TimeInterval?) -> Int? { seconds.map { Int(($0 / 60).rounded()) } }
        var all = [Event(at: fridgeAt, what: .over, minutes: minutes(coldS))]
        if let outAt { all.append(Event(at: outAt, what: .out, minutes: minutes(outS))) }
        if let ovenAt { all.append(Event(at: ovenAt, what: .oven, minutes: minutes(ovenS))) }
        if let bakedAt { all.append(Event(at: bakedAt, what: .baked, minutes: nil)) }
        return all
    }

    /// When each fold was done, by its number: its timer's end. The last one's
    /// may have been cut short by the fridge, and it isn't one then.
    public var foldsDone: [(number: Int, at: Date)] {
        laps.filter { $0.step == BakeLine.fold }.reduce(into: []) { found, lap in
            guard let number = Self.fold(lap.run.title), number <= folds else { return }
            found.removeAll { $0.number == number } // begun before a pause
            found.append((number, lap.run.to))
        }
    }
    private static func fold(_ title: String) -> Int? { title.split(separator: " ").last.flatMap { Int($0) } }

    /// The box through the bulk, without the preferment: how warm on average, and
    /// how much of it in the range, in percent. nil: that isn't known.
    public var boxInBulk: (celsius: Double, right: Int)? {
        guard let box = readings else { return nil }
        let minutes = box.minutes.filter { $0.at >= bulk?.start ?? .distantPast }.map(\.celsius)
        guard !minutes.isEmpty else { return nil }
        // To a tenth, as the box's own page judges it.
        let right = minutes.map { ($0 * 10).rounded() / 10 }.filter { $0 >= box.low && $0 <= box.high }.count
        return (minutes.reduce(0, +) / Double(minutes.count), Int((100 * Double(right) / Double(minutes.count)).rounded()))
    }
}

/// The proofing box's minutes in a bake, oldest first, and the range they
/// should have been in. None: the box had none for that time.
public struct BoxReadings: Codable, Equatable, Sendable {
    public struct Minute: Codable, Equatable, Sendable {
        public let at: Date
        public let celsius: Double

        public init(at: Date, celsius: Double) {
            self.at = at
            self.celsius = celsius
        }
    }

    public let low: Double
    public let high: Double
    public let minutes: [Minute]

    public init(low: Double, high: Double, minutes: [Minute]) {
        self.low = low
        self.high = high
        self.minutes = minutes
    }

    /// These and then the others', each minute once.
    func followed(by later: BoxReadings) -> BoxReadings {
        let last = minutes.last?.at ?? .distantPast
        return BoxReadings(low: later.low, high: later.high, minutes: minutes + later.minutes.filter { $0.at > last })
    }
}

/// The bakes that went into the fridge, kept until they are taken out.
@MainActor public final class BakeLog: ObservableObject {
    @Published public private(set) var bakes: [BakeRecord] = [] // newest first
    @Published public private(set) var trouble: String?

    /// How long the box's server keeps its minutes.
    static let boxKeepsS = 12.0 * 3600

    private let file: URL

    public init(folder: URL) {
        file = folder.appending(path: "bakes.json")
        do {
            bakes = try JSONDecoder().decode([BakeRecord].self, from: Data(contentsOf: file))
        } catch CocoaError.fileReadNoSuchFile {
            // The first bake makes it.
        } catch {
            trouble = "Couldn't read the earlier bakes: \(error.localizedDescription)"
        }
    }

    public func add(_ bake: BakeRecord) {
        bakes = ([bake] + bakes).sorted { $0.fridgeAt > $1.fridgeAt }
        save()
    }

    /// From the copy in the kitchen, the ones that aren't here.
    func takeBack(_ others: [BakeRecord]) {
        let missing = others.filter { bake in !bakes.contains { $0.id == bake.id } }
        guard !missing.isEmpty else { return }
        bakes = (bakes + missing).sorted { $0.fridgeAt > $1.fridgeAt }
        save()
    }

    public func remove(_ bake: BakeRecord) {
        bakes.removeAll { $0.id == bake.id }
        save()
    }

    /// How long one in the fridge is asked after by itself.
    static let waitsS = 4 * 86400.0
    /// And one that is baked, for its stars.
    static let bakedS = 6 * 3600.0

    /// The bakes that are yet to be baked, or just were: oldest first. They are
    /// no part of the bake under way, so there can be several, and another can begin.
    public func afterBulk(now: Date = .now) -> [BakeRecord] {
        bakes.filter { bake in
            if bake.isAway == true { return false }
            if let bakedAt = bake.bakedAt { return now.timeIntervalSince(bakedAt) < Self.bakedS }
            return bake.isAway == false || now.timeIntervalSince(bake.stageAt) < Self.waitsS
        }.reversed()
    }

    /// The next thing was done with it: out of the fridge, into the oven, out of
    /// the oven. Never before the last.
    public func moveOn(_ bake: BakeRecord, now: Date = .now) {
        guard let i = bakes.firstIndex(where: { $0.id == bake.id }) else { return }
        let at = max(now, bakes[i].stageAt)
        switch bakes[i].stage {
        case .fridge: bakes[i].outAt = at
        case .out: bakes[i].ovenAt = at
        case .oven: bakes[i].bakedAt = at
        case .baked: return
        }
        save()
    }

    /// It wasn't, after all.
    public func moveBack(_ bake: BakeRecord) {
        guard let i = bakes.firstIndex(where: { $0.id == bake.id }) else { return }
        switch bakes[i].stage {
        case .fridge: return
        case .out: bakes[i].outAt = nil
        case .oven: bakes[i].ovenAt = nil
        case .baked: bakes[i].bakedAt = nil
        }
        save()
    }

    /// Which dough it is, when two wait. Nothing typed takes the name away.
    public func name(_ bake: BakeRecord, _ typed: String) {
        guard let i = bakes.firstIndex(where: { $0.id == bake.id }) else { return }
        let name = String(typed.prefix(24))
        guard bakes[i].name ?? "" != name else { return }
        bakes[i].name = name.isEmpty ? nil : name
        save()
    }

    /// Off the page, as it is; or back on it, to be told the rest.
    public func put(_ bake: BakeRecord, away: Bool) {
        guard let i = bakes.firstIndex(where: { $0.id == bake.id }) else { return }
        bakes[i].isAway = away
        save()
    }

    /// The bake whose temperatures the box can still tell.
    public func waiting(now: Date = .now) -> BakeRecord? {
        bakes.first { $0.box == nil && $0.bulk != nil && now.timeIntervalSince($0.fridgeAt) < Self.boxKeepsS }
    }

    /// The same number again takes it back.
    public func rate(_ bake: BakeRecord, _ stars: Int) {
        guard let i = bakes.firstIndex(where: { $0.id == bake.id }), (1...5).contains(stars) else { return }
        bakes[i].stars = bakes[i].stars == stars ? nil : stars
        save()
    }

    public func keep(_ box: BoxReadings, for bake: BakeRecord) {
        guard let i = bakes.firstIndex(where: { $0.id == bake.id }) else { return }
        bakes[i].box = bakes[i].early?.followed(by: box) ?? box
        bakes[i].early = nil
        save()
    }

    private func save() {
        // A log that couldn't be read is left as it is, not written over.
        guard trouble == nil else { return }
        do {
            try FileManager.default.createDirectory(at: file.deletingLastPathComponent(),
                                                    withIntermediateDirectories: true)
            try JSONEncoder().encode(bakes).write(to: file, options: .atomic)
        } catch {
            trouble = "Couldn't save the bakes: \(error.localizedDescription)"
        }
    }
}
