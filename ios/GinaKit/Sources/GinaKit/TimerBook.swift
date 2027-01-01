import Foundation

/// Why the phone wouldn't set an alarm.
public enum AlarmTrouble: Error, Equatable {
    case notAllowed
    case tooMany
    case other(String)

    var words: String {
        switch self {
        case .notAllowed: "Not started: Gina isn't allowed to set alarms. Turn them on in Settings → Apps → Gina."
        case .tooMany: "Not started: the phone has reached its alarm limit."
        case .other(let why): "Not started: \(why)"
        }
    }
}

/// What rings when a timer ends: the phone's own alarms, since an app that
/// isn't on the screen is asleep. A stand-in in the tests.
@MainActor public protocol Alarms: AnyObject {
    func ring(_ id: UUID, title: String, at date: Date) async throws
    func cancel(_ id: UUID)
}

public struct KitchenTimer: Codable, Equatable, Identifiable, Sendable {
    public let id: UUID
    public let title: String
    public let minutes: Int
    public let endsAt: Date
    /// What is done when it rings, if it is a leg of a route: "FEED".
    public var then: String? = nil

    /// Its title for the alarm, the lock screen and the widget: with what it
    /// runs toward. The title itself stays what the kitchen and the graph know.
    public var words: String { StepWords.leg(title, then: then) }

    public func isDone(at now: Date) -> Bool { endsAt <= now }
}

public struct Recent: Codable, Equatable, Identifiable, Sendable {
    public let title: String
    public let minutes: Int
    public var id: String { "\(minutes) \(title)" }
}

/// What rises or ferments beside the bake and is no part of it: each has one
/// timer of its own, counted from when it began.
public enum Loose: String, Codable, CaseIterable, Sendable {
    case starter = "STARTER"
    /// The dough, or later its balls: one after another they are of one pizza.
    case pizza = "PIZZA RISE"

    public var title: String { rawValue }
    var minutesAtFirst: Int { self == .starter ? 6 * 60 : 2 * 60 }
    /// What a stop on its way can be, the first as it is offered; or one's own words.
    public var actions: [String] {
        self == .starter ? ["FEED", "STIR", "INTO THE BOX"] : ["SHAPE THE BALLS", "INTO THE BOX", "OUT OF THE BOX"]
    }
    /// How its first row reads.
    var begun: String { self == .starter ? "FED" : "STARTED" }
    /// Rises with no more than this between them are of one dough; one that is
    /// over for longer has left the graph.
    var restS: Double { self == .starter ? 0 : 3 * 3600 }
}

/// A stop on the way of a loose timer: what is done there, and how long it is
/// given after that.
public struct Stop: Codable, Equatable, Identifiable, Sendable {
    public var id = UUID()
    public var action: String
    public var minutes: Int

    public init(action: String, minutes: Int) {
        self.action = action
        self.minutes = minutes
    }
}

/// A loose timer with stops, as a route: what is behind, what comes next and
/// when all of it is over.
public struct Route: Equatable, Sendable {
    public enum Place: Equatable, Sendable { case done, skipped, next, ahead, end }
    public struct Row: Equatable, Identifiable, Sendable {
        public let id: Int
        /// "FED", "FEED", or "READY" at its end.
        public let action: String
        public let at: Date
        public let place: Place
        /// What it is given after this, in minutes; nil at the end.
        public let minutes: Int?
    }

    public let rows: [Row]
    public let readyAt: Date
    /// The stop it has come to, with its leg rung: the next one waits for it.
    public let due: Stop?
    /// The leg after it can still be counted from when this one rang.
    public let canSkip: Bool
}

/// The timers, the recipes and what is kept of them between visits. A timer
/// is here only once its alarm is set.
@MainActor public final class TimerBook: ObservableObject {
    @Published public private(set) var timers: [KitchenTimer] = [] // soonest first
    @Published public private(set) var recents: [Recent] = [] // newest first
    @Published public var bake = Bake() { didSet { save() } }
    @Published public var pizza = Pizza() { didSet { save() } }
    /// The timer of the bake's step. Kept by its id: one of the kitchen's own
    /// bake that rings here as well has a step's title too.
    @Published private var stepTimer: UUID? { didSet { save() } }
    /// The steps started in this bake, in their order: one before them that is
    /// missing was skipped.
    @Published private var begun: [Int] = [] { didSet { save() } }
    /// The folds of a bake that went into the fridge, until the next begins.
    @Published private var fridge: Int? { didSet { save() } }
    /// The steps started in this bake and when, for its record.
    private var laps: [BakeRecord.Lap] = []
    /// Of the bake under way; one in the fridge has them in its record.
    public var steps: [TimerRun] { bake.isUnderWay ? laps.map(\.run) : [] }
    /// When the dough's first step began: the bulk fermentation counts from
    /// there, as in the bake's record. nil before it, and with no bake.
    public var bulkFrom: Date? { bake.isUnderWay ? laps.first { $0.step > 0 }?.run.from : nil }
    /// What the kitchen display baked by then is no longer of the graph: a bake
    /// went into the fridge here, or a new one began.
    @Published private(set) var graphFrom: Date? { didSet { save() } }
    /// The bake waits in the fridge: it goes on once the dough is out.
    @Published public private(set) var pause: Pause? { didSet { save() } }
    /// Its pauses that are over.
    private var pauses: [DateInterval] = []
    /// The dough since it first went into the cold; empty: it never did.
    @Published public private(set) var track = DoughTrack() { didSet { save() } }
    private var heat: DoughHeat? { track.heats.last }
    /// How warm the box was up to a pause: it forgets that in half a day.
    public private(set) var early: BoxReadings?
    private var earlyTo: Date?
    /// What the step was given when it began, if the dough was still cold.
    private var stepGiven: Int?
    /// And how much of that is its own, had the dough been warm.
    private var stepOwn: Int?
    /// How long a dough takes to warm up, by what it would be thought to take.
    @Published private var warmth = 1.0 { didSet { save() } }
    /// What a jar of the dough has said in this bake, oldest first.
    @Published public private(set) var jars: [JarReading] = [] { didSet { save() } }
    /// When a bulk is over: the last choice.
    @Published public private(set) var aim = BulkAim() { didSet { save() } }
    /// The record of the bake in the fridge.
    public private(set) var kept: UUID?
    /// What there is of a loose timer.
    private struct LooseState: Codable {
        var minutes: Int
        var timer: UUID?
        var runs: [TimerRun] = []
        var setAt: Date?
        /// What the leg that runs is meant to take in a box that is right.
        var meant: Int?
        /// The stops it is set with, for the next one too.
        var plan: [Stop]?
        /// Those of the one that runs, still to come.
        var ahead: [Stop]?
        /// And the ones behind it.
        var past: [Past]?
    }
    private struct Past: Codable {
        var action: String
        var at: Date
        var skipped: Bool
    }
    @Published private var loose: [Loose: LooseState] = [:] { didSet { save() } }
    private func state(_ kind: Loose) -> LooseState { loose[kind] ?? LooseState(minutes: kind.minutesAtFirst) }
    /// How long it is given: the last choice.
    public func minutes(of kind: Loose) -> Int { state(kind).minutes }
    /// Its timer, until it is put away. It is of no bake: it moves none on, and
    /// is in none's record.
    public func timer(of kind: Loose) -> KitchenTimer? { timers.first { $0.id == state(kind).timer } }
    /// When it rose, for the proofing box's graph: kept once its timer is away.
    /// A starter until the next one, a pizza until it must be eaten.
    public func runs(of kind: Loose, at now: Date) -> [TimerRun] {
        let runs = state(kind).runs
        guard kind.restS > 0, let last = runs.last else { return runs }
        return now.timeIntervalSince(last.to) < kind.restS ? runs : []
    }
    /// What went wrong last, for the screen; nil when all is well.
    @Published public var trouble: String?

    public static let recentsKept = 5

    /// For the kitchen display: a timer of one's own was started, a step of
    /// the bake among them, or taken away before its end.
    public var onStart: ((KitchenTimer) -> Void)?
    public var onRemove: ((KitchenTimer) -> Void)?
    /// For the plans: something here is another than it was.
    public var onChange: (() -> Void)?
    /// For the log of the bakes: one went into the fridge.
    public var onBaked: ((BakeRecord) -> Void)?

    private struct Saved: Codable {
        var timers: [KitchenTimer]
        var recents: [Recent]
        var bake: String
        var pizza: String
        var stepTimer: UUID?
        var begun: [Int]?
        var fridge: Int?
        var laps: [BakeRecord.Lap]?
        var kept: UUID?
        var graphFrom: Date?
        var loose: [String: LooseState]?
        var pause: Pause?
        var pauses: [DateInterval]?
        var heat: DoughHeat? // from before all of it was kept
        var track: DoughTrack?
        var early: BoxReadings?
        var earlyTo: Date?
        var stepGiven: Int?
        var stepOwn: Int?
        var warmth: Double?
        var jars: [JarReading]?
        var aim: BulkAim?
        // The starter's, from before there was another.
        var starterMinutes: Int?
        var starterTimer: UUID?
        var starterRun: TimerRun?
        var starterSetAt: Date?
    }

    private let file: URL
    private let alarms: Alarms
    private var isLoading = true

    public init(folder: URL, alarms: Alarms) {
        file = folder.appending(path: "gina.json")
        self.alarms = alarms
        if let data = try? Data(contentsOf: file), let saved = try? JSONDecoder().decode(Saved.self, from: data) {
            timers = saved.timers
            recents = saved.recents
            bake = Bake(file: saved.bake)
            pizza = Pizza(file: saved.pizza)
            stepTimer = saved.stepTimer
            begun = saved.begun ?? []
            fridge = saved.fridge
            laps = saved.laps ?? []
            kept = saved.kept
            graphFrom = saved.graphFrom
            pause = saved.pause
            pauses = saved.pauses ?? []
            track = saved.track ?? DoughTrack(heats: [saved.heat].compactMap { $0 })
            (early, earlyTo) = (saved.early, saved.earlyTo)
            (stepGiven, stepOwn) = (saved.stepGiven, saved.stepOwn)
            warmth = saved.warmth ?? 1
            jars = saved.jars ?? []
            aim = saved.aim ?? BulkAim()
            if let kept = saved.loose {
                for (name, state) in kept { if let kind = Loose(rawValue: name) { loose[kind] = state } }
            } else if let minutes = saved.starterMinutes {
                loose[.starter] = LooseState(minutes: minutes, timer: saved.starterTimer,
                                             runs: [saved.starterRun].compactMap { $0 }, setAt: saved.starterSetAt)
            }
        }
        isLoading = false
    }

    /// Starts a timer, if its alarm can be set: false, and why in `trouble`,
    /// if not.
    @discardableResult
    public func start(title typed: String, minutes: Int, now: Date = .now) async -> Bool {
        let title = Kitchen.title(typed)
        guard let timer = await add(title: title.isEmpty ? "TIMER" : title, minutes: minutes, now: now) else {
            return false
        }
        let recent = Recent(title: title.isEmpty ? "TIMER" : title, minutes: minutes)
        recents = Array(([recent] + recents.filter { $0 != recent }).prefix(Self.recentsKept))
        save()
        onStart?(timer)
        return true
    }

    public func adjust(_ kind: Loose, _ direction: Int) {
        var its = state(kind)
        its.minutes = Kitchen.adjust(minutes: its.minutes, by: direction)
        loose[kind] = its
    }

    /// Starts a loose timer, counted from when it began. Not one
    /// that would have rung by now, or a second one.
    public func start(_ kind: Loose, from: Date, now: Date = .now) async {
        let minutes = self.minutes(of: kind)
        guard self.timer(of: kind) == nil, from.addingTimeInterval(Double(minutes) * 60) > now,
              let timer = await add(title: kind.title, minutes: minutes, now: from, then: stops(of: kind).first?.action)
        else { return }
        var its = state(kind)
        (its.ahead, its.past, its.meant) = (its.plan, nil, minutes)
        let isSame = kind.restS > 0 && (its.runs.last.map { from.timeIntervalSince($0.to) < kind.restS } ?? false)
        its.runs = (isSame ? its.runs : []) + [timer.run]
        its.timer = timer.id
        its.setAt = now
        loose[kind] = its
        onStart?(timer)
    }

    // MARK: A route: stops on the way of a loose timer

    /// The stops it will be started with.
    public func stops(of kind: Loose) -> [Stop] { state(kind).plan ?? [] }

    public func setStops(_ stops: [Stop], of kind: Loose) {
        var its = state(kind)
        its.plan = stops.isEmpty ? nil : stops.map {
            var stop = $0
            stop.action = Self.action(stop.action, of: kind)
            stop.minutes = min(24 * 60, max(1, stop.minutes))
            return stop
        }
        loose[kind] = its
    }

    private static func action(_ typed: String, of kind: Loose) -> String {
        let action = Kitchen.title(typed)
        return action.isEmpty ? kind.actions[0] : action
    }

    /// The one that runs as a route; nil: it has no stops, and is a timer as ever.
    public func route(of kind: Loose, at now: Date) -> Route? {
        let its = state(kind)
        let (ahead, past) = (its.ahead ?? [], its.past ?? [])
        guard let timer = self.timer(of: kind), !(ahead.isEmpty && past.isEmpty) else { return nil }
        let first = its.runs.dropLast(past.count).last?.from ?? timer.startedAt
        var rows = [Route.Row(id: 0, action: kind.begun, at: first, place: .done, minutes: nil)]
        for one in past {
            rows.append(.init(id: rows.count, action: one.action, at: one.at, place: one.skipped ? .skipped : .done,
                              minutes: nil))
        }
        // One that is late is done now at the soonest.
        var at = max(timer.endsAt, ahead.isEmpty ? timer.endsAt : now)
        for (i, stop) in ahead.enumerated() {
            rows.append(.init(id: rows.count, action: stop.action, at: at, place: i == 0 ? .next : .ahead,
                              minutes: stop.minutes))
            at = at.addingTimeInterval(Double(stop.minutes) * 60)
        }
        rows.append(.init(id: rows.count, action: "READY", at: at, place: .end, minutes: nil))
        let due = timer.isDone(at: now) ? ahead.first : nil
        let canSkip = due.map { timer.endsAt.addingTimeInterval(Double($0.minutes) * 60) > now } ?? false
        return Route(rows: rows, readyAt: at, due: due, canSkip: canSkip)
    }

    /// When the levain that runs was last fed: at a stop on its way, or when it
    /// began. A stop that was skipped, or was for something else, fed nothing.
    public var fedAt: Date? {
        guard let timer = timer(of: .starter) else { return nil }
        let past = state(.starter).past ?? []
        let began = state(.starter).runs.dropLast(past.count).last?.from ?? timer.startedAt
        return past.last { !$0.skipped && $0.action == Loose.starter.actions[0] }?.at ?? began
    }

    /// When each running route is over, by its timer: for the widget.
    public func readyTimes(at now: Date) -> [UUID: Date] {
        var times: [UUID: Date] = [:]
        for kind in Loose.allCases {
            if let its = timer(of: kind), let way = route(of: kind, at: now) { times[its.id] = way.readyAt }
        }
        return times
    }

    /// It has come to its next stop: what is to be done there is done, now, and
    /// the leg after it starts, so being late moves the end. Before its leg has
    /// rung too: then that ends here. Skipped, the next leg counts from when
    /// this one rang, and the end stays where it was.
    public func arrive(_ kind: Loose, skip: Bool = false, now: Date = .now) async {
        guard let timer = self.timer(of: kind), var ahead = state(kind).ahead, !ahead.isEmpty,
              timer.isDone(at: now) || !skip else { return }
        let stop = ahead.removeFirst()
        let from = skip ? timer.endsAt : now
        guard from.addingTimeInterval(Double(stop.minutes) * 60) > now,
              let next = await add(title: kind.title, minutes: stop.minutes, now: from, then: ahead.first?.action)
        else { return }
        guard self.timer(of: kind) == timer else { return drop(next, now: now) } // taken away meanwhile
        var its = state(kind)
        if !timer.isDone(at: now) {
            its.runs = its.runs.dropLast() + [TimerRun(title: timer.title, from: timer.startedAt, to: max(timer.startedAt, now))]
        }
        its.runs += [next.run]
        its.timer = next.id
        its.ahead = ahead
        its.meant = stop.minutes
        its.past = (its.past ?? []) + [Past(action: stop.action, at: from, skipped: skip)]
        loose[kind] = its
        drop(timer, now: now)
        onStart?(next)
    }

    /// A stop on the way of one that runs already: its leg ends there, in so
    /// many minutes, and after the stop it is given `then`.
    public func addStop(to kind: Loose, in minutes: Int, action: String, then: Int, now: Date = .now) async {
        guard let timer = self.timer(of: kind), !timer.isDone(at: now), minutes > 0, then > 0 else { return }
        let gone = Int((now.timeIntervalSince(timer.startedAt) / 60).rounded(.up))
        let stop = Stop(action: Self.action(action, of: kind), minutes: then)
        guard await retime(timer, minutes: max(0, gone) + minutes, then: stop.action, now: now) else { return }
        var its = state(kind)
        its.ahead = [stop] + (its.ahead ?? [])
        its.meant = max(0, gone) + minutes
        loose[kind] = its
    }

    private func kind(of timer: KitchenTimer) -> Loose? { Loose.allCases.first { state($0).timer == timer.id } }

    /// A timer from the kitchen display, to ring here at the same moment.
    public func ringToo(_ theirs: DisplayTimer) async {
        _ = await add(title: theirs.step, minutes: theirs.lengthS / 60, endsAt: theirs.ends)
    }

    /// Starts a step of the bake, or ends the bake with its last one. As on
    /// the console, one step at a time: the one before stops, so it can't ring
    /// under a later one, or with the dough in the fridge. One that waits in the
    /// fridge is out by then, or stays there and was over when it went in.
    public func startStep(_ step: Bake.Step, now: Date = .now) async {
        var next = bake
        guard let title = next.start(step, now: now) else {
            let folds = line(at: now).folds
            let fridgeAt = pause?.at ?? now
            endLap(now: now)
            var record = BakeRecord(flourG: bake.flourG, waterPct: bake.waterPct, folds: folds,
                                    laps: bake.isUnderWay ? laps : [], fridgeAt: fridgeAt,
                                    pauses: pauses.isEmpty ? nil : pauses, early: early)
            if !track.isEmpty { record.dough = track }
            if !jars.isEmpty { record.jars = jars }
            record.aim = aim
            laps = []
            forgetPauses()
            // One begun before there were records has no times to tell of.
            kept = record.laps.isEmpty ? nil : record.id
            stopStep(now: now)
            bake = next
            if !record.laps.isEmpty { onBaked?(record) }
            if record.laps.isEmpty { begun = [] } // of a bake that ended before
            fridge = folds
            graphFrom = fridgeAt
            return
        }
        let waited = pause
        let warming = bake.isUnderWay ? outHeat(now: now) : nil
        let minutes = step.minutes + (warming?.extraMinutes(for: step.minutes, from: now) ?? 0)
        guard let timer = await add(title: title, minutes: minutes, now: now) else { return }
        guard pause == waited else { return drop(timer, now: now) } // taken out meanwhile
        if !bake.isUnderWay { forgetPauses() }
        endPause(now: now)
        (stepGiven, stepOwn) = minutes == step.minutes ? (nil, nil) : (minutes, step.minutes)
        begun = (bake.isUnderWay ? begun.filter { $0 < step.id } : []) + [step.id]
        fridge = nil
        if !bake.isUnderWay { graphFrom = now }
        endLap(now: now)
        laps = (bake.isUnderWay ? laps : []) + [.init(step: step.id, run: timer.run)]
        stopStep(now: now)
        bake = next
        stepTimer = timer.id
        onStart?(timer)
    }

    /// The bake's steps, one after another.
    public func line(at now: Date) -> BakeLine {
        BakeLine(bake: bake, timer: timers.first { $0.id == stepTimer }, begun: begun, fridge: fridge, pause: pause,
                 now: now)
    }

    // MARK: A pause in the fridge

    /// The dough goes into the fridge for a while, and the bake isn't over: the
    /// step under way keeps what it has left, and nothing rings.
    public func pauseBake(now: Date = .now) {
        let line = line(at: now)
        guard pause == nil, fridge == nil, bake.isUnderWay, line.isUnderWay else { return }
        let timer = timers.first { $0.id == stepTimer }
        endLap(now: now)
        if let timer, !timer.isDone(at: now) {
            // With the dough still cold from the last time, it had less to do than the clock says.
            let left = heat?.done(from: now, to: timer.endsAt) ?? timer.endsAt.timeIntervalSince(now) / 60
            pause = Pause(at: now, title: timer.title, step: bake.next?.id, minutesLeft: max(1, Int(left.rounded())))
        } else {
            if let timer { bake.ended(title: timer.title, at: timer.endsAt) }
            pause = Pause(at: now, title: nil, step: nil, minutesLeft: 0)
        }
        cool(from: now)
        (stepGiven, stepOwn) = (nil, nil)
        stopStep(now: now)
        save()
    }

    /// The dough is out of the fridge: the step it broke off goes on, with the
    /// time on top that the dough takes to warm up. After a whole step the next
    /// one starts, with that time too: a timer runs either way.
    public func takeOut(now: Date = .now) async {
        guard let waited = pause else { return }
        if let title = waited.title, let step = waited.step {
            let minutes = waited.minutesLeft + (outHeat(now: now)?.extraMinutes(for: waited.minutesLeft, from: now) ?? 0)
            guard let timer = await add(title: title, minutes: minutes, now: now) else { return }
            guard pause == waited else { return drop(timer, now: now) } // stopped, or taken out, meanwhile
            endPause(now: now)
            laps.append(.init(step: step, run: timer.run))
            (stepTimer, stepGiven, stepOwn) = (timer.id, minutes, waited.minutesLeft)
            bake.touch(now: now)
            onStart?(timer)
            save()
        } else if let next = bake.next {
            await startStep(next, now: now)
        }
    }

    /// The bake that went into the fridge as done wasn't: it has waited there
    /// since, and goes on from where it was. Its record is to be taken out of the log.
    @discardableResult
    public func reopen(_ record: BakeRecord, now: Date = .now) -> Bool {
        guard fridge != nil, !bake.isUnderWay, pause == nil, kept == record.id,
              let last = record.laps.last, let step = Bake.steps.first(where: { $0.id == last.step }) else { return false }
        // Cut short by the fridge, or over by then.
        let left = Double(step.minutes) - last.run.to.timeIntervalSince(last.run.from) / 60
        let isCut = abs(last.run.to.timeIntervalSince(record.fridgeAt)) < 1 && left >= 1
        // The folds by their number: one cut short isn't in the record's count.
        let isFold = step.id == BakeLine.fold
        let folds = isFold ? last.run.title.split(separator: " ").last.flatMap { Int($0) } ?? record.folds : record.folds
        for _ in 0..<folds { _ = bake.start(Bake.steps[BakeLine.fold], now: now) }
        if !isFold { _ = bake.start(step, now: now) }
        if !isCut { bake.ended(title: last.run.title, at: now) }
        laps = record.laps
        begun = laps.reduce(into: []) { begun, lap in begun = begun.filter { $0 < lap.step } + [lap.step] }
        pauses = record.pauses ?? []
        early = record.readings
        earlyTo = early == nil ? nil : record.fridgeAt
        track = record.dough ?? DoughTrack()
        track.heats.removeAll { $0.at >= record.fridgeAt }
        jars = record.jars ?? []
        cool(from: record.fridgeAt)
        pause = Pause(at: record.fridgeAt, title: isCut ? last.run.title : nil, step: isCut ? step.id : nil,
                      minutesLeft: isCut ? Int(left.rounded()) : 0)
        graphFrom = laps.first?.run.from
        (fridge, kept) = (nil, nil)
        save()
        return true
    }

    private func cool(from at: Date) {
        track.heats.append(DoughHeat(at: at, celsius: track.celsius(at: at), toward: DoughHeat.fridgeC,
                                     tauS: DoughHeat.tauS(warmMinutes: Double(warmMinutes))))
    }

    /// The dough as it warms up from now, or has since it was taken out.
    private func outHeat(now: Date) -> DoughHeat? {
        guard pause != nil else { return heat }
        return heat.map {
            DoughHeat(at: now, celsius: $0.celsius(at: now), toward: DoughHeat.boxC,
                      tauS: DoughHeat.tauS(warmMinutes: Double(warmMinutes)))
        }
    }

    private func endPause(now: Date) {
        guard let waited = pause else { return }
        if let warm = outHeat(now: now) { track.heats.append(warm) }
        pauses.append(DateInterval(start: waited.at, end: max(waited.at, now)))
        pause = nil
    }

    private func forgetPauses() {
        (pauses, early, earlyTo, stepGiven, stepOwn) = ([], nil, nil, nil, nil)
        track = DoughTrack()
        jars = []
        pause = nil
    }

    /// How long this dough takes from the fridge's 3° to 25°, by its weight or by
    /// what was said of an earlier one.
    public var warmMinutes: Int {
        min(24 * 60, max(30, Int((thoughtMinutes * warmth / 15).rounded()) * 15))
    }
    private var thoughtMinutes: Double {
        DoughHeat.warmMinutes(grams: bake.parts.compactMap { Double($0.grams) }.reduce(0, +))
    }

    public func adjustWarmth(_ direction: Int) {
        let now = warmMinutes, next = min(24 * 60, max(30, now + direction * 15))
        // Of a dough this heavy: a larger one takes longer still.
        warmth *= Double(next) / Double(now)
    }

    /// How warm the dough should be now, and when it is warm, once it is out of
    /// the fridge or if it came out now; nil: it is warm.
    public func warming(at now: Date) -> (celsius: Double, warmAt: Date)? {
        guard bake.isUnderWay, let heat = outHeat(now: now), let warmAt = heat.warmAt(from: now) else { return nil }
        return (heat.celsius(at: now), warmAt)
    }

    /// What a step of so many minutes gets on top if it starts now.
    public func extraMinutes(for minutes: Int, at now: Date) -> Int {
        bake.isUnderWay ? outHeat(now: now)?.extraMinutes(for: minutes, from: now) ?? 0 : 0
    }

    // MARK: How far the bulk is

    /// From the bake's first step on, which is when the starter goes in. By the
    /// clock alone if `byJar` is false, and with no box as if it were warm. nil: no bake.
    public func bulk(at now: Date, box: BoxReadings?, byJar: Bool = true) -> BulkProgress? {
        bulk(at: now, box: box, jar: byJar ? jars.last { $0.at <= now } : nil)
    }

    private func bulk(at now: Date, box: BoxReadings?, jar: JarReading?) -> BulkProgress? {
        guard bake.isUnderWay, let from = laps.first?.run.from, from <= now else { return nil }
        let fridge = pauses + (pause.map { [DateInterval(start: $0.at, end: max($0.at, now))] } ?? [])
        let range = box ?? early
        let known = range.map { BoxReadings(low: $0.low, high: $0.high, minutes: boxMinutes(box, from: from, without: fridge)) }
        return BulkProgress(from: from, now: now, aim: aim, jar: jar, track: track, out: outHeat(now: now),
                            isPaused: pause != nil, box: known)
    }

    /// Read again within this time, it is the same reading put right.
    private static let jarS = 10 * 60.0

    /// The reading that is being made.
    public func freshJar(at now: Date) -> JarReading? {
        jars.last.flatMap { now.timeIntervalSince($0.at) < Self.jarS ? $0 : nil }
    }

    /// What the jar should say now, by all that came before this reading.
    public func expectedInJar(at now: Date, box: BoxReadings?) -> Int? {
        let isFresh = freshJar(at: now) != nil
        return bulk(at: now, box: box, jar: isFresh ? jars.dropLast().last : jars.last)?.risen
    }

    /// More or less in the jar: from what it should say, at first.
    public func adjustJar(_ direction: Int, box: BoxReadings?, now: Date = .now) {
        guard let expected = expectedInJar(at: now, box: box) else { return }
        let fresh = freshJar(at: now)
        let risen = min(200, max(0, (fresh?.risen ?? expected / 2 * 2) + direction * 2))
        jars = (fresh == nil ? jars : jars.dropLast()) + [JarReading(at: fresh?.at ?? now, risen: risen)]
    }

    /// It wasn't read after all.
    public func forgetJar(now: Date = .now) {
        if freshJar(at: now) != nil { jars = jars.dropLast() }
    }

    public func adjustAim(minutes direction: Int) { aim.minutes = min(24 * 60, max(60, aim.minutes + direction * 15)) }
    public func adjustAim(risen direction: Int) { aim.risen = min(200, max(10, aim.risen + direction * 5)) }

    /// A thermometer in the dough: the estimate goes by it from here on, and so do
    /// the ones to come. No alarm moves by itself: see `pace`.
    public func measured(_ celsius: Double, now: Date = .now) {
        guard bake.isUnderWay, let tauS = track.measure(celsius, at: now) else { return }
        warmth = min(5, max(0.1, DoughHeat.warmMinutes(tauS: tauS) / thoughtMinutes))
    }

    /// When the step under way is really over, if the dough turned out warmer or
    /// colder than was thought when it began; nil: as it was given.
    public func pace(at now: Date) -> BoxPace? {
        guard pause == nil, let timer = timers.first(where: { $0.id == stepTimer }), !timer.isDone(at: now),
              let given = stepGiven, let own = stepOwn, let heat, heat.toward > DoughHeat.warmC else { return nil }
        let left = max(0, Double(own) - track.done(from: timer.startedAt, to: now))
        let inAll = now.timeIntervalSince(timer.startedAt) / 60 + Double(heat.minutes(toDo: left, from: now))
        var more = Int(((inAll - Double(given)) / 5).rounded()) * 5
        while timer.endsAt.addingTimeInterval(Double(more) * 60) < now.addingTimeInterval(60) { more += 5 }
        guard abs(more) >= 10 else { return nil }
        return BoxPace(readyAt: timer.endsAt.addingTimeInterval(Double(more) * 60), moreMinutes: more, leastMinutes: 10)
    }

    /// Moves its alarm there.
    public func follow(_ pace: BoxPace, now: Date = .now) async {
        guard let timer = timers.first(where: { $0.id == stepTimer }), let given = stepGiven else { return }
        await extend(timer, by: pace.moreMinutes, now: now)
        if stepTimer != timer.id, stepTimer != nil { stepGiven = given + pace.moreMinutes }
        save()
    }

    /// What the step under way was given: more than its own time after a pause.
    public func given(_ step: Bake.Step) -> Int { stepGiven ?? step.minutes }

    /// How long the bulk fermentation has been, without the time in the fridge.
    public func bulkS(at now: Date) -> TimeInterval? {
        guard let from = bulkFrom else { return nil }
        let time = DateInterval(start: from, end: max(from, pause?.at ?? now))
        return time.duration - pauses.seconds(within: time)
    }

    /// The whole fermentation of the bake under way: from its first step, the
    /// preferment too, until now. It goes on with no timer set, and in the fridge.
    public func fermentation(at now: Date) -> Fermentation? {
        guard bake.isUnderWay, let from = laps.first?.run.from, from <= now else { return nil }
        let cold = pauses + (pause.map { [DateInterval(start: $0.at, end: max($0.at, now))] } ?? [])
        let grams = bake.parts.compactMap { Double($0.grams) }.reduce(0, +)
        return Fermentation(from: from, to: now, isOver: false, cold: cold, dough: track.isEmpty ? nil : track,
                            grams: grams)
    }

    /// The time before a pause that the box is yet to be asked about, from the
    /// bake's first step on.
    public var boxWanted: DateInterval? {
        guard bake.isUnderWay, let from = laps.first?.run.from, let to = pause?.at ?? pauses.last?.start, to > max(from, earlyTo ?? from) else { return nil }
        return DateInterval(start: max(from, earlyTo ?? from), end: to)
    }

    public func keep(_ box: BoxReadings, for time: DateInterval) {
        guard boxWanted == time else { return }
        early = early?.followed(by: box) ?? box
        earlyTo = time.end
        save()
        objectWillChange.send()
    }

    /// The box's minutes from then on, with the ones before a pause that it has
    /// forgotten by now, and none while the dough was in the fridge.
    public func boxMinutes(_ box: BoxReadings?, from: Date, without fridge: [DateInterval]) -> [BoxReadings.Minute] {
        let last = early?.minutes.last?.at ?? .distantPast
        return ((early?.minutes ?? []) + (box?.minutes ?? []).filter { $0.at > last })
            .filter { minute in minute.at >= from && !fridge.contains { $0.contains(minute.at) } }
    }

    /// For the readings of the bake under way: when it was in the fridge.
    public var timesInFridge: [DateInterval] { pauses }

    /// The one under way has no record yet: every telling of it has this id.
    static let underWayID = UUID(uuidString: "00000000-0000-0000-0000-000000000001")!

    /// The bake under way, for the kitchen display's screen: as its record
    /// would be, with the box's minutes from before a pause, which the box
    /// forgets. The display asks the box for the rest itself.
    public func underWay(at now: Date) -> DoughNow {
        guard bake.isUnderWay, let last = laps.last else { return DoughNow(at: now, bake: nil, pausedAt: nil) }
        var record = BakeRecord(id: Self.underWayID, flourG: bake.flourG, waterPct: bake.waterPct,
                                folds: line(at: now).folds, laps: laps, fridgeAt: pause?.at ?? last.run.from,
                                pauses: pauses.isEmpty ? nil : pauses, early: early)
        if !track.isEmpty { record.dough = track }
        if !jars.isEmpty { record.jars = jars }
        record.aim = aim
        return DoughNow(at: now, bake: record, pausedAt: pause?.at)
    }

    /// Leaves out the step the bake has come to: the one after it is ready,
    /// and nothing starts by itself. The folds end with the fridge instead.
    public func skipStep(now: Date = .now) {
        let ready = line(at: now).rows.first { $0.place == .ready }
        guard let step = ready?.step, step.id < BakeLine.fold else { return }
        endLap(now: now)
        if !bake.isUnderWay { (begun, laps) = ([], []) }
        stopStep(now: now) // one that rang and wasn't put away
        bake.ended(title: step.name, at: now)
    }

    /// The one in the fridge is seen: back to the recipe.
    public func newBake(now: Date = .now) {
        (begun, fridge) = ([], nil)
        forgetPauses()
        graphFrom = now
    }

    /// The bake is given up, whatever it has come to: back to the recipe, as
    /// after the fridge, but nothing of it is kept.
    public func stopBake(now: Date = .now) {
        guard line(at: now).canStop else { return }
        stopStep(now: now)
        _ = bake.start(Bake.steps[Bake.steps.count - 1], now: now) // ends it, and leaves the recipe
        (laps, kept) = ([], nil)
        newBake(now: now)
    }

    /// Gives one that runs longer, or under 0 less. It is the same step still, counted from the
    /// same start; only its alarm is another.
    public func extend(_ timer: KitchenTimer, by minutes: Int, now: Date = .now) async {
        await retime(timer, minutes: timer.minutes + minutes, then: timer.then, now: now)
    }

    /// The same by one's own choice, and not as the box's warmth asks for: what
    /// it is meant to take is another from here on, so no offer takes it back.
    public func change(_ timer: KitchenTimer, by minutes: Int, now: Date = .now) async {
        let (isStep, kind) = (timer.id == stepTimer, kind(of: timer))
        guard await retime(timer, minutes: timer.minutes + minutes, then: timer.then, now: now) else { return }
        if isStep {
            stepOwn = stepOwn.map { max(1, $0 + minutes) }
            // On top of the step's own time, and not of what the box's warmth added.
            let own = laps.last.flatMap { lap in Bake.steps.first { $0.id == lap.step }?.minutes } ?? timer.minutes
            stepGiven = max(1, (stepGiven ?? own) + minutes)
        }
        if let kind {
            var its = state(kind)
            its.meant = max(1, (its.meant ?? its.minutes) + minutes)
            loose[kind] = its
        }
        save()
    }

    /// What the leg that runs is meant to take, in a box that is right.
    public func meant(_ kind: Loose) -> Int { state(kind).meant ?? state(kind).minutes }

    /// Whether it can be given so much longer, or less: it runs, and would still.
    public func canExtend(_ timer: KitchenTimer, by minutes: Int, now: Date) -> Bool {
        minutes != 0 && timers.contains(timer) && !timer.isDone(at: now)
            && timer.endsAt.addingTimeInterval(Double(minutes) * 60) > now
    }

    /// How much a press of - or + changes one that runs: as when it was set.
    public static func step(_ timer: KitchenTimer, _ direction: Int) -> Int {
        Kitchen.adjust(minutes: timer.minutes, by: direction) - timer.minutes
    }

    @discardableResult
    private func retime(_ timer: KitchenTimer, minutes: Int, then: String?, now: Date) async -> Bool {
        guard timers.contains(timer), !timer.isDone(at: now),
              timer.startedAt.addingTimeInterval(Double(minutes) * 60) > now,
              let longer = await add(title: timer.title, minutes: minutes, now: timer.startedAt, then: then)
        else { return false }
        guard timers.contains(timer) else { // taken away meanwhile
            drop(longer, now: now)
            return false
        }
        if timer.id == stepTimer {
            stepTimer = longer.id
            if laps.last?.run == timer.run { laps[laps.count - 1].run = longer.run }
        }
        if let kind = self.kind(of: timer) {
            var its = state(kind)
            its.timer = longer.id
            its.runs = its.runs.dropLast() + [longer.run]
            loose[kind] = its
        }
        drop(timer, now: now)
        onStart?(longer)
        return true
    }

    /// Takes a timer away, or puts away one that has rung.
    public func remove(_ timer: KitchenTimer, now: Date = .now) {
        if timer.id == stepTimer {
            if timer.isDone(at: now) {
                // Not one that was forgotten: that bake is over.
                if bake.isUnderWay { bake.ended(title: timer.title, at: timer.endsAt) }
            } else {
                bake.removed(title: timer.title, now: now)
                begun = begun.dropLast()
                laps = laps.dropLast()
                // And what it had done before a pause.
                while let last = laps.last?.run, last.title == timer.title, pauses.contains(where: { $0.start == last.to }) {
                    laps = laps.dropLast()
                }
            }
            (stepTimer, stepGiven, stepOwn) = (nil, nil, nil)
        }
        if let kind = self.kind(of: timer) {
            var its = state(kind)
            its.timer = nil
            (its.ahead, its.past, its.meant) = (nil, nil, nil)
            if !timer.isDone(at: now) {
                // Taken away within a minute it was a slip.
                let isSlip = its.setAt.map { now.timeIntervalSince($0) < 60 } ?? false
                let run = TimerRun(title: timer.title, from: timer.startedAt, to: max(timer.startedAt, now))
                its.runs = its.runs.dropLast() + (isSlip ? [] : [run])
            }
            loose[kind] = its
        }
        drop(timer, now: now)
    }

    /// The step under way ends here, unless it has rung.
    private func endLap(now: Date) {
        guard let last = laps.last?.run, last.to > now else { return }
        laps[laps.count - 1].run = TimerRun(title: last.title, from: last.from, to: max(last.from, now))
    }

    /// The step's timer goes, and what it counted stays: a fold done early is
    /// a fold.
    private func stopStep(now: Date) {
        if let timer = timers.first(where: { $0.id == stepTimer }) { drop(timer, now: now) }
        stepTimer = nil
    }

    private func drop(_ timer: KitchenTimer, now: Date) {
        alarms.cancel(timer.id)
        timers.removeAll { $0.id == timer.id }
        if !timer.isDone(at: now) { onRemove?(timer) }
        save()
    }

    /// When the app comes up: a bake of which only steps were left out, long ago,
    /// is forgotten. One with a step begun never is, with no timer set and however
    /// long: its dough ferments on, until it goes into the fridge or is stopped.
    public func wake(now: Date = .now) {
        let running = timers.contains { kind(of: $0) == nil && !$0.isDone(at: now) }
        bake.expire(running: running || pause != nil || (bake.isUnderWay && !laps.isEmpty), now: now)
    }

    private func add(title: String, minutes: Int, now: Date, then: String? = nil) async -> KitchenTimer? {
        await add(title: title, minutes: minutes, endsAt: now.addingTimeInterval(Double(minutes) * 60), then: then)
    }

    private func add(title: String, minutes: Int, endsAt: Date, then: String? = nil) async -> KitchenTimer? {
        let timer = KitchenTimer(id: UUID(), title: title, minutes: minutes, endsAt: endsAt, then: then)
        do {
            try await alarms.ring(timer.id, title: timer.words, at: timer.endsAt)
        } catch {
            trouble = ((error as? AlarmTrouble) ?? .other(error.localizedDescription)).words
            return nil
        }
        trouble = nil
        timers = (timers + [timer]).sorted { $0.endsAt < $1.endsAt }
        save()
        return timer
    }

    private func save() {
        guard !isLoading else { return }
        defer { onChange?() }
        do {
            try FileManager.default.createDirectory(at: file.deletingLastPathComponent(),
                                                    withIntermediateDirectories: true)
            let saved = Saved(timers: timers, recents: recents, bake: bake.file, pizza: pizza.file,
                              stepTimer: stepTimer, begun: begun, fridge: fridge,
                              laps: laps, kept: kept, graphFrom: graphFrom,
                              loose: Dictionary(uniqueKeysWithValues: loose.map { ($0.key.rawValue, $0.value) }),
                              pause: pause, pauses: pauses, track: track, early: early, earlyTo: earlyTo,
                              stepGiven: stepGiven, stepOwn: stepOwn, warmth: warmth, jars: jars, aim: aim)
            try JSONEncoder().encode(saved).write(to: file, options: .atomic)
        } catch {
            trouble = "Couldn't save the timers. The alarms still work, but the timers may be missing here next time."
        }
    }
}
