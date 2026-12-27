import Foundation
import Testing

@testable import GinaKit

@MainActor private final class Quiet: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

@MainActor private final class FakeReminders: Reminders {
    struct No: Error {}
    var set: [Reminder] = []
    var refuses = false
    func set(_ reminders: [Reminder]) async throws {
        if refuses { throw No() }
        set = reminders
    }
}

private let t0 = Date(timeIntervalSince1970: 1_000_000)
private func at(_ minutes: Double) -> Date { t0.addingTimeInterval(minutes * 60) }
private func freshFolder() -> URL {
    FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)")
}
@MainActor private func freshBook() -> TimerBook { TimerBook(folder: freshFolder(), alarms: Quiet()) }

private extension Plan {
    func minutes(at now: Date) -> [PlanStep: Double] {
        Dictionary(uniqueKeysWithValues: entries(at: now).map { ($0.step, $0.at.timeIntervalSince(t0) / 60) })
    }
    func next(at now: Date) -> PlanStep? { entries(at: now).first { !$0.isBehind }?.step }
}

@Test func aBreadCountsBack() {
    let plan = Plan(.bread, readyAt: at(2000))
    #expect(plan.entries(at: at(0)).map(\.step) == [.starter, .preferment, .stretch, .folds, .fridge, .oven, .bake, .cool])
    #expect(plan.minutes(at: at(0)) == [.starter: 525, .preferment: 885, .stretch: 905, .folds: 935, .fridge: 1175,
                                        .oven: 1850, .bake: 1895, .cool: 1940])
    #expect(plan.ready(at: at(0)) == at(2000))
    #expect(plan.reminders(now: at(0)).isEmpty) // not on yet
}

@Test func theTimesAreOnesOwn() {
    var plan = Plan(.bread, readyAt: at(2000))
    plan.adjust(.folds, -1)
    plan.adjust(.fridge, 1)
    #expect(plan.value(.folds) == 3 && plan.value(.fridge) == 13 * 60)
    #expect(plan.minutes(at: at(0))[.folds] == 935) // an hour there, an hour here
    for _ in 0..<20 { plan.adjust(.folds, -1) }
    #expect(plan.value(.folds) == 1)
}

@MainActor @Test func aLateStepMovesTheRest() async {
    let book = freshBook()
    var plan = Plan(.bread, readyAt: at(2000))
    plan.start(now: at(0))
    // Fed a quarter of an hour late.
    await book.start(.starter, from: at(540), now: at(540))
    plan.follow(book, now: at(540))
    #expect(plan.next(at: at(541)) == .preferment)
    let after = plan.minutes(at: at(541))
    #expect(after[.starter] == 540 && after[.preferment] == 900 && after[.fridge] == 1190 && after[.bake] == 1910)
    #expect(plan.ready(at: at(541)) == at(2015))
    // Its timer rings for the preferment: no reminder on top of that.
    #expect(plan.reminders(now: at(541)).map(\.title) == ["First stretch", "Coil folds", "Into the fridge", "Oven on", "Bake", "Cool"])
    // And half an hour later nothing has begun: it goes on with the clock.
    #expect(plan.minutes(at: at(930))[.preferment] == 930 && plan.ready(at: at(930)) == at(2045))
    await book.startStep(Bake.steps[0], now: at(930))
    plan.follow(book, now: at(930))
    #expect(plan.next(at: at(931)) == .stretch && plan.minutes(at: at(931))[.stretch] == 950)
}

@MainActor @Test func theFoldsAndTheFridge() async {
    let book = freshBook()
    var plan = Plan(.bread, readyAt: at(2000))
    plan.start(now: at(800)) // the starter should have been fed: it was
    #expect(plan.next(at: at(800)) == .preferment)
    await book.startStep(Bake.steps[1], now: at(885)) // no preferment
    plan.follow(book, now: at(885))
    #expect(plan.minutes(at: at(886))[.folds] == 915 && plan.next(at: at(886)) == .folds)
    for fold in 0..<3 {
        await book.startStep(Bake.steps[2], now: at(915 + 60 * Double(fold)))
        plan.follow(book, now: at(915 + 60 * Double(fold)))
    }
    #expect(plan.next(at: at(1040)) == .fridge && plan.minutes(at: at(1040))[.fridge] == 1155)
    // Into the fridge after three: it has longer there, and is ready when it was to be.
    await book.startStep(Bake.steps[3], now: at(1095))
    plan.follow(book, now: at(1095))
    #expect(plan.next(at: at(1096)) == .oven && plan.ready(at: at(1096)) == at(2000))
    book.newBake(now: at(1100))
    plan.follow(book, now: at(1100))
    #expect(plan.next(at: at(1101)) == .oven)
    #expect(plan.reminders(now: at(1101)).map(\.at) == [at(1850), at(1895), at(1940)])
    plan.tick(.oven, now: at(1850))
    #expect(plan.next(at: at(1851)) == .bake)
    plan.tick(.bake, now: at(1900))
    #expect(plan.next(at: at(1901)) == .cool)
    plan.tick(.bake, now: at(1902))
    #expect(plan.next(at: at(1903)) == .bake)
}

@MainActor @Test func aStepTakenAwayHadNotBegun() async {
    let book = freshBook()
    var plan = Plan(.bread, readyAt: at(2000))
    plan.start(now: at(800))
    await book.startStep(Bake.steps[0], now: at(885))
    plan.follow(book, now: at(885))
    #expect(plan.next(at: at(886)) == .stretch)
    book.remove(book.timers[0], now: at(886))
    plan.follow(book, now: at(886))
    #expect(plan.next(at: at(886)) == .preferment)
}

@MainActor @Test func aPizzaIsBakedWhenItIsReady() async {
    let book = freshBook()
    var plan = Plan(.pizza, readyAt: at(1000))
    plan.follow(book, now: at(0))
    #expect(plan.minutes(at: at(0))[.dough] == 760 && plan.minutes(at: at(0))[.balls] == 880)
    #expect(plan.minutes(at: at(0))[.oven] == 955 && plan.minutes(at: at(0))[.bake] == 1000)
    plan.start(now: at(500))
    await book.start(.pizza, from: at(770), now: at(770))
    plan.follow(book, now: at(770))
    #expect(plan.next(at: at(771)) == .balls && plan.ready(at: at(771)) == at(1010))
    book.remove(book.timers[0], now: at(890))
    await book.start(.pizza, from: at(895), now: at(895))
    plan.follow(book, now: at(895))
    #expect(plan.next(at: at(896)) == .oven && plan.ready(at: at(896)) == at(1015))
    // Dry yeast alone needs no starter.
    func rising() -> Pizza.Line { book.pizza.lines.first { $0.name == "RISING" }! }
    for _ in 0..<3 where rising().value != "DRY YEAST" { book.pizza.adjust(rising(), 1) }
    #expect(rising().value == "DRY YEAST")
    var dry = Plan(.pizza, readyAt: at(3000))
    dry.follow(book, now: at(1000))
    #expect(dry.entries(at: at(1000)).first?.step == .dough && dry.settings == [.dough, .balls, .oven])
}

@MainActor @Test func anOldStarterIsAnotherDoughs() async {
    let book = freshBook()
    await book.start(.starter, from: at(0), now: at(0))
    var plan = Plan(.bread, readyAt: at(2000)) // to be fed at 525
    plan.follow(book, now: at(10))
    #expect(plan.next(at: at(10)) == .starter)
    plan.readyAt = at(1600) // at 125
    plan.follow(book, now: at(10))
    #expect(plan.next(at: at(10)) == .preferment)
}

@MainActor @Test func theFirstTimeItCanBeReady() async {
    var calendar = Calendar(identifier: .gregorian)
    calendar.timeZone = TimeZone(identifier: "UTC")!
    func day(_ day: Int, _ hour: Int, _ minute: Int = 0) -> Date {
        calendar.date(from: DateComponents(year: 2026, month: 12, day: day, hour: hour, minute: minute))!
    }
    let book = freshBook()
    func bread(_ now: Date) -> Date { Plan.suggested(.bread, like: nil, book: book, now: now, calendar: calendar).readyAt }
    #expect(bread(day(27, 9)) == day(28, 10)) // fed at 9.25
    #expect(bread(day(27, 10)) == day(29, 10))
    #expect(Plan.suggested(.pizza, like: nil, book: book, now: day(27, 8), calendar: calendar).readyAt == day(27, 19))
    // With a starter that was fed at 9.37 it can be tomorrow still.
    await book.start(.starter, from: day(27, 9, 37), now: day(27, 9, 37))
    #expect(bread(day(27, 13)) == day(28, 10, 30))
}

@MainActor @Test func thePlansAreKeptAndTold() async {
    let (folder, fake, book) = (freshFolder(), FakeReminders(), freshBook())
    let plans = PlanBook(folder: folder, reminders: fake)
    let now = Date.now
    plans.open(.bread, book: book, now: now)
    plans.adjust(.bread, .folds, 1, book: book, now: now)
    await plans.settled()
    #expect(fake.set.isEmpty && plans.plans[.bread]?.isOn == false)
    plans.start(.bread, book: book, now: now)
    await plans.settled()
    #expect(fake.set.first?.title == "Feed the starter" && fake.set.count == 8 && plans.trouble == nil)
    let again = PlanBook(folder: folder, reminders: fake)
    #expect(again.plans == plans.plans && again.plans[.bread]?.value(.folds) == 5)
    again.follow(book, now: now)
    again.stop(.bread, now: now)
    await again.settled()
    #expect(fake.set.isEmpty)
    // The folds are still five.
    again.open(.bread, book: book, now: now)
    #expect(again.plans[.bread]?.value(.folds) == 5)
    fake.refuses = true
    again.start(.bread, book: book, now: now)
    await again.settled()
    #expect(again.trouble != nil && again.plans[.bread]?.isOn == true)
    // Forgotten, it is over by itself.
    again.follow(book, now: again.plans[.bread]!.readyAt.addingTimeInterval(25 * 3600))
    #expect(again.plans[.bread]?.isOn == false)
}
