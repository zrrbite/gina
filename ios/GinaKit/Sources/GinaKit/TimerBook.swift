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
    /// What went wrong last, for the screen; nil when all is well.
    @Published public var trouble: String?

    public static let recentsKept = 5

    /// For the kitchen display: a timer of one's own was started, a step of
    /// the bake among them, or taken away before its end.
    public var onStart: ((KitchenTimer) -> Void)?
    public var onRemove: ((KitchenTimer) -> Void)?

    private struct Saved: Codable {
        var timers: [KitchenTimer]
        var recents: [Recent]
        var bake: String
        var pizza: String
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

    /// Starts a step of the bake, or ends the bake with its last one.
    public func startStep(_ step: Bake.Step, now: Date = .now) async {
        var next = bake
        guard let title = next.start(step, now: now) else {
            bake = next
            return
        }
        guard let timer = await add(title: title, minutes: step.minutes, now: now) else { return }
        bake = next
        onStart?(timer)
    }

    /// Takes a timer away, or puts away one that has rung.
    public func remove(_ timer: KitchenTimer, now: Date = .now) {
        alarms.cancel(timer.id)
        timers.removeAll { $0.id == timer.id }
        if !timer.isDone(at: now) {
            bake.removed(title: timer.title, now: now)
            onRemove?(timer)
        }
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
            let saved = Saved(timers: timers, recents: recents, bake: bake.file, pizza: pizza.file)
            try JSONEncoder().encode(saved).write(to: file, options: .atomic)
        } catch {
            trouble = "Couldn't save: the timers will ring, but may be missing here next time."
        }
    }
}
