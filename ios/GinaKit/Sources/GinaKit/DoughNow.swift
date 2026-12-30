import Foundation

/// The dough under way, as the kitchen display is told of it, to show it on
/// its own screen (tools/timer_page.py, /now.json).
public struct DoughNow: Codable, Equatable, Sendable {
    /// When this was said.
    public let at: Date
    /// As its record would be, were it to go into the fridge: the steps so
    /// far, the running one's lap ending when its timer does, the pauses that
    /// are over. It has no record yet, so its id is always the same, and its
    /// fridgeAt is only when it last changed. nil: nothing is under way.
    public let bake: BakeRecord?
    /// Since when it waits in the fridge, the bake not over; nil: it doesn't.
    public let pausedAt: Date?

    public init(at: Date, bake: BakeRecord?, pausedAt: Date?) {
        (self.at, self.bake, self.pausedAt) = (at, bake, pausedAt)
    }

    /// Whether it tells of the same dough at the same point: only the time
    /// it was said at may differ.
    func saysTheSame(as other: DoughNow) -> Bool { bake == other.bake && pausedAt == other.pausedAt }
}

/// Where the dough under way is shown besides the phone. A stand-in in the
/// tests. Throws when it can't be reached, or is too old.
@MainActor public protocol DoughBoard: AnyObject {
    func tell(_ now: DoughNow) async throws
}

/// Tells the kitchen display of the dough under way whenever something about
/// it is new, and once at the start, so one that ended while the app was
/// closed is taken off its screen.
@MainActor public final class DoughPost {
    private let board: DoughBoard
    private var told: DoughNow?
    private var isBusy = false

    public init(board: DoughBoard) {
        self.board = board
    }

    /// Tried again the next time when the display is out of reach.
    public func tell(_ book: TimerBook, now: Date = .now) async {
        let fresh = book.underWay(at: now)
        guard !isBusy, told.map({ !$0.saysTheSame(as: fresh) }) ?? true else { return }
        isBusy = true
        defer { isBusy = false }
        do {
            try await board.tell(fresh)
            told = fresh
        } catch {} // out of reach: the next time
    }
}
