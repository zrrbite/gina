import Foundation
import Testing

@testable import GinaKit
@testable import GinaViews

@MainActor private final class Quiet: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

/// With no small graph to tap, DOUGH has a button to the proofing box.
@MainActor @Test func theSmallGraphIsThereWithSomethingRising() async {
    let now = Date(timeIntervalSince1970: 1_000_000)
    func fresh() -> TimerBook { TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet()) }
    func has(_ book: TimerBook) -> [Bool] { [false, true].map { DoughPage.hasGraph(isPizza: $0, book: book, now: now) } }
    let idle = fresh(), bread = fresh(), starter = fresh(), pizza = fresh()
    await bread.startStep(Bake.steps[0], now: now)
    await starter.start(.starter, from: now, now: now)
    await pizza.start(.pizza, from: now, now: now)
    #expect(has(idle) == [false, false])
    #expect(has(bread) == [true, false])
    #expect(has(starter) == [true, false])
    #expect(has(pizza) == [false, true])
}
