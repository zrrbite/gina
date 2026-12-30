import Foundation

/// A word to the phone's owner at some time.
public struct Reminder: Equatable, Sendable {
    public let id: String
    public let title: String
    public let text: String
    public let at: Date
}

/// The phone's notifications; a stand-in in the tests. `set` takes the place of
/// all that were set before.
@MainActor public protocol Reminders: AnyObject {
    func set(_ reminders: [Reminder]) async throws
}

/// A plan for a bread and one for a pizza, kept between visits.
@MainActor public final class PlanBook: ObservableObject {
    @Published public private(set) var plans: [PlanKind: Plan] = [:]
    /// Why there are no reminders, for the screen; nil when all is well.
    @Published public private(set) var trouble: String?

    private let file: URL
    private let reminders: Reminders
    private var told: [Reminder]?
    private var telling: Task<Void, Never>?

    /// One forgotten for this long is over.
    static let forgottenS = 3 * 3600.0

    public init(folder: URL, reminders: Reminders) {
        file = folder.appending(path: "plans.json")
        self.reminders = reminders
        if let data = try? Data(contentsOf: file), let saved = try? JSONDecoder().decode([Plan].self, from: data) {
            plans = Dictionary(saved.map { ($0.kind, $0) }) { $1 }
        }
    }

    /// Someone looks at it: unless it is on, it begins with the first time it can be ready.
    public func open(_ kind: PlanKind, book: TimerBook, now: Date = .now) {
        if plans[kind]?.isOn != true { put(.suggested(kind, like: plans[kind], book: book, now: now), now: now) }
    }

    public func adjust(_ kind: PlanKind, _ step: PlanStep, _ direction: Int, book: TimerBook, now: Date = .now) {
        change(kind, book, now) { $0.adjust(step, direction) }
    }

    public func move(_ kind: PlanKind, days: Int = 0, halfHours: Int = 0, book: TimerBook, now: Date = .now) {
        change(kind, book, now) {
            let day = Calendar.current.date(byAdding: .day, value: days, to: $0.readyAt) ?? $0.readyAt
            let at = day.addingTimeInterval(Double(halfHours) * 1800)
            if at > now { $0.readyAt = at }
        }
    }

    public func start(_ kind: PlanKind, book: TimerBook, now: Date = .now) {
        change(kind, book, now) { $0.start(now: now) }
    }

    public func stop(_ kind: PlanKind, now: Date = .now) {
        guard var plan = plans[kind] else { return }
        (plan.isOn, plan.began) = (false, [:])
        put(plan, now: now)
    }

    /// Done by hand, or not after all.
    public func tick(_ kind: PlanKind, _ step: PlanStep, now: Date = .now) {
        guard var plan = plans[kind], plan.isOn else { return }
        plan.tick(step, now: now)
        put(plan, now: now)
    }

    /// The timers changed, or the app came up.
    public func follow(_ book: TimerBook, now: Date = .now) {
        for (kind, plan) in plans where plan.isOn {
            var next = plan
            next.follow(book, now: now)
            if next.isPaused != true, now > max(next.ready(at: now), next.readyAt) + Self.forgottenS || next.isPaused != true && now > next.readyAt + 24 * 3600 {
                (next.isOn, next.began) = (false, [:])
            }
            if next != plan { put(next, now: now) }
        }
        tell(now: now)
    }

    private func change(_ kind: PlanKind, _ book: TimerBook, _ now: Date, _ how: (inout Plan) -> Void) {
        guard var plan = plans[kind] else { return }
        how(&plan)
        plan.follow(book, now: now)
        put(plan, now: now)
    }

    private func put(_ plan: Plan, now: Date) {
        plans[plan.kind] = plan
        try? FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try? JSONEncoder().encode(PlanKind.allCases.compactMap { plans[$0] }).write(to: file, options: .atomic)
        tell(now: now)
    }

    /// One after another, or an older list could be the last one set.
    private func tell(now: Date) {
        let list = PlanKind.allCases.flatMap { plans[$0]?.reminders(now: now) ?? [] }
        guard list != told, told != nil || !list.isEmpty else { return }
        told = list
        let before = telling
        telling = Task {
            await before?.value
            do {
                try await reminders.set(list)
                trouble = nil
            } catch {
                trouble = "No reminders: allow notifications in Settings → Apps → Gina."
            }
        }
    }

    /// For the tests: when all has been told.
    func settled() async { await telling?.value }
}
