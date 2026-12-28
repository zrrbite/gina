import Foundation
import Testing

@testable import GinaKit

@MainActor private final class Rung: Alarms {
    var set: Set<UUID> = []
    func ring(_ id: UUID, title: String, at date: Date) async throws { set.insert(id) }
    func cancel(_ id: UUID) { set.remove(id) }
}

private func at(_ minutes: Double) -> Date { Date(timeIntervalSince1970: 1_000_000 + minutes * 60) }

@MainActor @Test func aBakeCanBeGivenUp() async {
    let folder = URL.temporaryDirectory.appending(path: UUID().uuidString), alarms = Rung()
    let book = TimerBook(folder: folder, alarms: alarms)
    var baked = 0, removed: [String] = []
    book.onBaked = { _ in baked += 1 }
    book.onRemove = { removed.append($0.title) }
    book.bake.adjustFlour(1)
    let (flour, fresh) = (book.bake.flourG, book.line(at: at(0)))
    #expect(!fresh.canStop)
    book.stopBake(now: at(0)) // nothing to stop
    await book.start(.starter, from: at(0), now: at(0))
    await book.startStep(Bake.steps[0], now: at(0))
    await book.startStep(Bake.steps[1], now: at(20))
    await book.startStep(Bake.steps[2], now: at(50))
    #expect(book.line(at: at(60)).canStop)
    book.stopBake(now: at(60))
    #expect(book.line(at: at(60)) == fresh && book.bake.flourG == flour)
    #expect(book.steps.isEmpty && book.bulkFrom == nil && baked == 0)
    // Its alarm is off; the starter's isn't.
    #expect(removed.last == "COIL FOLD 1" && alarms.set.count == 1 && book.timer(of: .starter) != nil)
    #expect(TimerBook(folder: folder, alarms: alarms).line(at: at(61)) == fresh)
    // The next one begins anew.
    await book.startStep(Bake.steps[1], now: at(70))
    #expect(book.steps.count == 1 && book.bulkFrom == at(70))
}

@MainActor @Test func aBakeWithOnlyASkippedOrAFinishedStepCanBeGivenUp() async throws {
    let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Rung())
    let fresh = book.line(at: at(0))
    book.skipStep(now: at(0))
    #expect(book.line(at: at(1)).canStop)
    book.stopBake(now: at(1))
    #expect(book.line(at: at(1)) == fresh)
    await book.startStep(Bake.steps[0], now: at(2))
    book.remove(try #require(book.timers.first), now: at(40)) // rang, and put away
    #expect(book.line(at: at(41)).canStop)
    book.stopBake(now: at(41))
    #expect(book.line(at: at(41)) == fresh)
    // In the fridge it is over: NEW BAKE, not this.
    await book.startStep(Bake.steps[2], now: at(50))
    await book.startStep(Bake.steps[3], now: at(110))
    #expect(!book.line(at: at(111)).canStop)
}
