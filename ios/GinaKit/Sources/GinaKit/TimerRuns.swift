import Foundation

/// When a timer ran: one that is over, or one that runs and when it will ring.
public struct TimerRun: Codable, Equatable, Sendable {
    public let title: String
    public let from: Date
    public let to: Date

    public init(title: String, from: Date, to: Date) {
        self.title = title
        self.from = from
        self.to = to
    }
}

extension KitchenTimer {
    public var startedAt: Date { endsAt.addingTimeInterval(-Double(minutes) * 60) }
    var run: TimerRun { TimerRun(title: title, from: startedAt, to: endsAt) }
}

/// The steps of the bake under way, running and over, the phone's and the
/// kitchen display's own, for the proofing box's graph. Other timers have
/// nothing to do with the box.
@MainActor public func bakeRuns(book: TimerBook, display: KitchenDisplay) -> [TimerRun] {
    let theirs = display.timers.map {
        TimerRun(title: $0.step, from: $0.ends.addingTimeInterval(-Double($0.lengthS)), to: $0.ends)
    } + display.past
    // The phone's steps are there too, under names of their own ("BREAD FOLD
    // 1"), and so are left out here with the rest.
    return book.steps + theirs.filter { run in
        Bake.steps.contains { run.title == $0.name || run.title.hasPrefix($0.name + " ") }
            && run.to > book.graphFrom ?? .distantPast
    }
}
