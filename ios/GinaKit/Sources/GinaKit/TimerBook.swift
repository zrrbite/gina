import Foundation

/// Why the phone wouldn't set an alarm.
public enum AlarmTrouble: Error, Equatable {
    case notAllowed
    case tooMany
    case other(String)

    var words: String {
        switch self {
        case .notAllowed: "Not started: Gina may not set alarms. Allow it in Settings → Apps → Gina."
        case .tooMany: "Not started: the phone has no room for more alarms."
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

    public func isDone(at now: Date) -> Bool { endsAt <= now }
}

public struct Recent: Codable, Equatable, Identifiable, Sendable {
    public let title: String
    public let minutes: Int
    public var id: String { "\(minutes) \(title)" }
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
    /// What was over by then is no longer of the graph: a bake went into the
    /// fridge, which has it in its record, or a new one began.
    @Published private(set) var graphFrom: Date? { didSet { save() } }
    /// The record of the bake in the fridge.
    public private(set) var kept: UUID?
    /// The timers put away or taken away, of the last two days, for the
    /// proofing box's graph.
    public private(set) var past: [TimerRun] = []
    /// What went wrong last, for the screen; nil when all is well.
    @Published public var trouble: String?

    public static let recentsKept = 5

    /// For the kitchen display: a timer of one's own was started, a step of
    /// the bake among them, or taken away before its end.
    public var onStart: ((KitchenTimer) -> Void)?
    public var onRemove: ((KitchenTimer) -> Void)?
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
        var past: [TimerRun]?
        var laps: [BakeRecord.Lap]?
        var kept: UUID?
        var graphFrom: Date?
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
            past = saved.past ?? []
            laps = saved.laps ?? []
            kept = saved.kept
            graphFrom = saved.graphFrom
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

    /// A timer from the kitchen display, to ring here at the same moment.
    public func ringToo(_ theirs: DisplayTimer) async {
        _ = await add(title: theirs.step, minutes: theirs.lengthS / 60, endsAt: theirs.ends)
    }

    /// Starts a step of the bake, or ends the bake with its last one. As on
    /// the console, one step at a time: the one before stops, so it can't ring
    /// under a later one, or with the dough in the fridge.
    public func startStep(_ step: Bake.Step, now: Date = .now) async {
        var next = bake
        guard let title = next.start(step, now: now) else {
            let folds = line(at: now).folds
            endLap(now: now)
            let record = BakeRecord(flourG: bake.flourG, waterPct: bake.waterPct, folds: folds,
                                    laps: bake.isUnderWay ? laps : [], fridgeAt: now)
            laps = []
            // One begun before there were records has no times to tell of.
            kept = record.laps.isEmpty ? nil : record.id
            stopStep(now: now)
            bake = next
            if !record.laps.isEmpty { onBaked?(record) }
            if record.laps.isEmpty { begun = [] } // of a bake that ended before
            fridge = folds
            graphFrom = now
            return
        }
        guard let timer = await add(title: title, minutes: step.minutes, now: now) else { return }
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
        BakeLine(bake: bake, timer: timers.first { $0.id == stepTimer }, begun: begun, fridge: fridge, now: now)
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
        graphFrom = now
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
            }
            stepTimer = nil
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
        // Taken away within a minute it was a slip, as on the display.
        if timer.isDone(at: now) || now.timeIntervalSince(timer.startedAt) >= 60 {
            past.append(TimerRun(title: timer.title, from: timer.startedAt, to: min(timer.endsAt, now)))
        }
        past.removeAll { now.timeIntervalSince($0.to) > 48 * 3600 }
        if !timer.isDone(at: now) { onRemove?(timer) }
        save()
    }

    /// When the app comes up: a bake forgotten in the fridge ends.
    public func wake(now: Date = .now) {
        let running = timers.contains { !$0.isDone(at: now) }
        bake.expire(running: running, now: now)
    }

    private func add(title: String, minutes: Int, now: Date) async -> KitchenTimer? {
        await add(title: title, minutes: minutes, endsAt: now.addingTimeInterval(Double(minutes) * 60))
    }

    private func add(title: String, minutes: Int, endsAt: Date) async -> KitchenTimer? {
        let timer = KitchenTimer(id: UUID(), title: title, minutes: minutes, endsAt: endsAt)
        do {
            try await alarms.ring(timer.id, title: title, at: timer.endsAt)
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
        do {
            try FileManager.default.createDirectory(at: file.deletingLastPathComponent(),
                                                    withIntermediateDirectories: true)
            let saved = Saved(timers: timers, recents: recents, bake: bake.file, pizza: pizza.file,
                              stepTimer: stepTimer, begun: begun, fridge: fridge, past: past,
                              laps: laps, kept: kept, graphFrom: graphFrom)
            try JSONEncoder().encode(saved).write(to: file, options: .atomic)
        } catch {
            trouble = "Couldn't save: the timers will ring, but may be missing here next time."
        }
    }
}
