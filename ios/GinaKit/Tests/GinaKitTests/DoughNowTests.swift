import Foundation
import Testing

@testable import GinaKit

@MainActor private final class Rung: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

@MainActor private final class Board: DoughBoard {
    var told: [DoughNow] = []
    var isThere = true

    func tell(_ now: DoughNow) async throws {
        guard isThere else { throw URLError(.timedOut) }
        // As it goes over the wire.
        told.append(try JSONDecoder().decode(DoughNow.self, from: JSONEncoder().encode(now)))
    }
}

private func at(_ minutes: Double) -> Date { Date(timeIntervalSinceReferenceDate: 800_000_000 + minutes * 60) }

@MainActor @Test func theKitchenIsToldOfTheDoughUnderWay() async throws {
    let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Rung())
    let board = Board(), post = DoughPost(board: board)
    // At the start: nothing is under way, and it is told so once.
    await post.tell(book, now: at(0))
    await post.tell(book, now: at(1))
    #expect(board.told.count == 1 && board.told[0].bake == nil)

    await book.startStep(Bake.steps[1], now: at(10))
    await post.tell(book, now: at(11))
    await post.tell(book, now: at(12)) // nothing new
    #expect(board.told.count == 2)
    let first = try #require(board.told.last?.bake)
    #expect(first.laps.map(\.run.from) == [at(10)] && first.flourG == book.bake.flourG && first.aim == book.aim)
    #expect(board.told.last?.pausedAt == nil)

    // Out of reach: the next time.
    board.isThere = false
    await book.startStep(Bake.steps[2], now: at(40))
    await post.tell(book, now: at(41))
    #expect(board.told.count == 2)
    board.isThere = true
    await post.tell(book, now: at(42))
    #expect(board.told.last?.bake?.laps.count == 2 && board.told.last?.bake?.id == first.id)

    // A pause in the fridge, and out of it again.
    book.pauseBake(now: at(50))
    await post.tell(book, now: at(51))
    #expect(board.told.last?.pausedAt == at(50))
    await book.takeOut(now: at(170))
    await post.tell(book, now: at(171))
    #expect(board.told.last?.pausedAt == nil)
    #expect(board.told.last?.bake?.pauses == [DateInterval(start: at(50), end: at(170))])

    // Into the fridge for good: nothing is under way any more.
    await book.startStep(Bake.steps[3], now: at(300))
    await post.tell(book, now: at(301))
    #expect(board.told.last?.bake == nil && board.told.count == 6)
}
