import Foundation
import Wrist

/// Does what the watch asks, with the phone's own timers.
@MainActor public final class WristDesk {
    private let book: TimerBook

    public init(book: TimerBook) { self.book = book }

    public var state: WristState {
        WristState(
            timers: book.timers.map {
                WristTimer(id: $0.id, title: $0.title,
                           startedAt: $0.endsAt.addingTimeInterval(Double($0.minutes) * -60), endsAt: $0.endsAt)
            },
            recents: book.recents.map { WristRecent(title: $0.title, minutes: $0.minutes) })
    }

    public func answer(_ ask: WristAsk, now: Date = .now) async -> WristState {
        var trouble: String?
        switch ask {
        case .look:
            break
        case .start(let title, let minutes):
            if !(1...24 * 60).contains(minutes) {
                trouble = "Not started: a timer is 1 minute to 24 hours."
            } else if await !book.start(title: title, minutes: minutes, now: now) {
                trouble = book.trouble
            }
        case .remove(let id):
            // One already gone is what was asked for.
            if let timer = book.timers.first(where: { $0.id == id }) { book.remove(timer, now: now) }
        }
        var after = state
        after.trouble = trouble
        return after
    }
}
