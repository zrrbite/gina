import Foundation
import Testing

@testable import GinaKit

/// Stands in for the phone's alarms: nothing rings.
@MainActor private final class FakeAlarms: Alarms {
    var set: [UUID: Date] = [:]
    var refuse: AlarmTrouble?
    func ring(_ id: UUID, title: String, at date: Date) async throws {
        if let refuse { throw refuse }
        set[id] = date
    }
    func cancel(_ id: UUID) { set[id] = nil }
}

private func freshFolder() -> URL {
    FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)")
}

private let t0 = Date(timeIntervalSince1970: 1_000_000)

@MainActor @Test func aTimerHasItsAlarm() async {
    let alarms = FakeAlarms()
    let book = TimerBook(folder: freshFolder(), alarms: alarms)
    #expect(await book.start(title: "rice", minutes: 12, now: t0))
    let timer = book.timers[0]
    #expect(timer.title == "RICE" && timer.endsAt == t0.addingTimeInterval(720))
    #expect(alarms.set == [timer.id: timer.endsAt])
    book.remove(timer, now: t0)
    #expect(book.timers.isEmpty && alarms.set.isEmpty)
}

@MainActor @Test func noAlarmNoTimer() async {
    let alarms = FakeAlarms()
    alarms.refuse = .notAllowed
    let folder = freshFolder()
    let book = TimerBook(folder: folder, alarms: alarms)
    #expect(await book.start(title: "RICE", minutes: 12, now: t0) == false)
    #expect(book.timers.isEmpty && book.recents.isEmpty)
    #expect(book.trouble?.contains("Settings") == true)
    #expect(TimerBook(folder: folder, alarms: alarms).timers.isEmpty)
    alarms.refuse = nil
    #expect(await book.start(title: "RICE", minutes: 12, now: t0))
    #expect(book.trouble == nil)
}

@MainActor @Test func theyComeBackSoonestFirst() async {
    let folder = freshFolder()
    let alarms = FakeAlarms()
    let book = TimerBook(folder: folder, alarms: alarms)
    _ = await book.start(title: "OVEN", minutes: 45, now: t0)
    _ = await book.start(title: "", minutes: 5, now: t0)
    #expect(book.timers.map(\.title) == ["TIMER", "OVEN"])
    let again = TimerBook(folder: folder, alarms: alarms)
    #expect(again.timers == book.timers)
    #expect(again.recents == book.recents)
}

@MainActor @Test func oneThatRangStaysTillPutAway() async {
    let book = TimerBook(folder: freshFolder(), alarms: FakeAlarms())
    _ = await book.start(title: "RICE", minutes: 1, now: t0)
    let timer = book.timers[0]
    #expect(!timer.isDone(at: t0.addingTimeInterval(59)))
    #expect(timer.isDone(at: t0.addingTimeInterval(60)))
    #expect(book.timers.count == 1)
    book.remove(timer, now: t0.addingTimeInterval(90))
    #expect(book.timers.isEmpty)
}

@MainActor @Test func recentsAreNewestFirstOnceEachFiveAtMost() async {
    let book = TimerBook(folder: freshFolder(), alarms: FakeAlarms())
    for (title, minutes) in [("A", 1), ("B", 2), ("C", 3), ("D", 4), ("E", 5), ("F", 6), ("C", 3)] {
        _ = await book.start(title: title, minutes: minutes, now: t0)
    }
    #expect(book.recents.map(\.title) == ["C", "F", "E", "D", "B"])
}

@MainActor @Test func theBakesStepsAreTimers() async {
    let folder = freshFolder()
    let alarms = FakeAlarms()
    let book = TimerBook(folder: folder, alarms: alarms)
    await book.startStep(Bake.steps[2], now: t0)
    await book.startStep(Bake.steps[2], now: t0)
    // One at a time; the first was done early, and counts.
    #expect(book.timers.map(\.title) == ["COIL FOLD 2"] && alarms.set.count == 1)
    #expect(book.bake.folds == 2)
    #expect(book.recents.isEmpty) // as on the console
    // Taken away before it rang it isn't counted; put away after, it is.
    book.remove(book.timers[0], now: t0.addingTimeInterval(60))
    #expect(book.bake.folds == 1)
    await book.startStep(Bake.steps[2], now: t0)
    book.remove(book.timers[0], now: t0.addingTimeInterval(3700))
    #expect(book.bake.folds == 2)
    #expect(TimerBook(folder: folder, alarms: alarms).bake == book.bake)
    // No alarm: the fold isn't counted either.
    alarms.refuse = .tooMany
    await book.startStep(Bake.steps[2], now: t0)
    #expect(book.bake.folds == 2 && book.trouble != nil)
    alarms.refuse = nil
    await book.startStep(Bake.steps[3], now: t0)
    #expect(!book.bake.isUnderWay)
}

@MainActor @Test func theFridgeDoesNotRing() async {
    let folder = freshFolder()
    let alarms = FakeAlarms()
    let first = TimerBook(folder: folder, alarms: alarms)
    _ = await first.start(title: "OVEN", minutes: 45, now: t0)
    await first.startStep(Bake.steps[2], now: t0)
    let book = TimerBook(folder: folder, alarms: alarms) // it is still known after a restart
    var stopped: [String] = []
    book.onRemove = { stopped.append($0.title) }
    await book.startStep(Bake.steps[3], now: t0.addingTimeInterval(60))
    #expect(book.timers.map(\.title) == ["OVEN"] && alarms.set.count == 1)
    #expect(stopped == ["COIL FOLD 1"]) // on the kitchen display as well
}

@MainActor @Test func aStepWithoutItsAlarmLeavesTheOneBefore() async {
    let alarms = FakeAlarms()
    let book = TimerBook(folder: freshFolder(), alarms: alarms)
    await book.startStep(Bake.steps[0], now: t0)
    alarms.refuse = .tooMany
    await book.startStep(Bake.steps[1], now: t0)
    #expect(book.timers.map(\.title) == ["PREFERMENT"] && alarms.set.count == 1)
    #expect(book.bake.next == Bake.steps[0])
}

@MainActor @Test func theKitchensOwnFoldIsNotThePhonesBake() async {
    let alarms = FakeAlarms()
    let book = TimerBook(folder: freshFolder(), alarms: alarms)
    await book.ringToo(DisplayTimer(step: "COIL FOLD 2", muted: false, lengthS: 3600, endsAt: 1_003_600))
    await book.startStep(Bake.steps[0], now: t0)
    await book.startStep(Bake.steps[1], now: t0)
    #expect(Set(book.timers.map(\.title)) == ["COIL FOLD 2", "FIRST STRETCH"])
}

@MainActor @Test func aBrokenFileIsAnEmptyList() throws {
    let folder = freshFolder()
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    try Data("{".utf8).write(to: folder.appending(path: "gina.json"))
    #expect(TimerBook(folder: folder, alarms: FakeAlarms()).timers.isEmpty)
}

@MainActor @Test func aTimerThatCannotBeSavedSaysSo() async throws {
    let folder = freshFolder()
    try Data().write(to: folder) // a file where the folder should be
    let alarms = FakeAlarms()
    let book = TimerBook(folder: folder, alarms: alarms)
    #expect(await book.start(title: "RICE", minutes: 1, now: t0)) // it rings all the same
    #expect(alarms.set.count == 1 && book.trouble != nil)
}

@MainActor @Test func theStarterCountsFromWhenItWasFed() async {
    let (folder, alarms) = (freshFolder(), FakeAlarms())
    let book = TimerBook(folder: folder, alarms: alarms)
    var told: [String] = []
    book.onStart = { told.append($0.title) }
    book.adjust(.starter, -1)
    #expect(book.minutes(of: .starter) == 345)
    await book.start(.starter, from: t0.addingTimeInterval(-7200), now: t0)
    let ends = t0.addingTimeInterval(345 * 60 - 7200)
    #expect(book.timer(of: .starter)?.endsAt == ends && book.timer(of: .starter)?.startedAt == t0.addingTimeInterval(-7200))
    #expect(Array(alarms.set.values) == [ends] && told == ["STARTER"])
    #expect(book.recents.isEmpty)
    // One at a time, and the same one after the app was away.
    await book.start(.starter, from: t0, now: t0)
    let again = TimerBook(folder: folder, alarms: alarms)
    #expect(again.timers.count == 1 && again.timer(of: .starter) == book.timer(of: .starter) && again.minutes(of: .starter) == 345)
    again.remove(again.timer(of: .starter)!, now: t0)
    #expect(again.timer(of: .starter) == nil && again.timers.isEmpty && alarms.set.isEmpty)
    #expect(again.runs(of: .starter, at: t0).isEmpty) // a slip
    // Fed so long ago that it would have rung.
    await again.start(.starter, from: t0.addingTimeInterval(-345 * 60), now: t0)
    #expect(again.timer(of: .starter) == nil && alarms.set.isEmpty)
}

@MainActor @Test func theStarterIsOfNoBake() async {
    let book = TimerBook(folder: freshFolder(), alarms: FakeAlarms())
    var baked: [BakeRecord] = []
    book.onBaked = { baked.append($0) }
    await book.start(.starter, from: t0, now: t0)
    #expect(!book.bake.isUnderWay && !book.line(at: t0).isUnderWay && book.steps.isEmpty)
    // A bake begins and ends beside it, and leaves it be.
    await book.startStep(Bake.steps[2], now: t0.addingTimeInterval(60))
    #expect(book.timer(of: .starter) != nil && book.steps.map(\.title) == ["COIL FOLD 1"])
    await book.startStep(Bake.steps[3], now: t0.addingTimeInterval(1800))
    #expect(baked.first?.laps.map(\.run.title) == ["COIL FOLD 1"])
    #expect(book.timers == [book.timer(of: .starter)])
    book.remove(book.timer(of: .starter)!, now: t0.addingTimeInterval(1900))
    #expect(book.timers.isEmpty && !book.bake.isUnderWay)
    // Ripe early: when it fermented is kept for the graph.
    #expect(book.runs(of: .starter, at: t0) == [TimerRun(title: "STARTER", from: t0, to: t0.addingTimeInterval(1900))])
}

@MainActor @Test func aStepGivenLongerIsTheSameStep() async {
    let (folder, alarms) = (freshFolder(), FakeAlarms())
    let book = TimerBook(folder: folder, alarms: alarms)
    var told: [String] = []
    var baked: [BakeRecord] = []
    book.onStart = { told.append("+\($0.minutes)") }
    book.onRemove = { told.append("-\($0.minutes)") }
    book.onBaked = { baked.append($0) }
    await book.startStep(Bake.steps[2], now: t0)
    await book.start(.starter, from: t0, now: t0)
    let fold = book.timers.first { $0.title == "COIL FOLD 1" }!
    await book.extend(fold, by: 25, now: t0.addingTimeInterval(1200))
    let longer = book.timers.first { $0.title == "COIL FOLD 1" }!
    #expect(longer.minutes == 85 && longer.startedAt == t0 && book.timers.count == 2)
    #expect(alarms.set[fold.id] == nil && alarms.set[longer.id] == t0.addingTimeInterval(85 * 60))
    #expect(told == ["+60", "+360", "-60", "+85"])
    let line = book.line(at: t0.addingTimeInterval(1200))
    #expect(line.rows[2].place == .running(longer) && line.folds == 0)
    #expect(book.steps.map(\.to) == [longer.endsAt])
    await book.extend(book.timer(of: .starter)!, by: 60, now: t0.addingTimeInterval(1200))
    #expect(book.timer(of: .starter)?.minutes == 420 && book.runs(of: .starter, at: t0).last?.to == t0.addingTimeInterval(420 * 60))
    #expect(TimerBook(folder: folder, alarms: alarms).timer(of: .starter) == book.timer(of: .starter))
    // One that rang, or that is gone, stays as it is.
    await book.extend(longer, by: 5, now: longer.endsAt)
    await book.extend(fold, by: 5, now: t0.addingTimeInterval(1200))
    #expect(book.timers.map(\.minutes) == [85, 420])
    await book.startStep(Bake.steps[3], now: longer.endsAt)
    #expect(baked.first?.folds == 1 && baked.first?.laps.map(\.run) == [TimerRun(title: "COIL FOLD 1", from: t0, to: longer.endsAt)])
}

@MainActor @Test func noLongerAlarmLeavesTheOldOne() async {
    let alarms = FakeAlarms()
    let book = TimerBook(folder: freshFolder(), alarms: alarms)
    await book.startStep(Bake.steps[2], now: t0)
    let before = book.timers
    alarms.refuse = .tooMany
    await book.extend(before[0], by: 25, now: t0)
    #expect(book.timers == before && alarms.set[before[0].id] != nil && book.trouble != nil)
}

@MainActor @Test func aPizzasRisesAreOfOneDough() async {
    let (folder, alarms) = (freshFolder(), FakeAlarms())
    let book = TimerBook(folder: folder, alarms: alarms)
    func at(_ minutes: Double) -> Date { t0.addingTimeInterval(minutes * 60) }
    #expect(book.minutes(of: .pizza) == 120)
    await book.start(.pizza, from: at(-10), now: at(0))
    await book.start(.starter, from: at(0), now: at(0)) // each its own
    let dough = book.timer(of: .pizza)!
    #expect(dough.title == "PIZZA RISE" && dough.endsAt == at(110) && book.timers.count == 2)
    #expect(!book.bake.isUnderWay && book.steps.isEmpty)
    // Rang, put away, and the balls after it: both are on the graph.
    book.remove(dough, now: at(115))
    await book.start(.pizza, from: at(125), now: at(125))
    #expect(book.runs(of: .pizza, at: at(130)).map(\.from) == [at(-10), at(125)])
    // A slip takes its own away only.
    book.remove(book.timer(of: .pizza)!, now: at(125.5))
    #expect(book.runs(of: .pizza, at: at(130)).map(\.to) == [at(110)])
    let again = TimerBook(folder: folder, alarms: alarms)
    #expect(again.runs(of: .pizza, at: at(130)).count == 1 && again.timer(of: .starter) == book.timer(of: .starter))
    // Eaten: off the graph, and the next one begins alone.
    #expect(again.runs(of: .pizza, at: at(110 + 181)).isEmpty)
    await again.start(.pizza, from: at(400), now: at(400))
    #expect(again.runs(of: .pizza, at: at(400)).count == 1)
}

@MainActor @Test func aStarterFromBeforeThePizzaIsKept() async throws {
    let (folder, alarms) = (freshFolder(), FakeAlarms())
    let id = UUID()
    let timer = KitchenTimer(id: id, title: "STARTER", minutes: 345, endsAt: t0)
    struct Old: Encodable {
        let timers: [KitchenTimer], recents: [Recent], bake = "", pizza = ""
        let starterMinutes = 345, starterTimer: UUID, starterRun: TimerRun
    }
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let run = TimerRun(title: "STARTER", from: timer.startedAt, to: t0)
    try JSONEncoder().encode(Old(timers: [timer], recents: [], starterTimer: id, starterRun: run))
        .write(to: folder.appending(path: "gina.json"))
    let book = TimerBook(folder: folder, alarms: alarms)
    #expect(book.timer(of: .starter) == timer && book.minutes(of: .starter) == 345)
    #expect(book.runs(of: .starter, at: t0) == [run])
}

@MainActor @Test func theBulkCountsFromTheDoughsFirstStep() async {
    let book = TimerBook(folder: freshFolder(), alarms: FakeAlarms())
    #expect(book.bulkFrom == nil)
    await book.startStep(Bake.steps[0], now: t0)
    #expect(book.bulkFrom == nil) // the preferment isn't of it
    await book.startStep(Bake.steps[1], now: t0.addingTimeInterval(1200))
    await book.startStep(Bake.steps[2], now: t0.addingTimeInterval(3000))
    #expect(book.bulkFrom == t0.addingTimeInterval(1200))
    await book.startStep(Bake.steps[3], now: t0.addingTimeInterval(6600))
    #expect(book.bulkFrom == nil)
}
