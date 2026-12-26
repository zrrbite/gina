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
    var startedAt: Date { endsAt.addingTimeInterval(-Double(minutes) * 60) }
    var run: TimerRun { TimerRun(title: title, from: startedAt, to: endsAt) }
}

/// The phone's timers and the kitchen display's, running and over, each once.
/// What was over when a bake went into the fridge is left out: its record has
/// those, and the list would grow with every bake.
@MainActor public func timerRuns(book: TimerBook, display: KitchenDisplay) -> [TimerRun] {
    let own = book.timers.map(\.run) + book.past
    let theirs = display.timers.map {
        TimerRun(title: $0.step, from: $0.ends.addingTimeInterval(-Double($0.lengthS)), to: $0.ends)
    } + display.past
    // One of the phone's that is there as well goes by the phone's name. The
    // display takes a stop a little later, so its start tells them apart.
    let all = own + theirs.filter { their in
        !own.contains {
            [$0.title, kitchenTitle($0.title)].contains(their.title) && abs($0.from.timeIntervalSince(their.from)) < 2
        }
    }
    guard let from = book.graphFrom else { return all }
    return all.filter { $0.to > from }
}
