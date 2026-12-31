import Foundation

public enum PlanKind: String, Codable, CaseIterable, Sendable { case bread, pizza }

public enum PlanStep: String, Codable, Sendable {
    case starter, preferment, stretch, folds, fridge // the bread's
    case dough, balls // the pizza's
    case oven, bake, cool

    public var name: String {
        switch self {
        case .starter: "Feed the levain"
        case .preferment: "Preferment"
        case .stretch: "First stretch"
        case .folds: "Coil folds"
        case .fridge: "Into the fridge"
        case .dough: "Mix the dough"
        case .balls: "Shape the balls"
        case .oven: "Oven on"
        case .bake: "Bake"
        case .cool: "Cool"
        }
    }

    /// Ones the app has a timer for, or a button: it knows when they begin.
    var isTimed: Bool { ![.oven, .bake, .cool].contains(self) }
}

/// A line of a plan.
public struct PlanEntry: Equatable, Identifiable, Sendable {
    public let step: PlanStep
    public let at: Date
    /// How long it takes; 0: the plan ends with it.
    public let minutes: Int
    /// Begun, or left behind.
    public let isBehind: Bool
    public var id: PlanStep { step }
}

/// From when it is to be eaten back to every step before that, and on from
/// what has begun: a step begun late moves the ones after it.
public struct Plan: Codable, Equatable, Sendable {
    /// When a step began, and when it is over; no `to`: ticked by hand.
    struct Mark: Codable, Equatable, Sendable {
        var from: Date
        var to: Date?
    }

    public let kind: PlanKind
    public internal(set) var readyAt: Date
    /// Followed, with its reminders.
    public internal(set) var isOn = false
    /// A pizza with dry yeast alone has none.
    var hasStarter = true
    /// The ones that were changed, of `usual`. For the folds, how many.
    private var own: [PlanStep: Int] = [:]
    var began: [PlanStep: Mark] = [:]
    /// The dough waits in the fridge: the times are as if it came out now.
    public private(set) var isPaused: Bool?
    /// What the next step gets on top, for a dough that is still cold.
    private var warmS: Double?

    /// A step begun this long before its time, and no longer, is this plan's.
    static let earlyS = 4 * 3600.0

    init(_ kind: PlanKind, readyAt: Date) {
        self.kind = kind
        self.readyAt = readyAt
    }

    private static func usual(_ step: PlanStep) -> Int {
        switch step {
        case .starter: Loose.starter.minutesAtFirst
        case .preferment: Bake.steps[0].minutes
        case .stretch: Bake.steps[1].minutes
        case .folds: 4
        case .fridge: 12 * 60
        case .dough, .balls: Loose.pizza.minutesAtFirst
        case .oven, .bake: 45
        case .cool: 60
        }
    }

    // MARK: Its times

    /// One of the steps' minutes, or the number of folds.
    public func value(_ step: PlanStep) -> Int { own[step] ?? Self.usual(step) }

    /// What can be changed, in its order.
    public var settings: [PlanStep] {
        (hasStarter ? [.starter] : []) + (kind == .bread ? [.folds, .fridge, .oven, .bake, .cool] : [.dough, .balls, .oven])
    }

    mutating func adjust(_ step: PlanStep, _ direction: Int) {
        let now = value(step)
        own[step] = switch step {
        case .folds: min(10, max(1, now + direction))
        case .fridge: min(72 * 60, max(60, now + direction * 60))
        default: Kitchen.adjust(minutes: now, by: direction)
        }
    }

    public func minutes(_ step: PlanStep) -> Int {
        if step == .bake, kind == .pizza { return 0 }
        return step == .folds ? value(step) * Bake.steps[BakeLine.fold].minutes : value(step)
    }

    /// One after another; the oven goes on beside them.
    private var chain: [PlanStep] {
        (hasStarter ? [.starter] : [])
            + (kind == .bread ? [.preferment, .stretch, .folds, .fridge, .bake, .cool] : [.dough, .balls, .bake])
    }

    private func lengthS(_ step: PlanStep) -> Double { Double(minutes(step)) * 60 }

    /// When each should begin, with nothing late.
    private var planned: [PlanStep: Date] {
        var at = readyAt
        var all: [PlanStep: Date] = [:]
        for step in chain.reversed() {
            at -= lengthS(step)
            all[step] = at
        }
        return all
    }

    // MARK: As it goes

    /// The steps, the oven among them. The next one goes on with the clock while
    /// it is late, if the app would know that it had begun.
    public func entries(at now: Date) -> [PlanEntry] {
        let (planned, chain) = (self.planned, self.chain)
        let last = chain.lastIndex { began[$0] != nil } ?? -1
        var all: [PlanEntry] = []
        var next: Date?
        for (i, step) in chain.enumerated() {
            let due = planned[step] ?? readyAt
            var at = due
            if let mark = began[step] {
                at = mark.from
                next = mark.to ?? at + lengthS(step)
            } else if i > last {
                // The dough waits for no one, but in the fridge, or as balls.
                if let next { at = step == .bake ? max(due, next) : next }
                if isOn, step.isTimed, i == last + 1 { at = max(at, now) }
                next = at + lengthS(step) + (i == last + 1 && [.stretch, .folds].contains(step) ? warmS ?? 0 : 0)
            }
            if step == .bake {
                all.append(PlanEntry(step: .oven, at: began[.oven]?.from ?? at - lengthS(.oven), minutes: minutes(.oven),
                                     isBehind: began[.oven] != nil || i <= last))
            }
            all.append(PlanEntry(step: step, at: at, minutes: minutes(step), isBehind: i <= last))
        }
        return all
    }

    /// When it will be ready, as it goes.
    public func ready(at now: Date) -> Date {
        entries(at: now).last.map { $0.at + Double($0.minutes) * 60 } ?? readyAt
    }

    /// Taken for done, at its time or now if that is yet to come; or not after all.
    mutating func tick(_ step: PlanStep, now: Date) {
        if began[step] != nil {
            began[step] = nil
        } else if let entry = entries(at: .distantPast).first(where: { $0.step == step }) {
            began[step] = Mark(from: min(now, entry.at))
        }
    }

    /// From here on it is followed. What should have been done by now was.
    mutating func start(now: Date) {
        for entry in entries(at: now) where !entry.isBehind && entry.at < now { began[entry.step] = Mark(from: entry.at) }
        isOn = true
    }

    /// Takes up what has begun, from the timers.
    @MainActor mutating func follow(_ book: TimerBook, now: Date) {
        if !isOn { began = [:] }
        hasStarter = kind == .bread || !book.pizza.lines.contains { $0.name == "RISING" && $0.value == "DRY YEAST" }
        let isWaiting = kind == .bread && book.pause != nil
        isPaused = isWaiting ? true : nil
        let seen = self.seen(book, now: now)
        began.merge(seen) { $1 }
        // Taken away before its time it hadn't begun, unless a later one has.
        let last = chain.lastIndex { began[$0] != nil } ?? -1
        if last >= 0, chain[last] != .fridge, seen[chain[last]] == nil, let to = began[chain[last]]?.to, to > now { began[chain[last]] = nil }
    }

    @MainActor private mutating func seen(_ book: TimerBook, now: Date) -> [PlanStep: Mark] {
        let planned = self.planned
        func isOurs(_ from: Date, _ step: PlanStep) -> Bool {
            planned[step].map { from > $0 - Self.earlyS } ?? false
        }
        var seen: [PlanStep: Mark] = [:]
        // With stops on its way it has a run for each leg, and is one levain.
        let levain = book.runs(of: .starter, at: now)
        if let first = levain.first, let last = levain.last, isOurs(first.from, .starter) {
            seen[.starter] = Mark(from: first.from, to: last.to)
        }
        warmS = nil
        switch kind {
        case .bread:
            // One broken off goes on when the dough is out.
            let rest = book.pause.flatMap { $0.title == nil ? nil : $0.minutesLeft + book.extraMinutes(for: $0.minutesLeft, at: now) }
            func end(_ run: TimerRun) -> Date {
                guard let rest, run.title == book.pause?.title else { return run.to }
                return now + Double(rest) * 60
            }
            let isBetween = rest == nil && !book.steps.contains { $0.to > now }
            let extraS = isBetween ? Double(book.extraMinutes(for: Bake.steps[BakeLine.fold].minutes, at: now)) * 60 : 0
            for (i, step) in [PlanStep.preferment, .stretch].enumerated() {
                if let run = book.steps.last(where: { $0.title == Bake.steps[i].name }), isOurs(run.from, step) {
                    seen[step] = Mark(from: run.from, to: end(run))
                }
            }
            let folds = book.steps.filter { $0.title.hasPrefix(Bake.steps[BakeLine.fold].name) }
            if let first = folds.first, let run = folds.last, isOurs(first.from, .folds) {
                // One that was broken off by a pause is there twice.
                let left = max(0, value(.folds) - Set(folds.map(\.title)).count)
                // The next fold is late once this one has rung.
                let next = left > 0 ? max(end(run), now) + extraS : end(run)
                seen[.folds] = Mark(from: first.from, to: next + Double(left * Bake.steps[BakeLine.fold].minutes) * 60)
            }
            if book.line(at: now).rows.last?.place == .over, let at = book.graphFrom, isOurs(at, .fridge) {
                seen[.fridge] = Mark(from: at, to: at + lengthS(.fridge))
            }
            if extraS > 0, seen[.folds] == nil { warmS = extraS }
        case .pizza:
            let rises = book.runs(of: .pizza, at: now).filter { isOurs($0.from, .dough) }
            // With the dough ticked by hand, what is timed are the balls.
            let isTicked = began[.dough].map { $0.to == nil } ?? false
            for (step, run) in zip(isTicked ? [PlanStep.balls] : [.dough, .balls], rises) { seen[step] = Mark(from: run.from, to: run.to) }
        }
        return seen
    }

    // MARK: Its reminders

    /// For what is yet to come; not for a step that a timer rings for already, and
    /// none while the dough waits in the fridge, for no one knows how long.
    func reminders(now: Date) -> [Reminder] {
        guard isOn, isPaused != true else { return [] }
        let last = chain.lastIndex { began[$0] != nil } ?? -1
        let isRinging = last >= 0 && last + 1 < chain.count && (began[chain[last]]?.to ?? .distantPast) > now
            && chain[last].isTimed && chain[last] != .fridge
        return entries(at: now).filter { $0.at > now && !$0.isBehind && !(isRinging && $0.step == chain[last + 1]) }.map {
            Reminder(id: "plan \(kind.rawValue) \($0.step.rawValue)", title: $0.step.name,
                     text: kind == .bread ? "For the bread" : "For the pizza", at: $0.at)
        }
    }

    /// The first morning for a bread, or evening for a pizza, that it can be
    /// ready by, with what has begun.
    @MainActor static func suggested(_ kind: PlanKind, like old: Plan?, book: TimerBook, now: Date,
                                     calendar: Calendar = .current) -> Plan {
        var plan = Plan(kind, readyAt: now)
        plan.own = old?.own ?? [:]
        let hour = kind == .bread ? 10 : 19
        for day in 0..<14 {
            guard let date = calendar.date(byAdding: .day, value: day, to: now),
                  let at = calendar.date(bySettingHour: hour, minute: 0, second: 0, of: date), at > now else { continue }
            plan.readyAt = at
            plan.follow(book, now: now)
            if plan.entries(at: now).contains(where: { !$0.isBehind && $0.at < now }) { continue }
            let ready = plan.ready(at: now)
            if ready <= at { break }
            if ready <= at + 3600 {
                // As good as that, with a starter that is on already.
                plan.readyAt = Date(timeIntervalSince1970: (ready.timeIntervalSince1970 / 1800).rounded(.up) * 1800)
                plan.follow(book, now: now)
                break
            }
        }
        return plan
    }
}
