import Foundation

/// Where the bake is, for a screen that shows its steps one after another.
public struct BakeLine: Equatable, Sendable {
    public enum Place: Equatable, Sendable {
        case done
        case skipped
        /// Its timer runs.
        case running(KitchenTimer)
        /// It waits in the fridge, in this step or before it.
        case paused(Pause)
        /// The one to start now.
        case ready
        /// As good a choice as the one that is ready: the fridge, after a fold.
        case choice
        /// Comes after the one that runs.
        case next
        case later
        /// The bake is over: the dough is in the fridge.
        case over
    }

    public struct Row: Identifiable, Equatable, Sendable {
        public let step: Bake.Step
        public let place: Place
        public var id: Int { step.id }
    }

    public let rows: [Row]
    /// The folds behind it; the one whose timer runs isn't among them.
    public let folds: Int
    /// Whether a step has started, or the bake is over: the flour is in. Not
    /// yet after only leaving steps out.
    public let isUnderWay: Bool

    /// Whether there is a bake to give up: a step has begun or was left out,
    /// and the dough isn't in the fridge.
    public var canStop: Bool { rows.first?.place != .ready && rows.last?.place != .over }

    /// The step that comes back until the fridge.
    public static let fold = Bake.steps.count - 2

    /// `begun` are the steps started, in their order; `fridge` the folds of a
    /// bake that is over, until the next one.
    init(bake: Bake, timer: KitchenTimer?, begun: [Int], fridge: Int?, pause: Pause? = nil, now: Date) {
        var bake = bake
        var running = timer
        if let timer, timer.isDone(at: now) {
            // It rang, and is yet to be put away.
            if bake.isUnderWay { bake.ended(title: timer.title, at: timer.endsAt) }
            running = nil
        }
        let isOver = fridge != nil
        let at = isOver ? Bake.steps.count - 1 : bake.next?.id ?? 0
        let isBrokenOff = pause?.title != nil
        let isFolding = (running != nil || isBrokenOff) && at == Self.fold
        let folds = fridge ?? (isFolding ? max(0, bake.folds - 1) : bake.folds)
        self.folds = folds
        isUnderWay = isOver || (bake.isUnderWay && (!begun.isEmpty || bake.folds > 0))
        rows = Bake.steps.map { step in
            let place: Place
            if step.id < at {
                let isDone = step.id == Self.fold ? folds > 0 : begun.contains(step.id)
                place = isDone ? .done : .skipped
            } else if step.id == at {
                place = isOver ? .over : pause.map(Place.paused) ?? running.map(Place.running) ?? .ready
            } else if running != nil || isBrokenOff {
                place = step.id == at + 1 ? .next : .later
            } else {
                place = at == Self.fold && folds > 0 && pause == nil ? .choice : .later
            }
            return Row(step: step, place: place)
        }
    }
}
