import Foundation
import Testing

@testable import GinaKit
@testable import GinaViews

@MainActor private final class Quiet: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

/// Else DOUGH has the proofing box in one line.
@MainActor @Test func theBoxHasItsGraphWithSomethingRising() async {
    let now = Date(timeIntervalSince1970: 1_000_000)
    func fresh() -> TimerBook { TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet()) }
    func has(_ book: TimerBook) -> [Bool] { [false, true].map { DoughPage.hasGlance(isPizza: $0, book: book, now: now) } }
    let idle = fresh(), bread = fresh(), starter = fresh(), pizza = fresh()
    await bread.startStep(Bake.steps[0], now: now)
    await starter.start(.starter, from: now, now: now)
    await pizza.start(.pizza, from: now, now: now)
    #expect(has(idle) == [false, false])
    #expect(has(bread) == [true, false])
    #expect(has(starter) == [true, false])
    #expect(has(pizza) == [false, true])
}

@Test func theBoxsColourSaysHowItIs() {
    let box = BoxReadings(low: 25, high: 29, minutes: [])
    #expect(BoxState(celsius: 24.94, box: box).name == "Box, too cold")
    #expect(BoxState(celsius: 24.96, box: box).isRight && BoxState(celsius: 29.04, box: box).isRight)
    #expect(BoxState(celsius: 29.06, box: box).name == "Box, too warm")
    #expect(BoxState(celsius: nil, box: nil).name == "Box, no reading")
}
