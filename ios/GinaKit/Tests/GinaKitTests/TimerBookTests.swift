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

@MainActor @Test func whatIsOverIsKeptForTwoDays() async {
    let folder = freshFolder()
    let book = TimerBook(folder: folder, alarms: FakeAlarms())
    func at(_ minutes: Double) -> Date { t0.addingTimeInterval(minutes * 60) }
    for title in ["SLIP", "RICE", "EGG"] { await book.start(title: title, minutes: title == "EGG" ? 5 : 12, now: t0) }
    func remove(_ title: String, _ minutes: Double) {
        if let timer = book.timers.first(where: { $0.title == title }) { book.remove(timer, now: at(minutes)) }
    }
    remove("SLIP", 0.5)
    remove("EGG", 7) // rang at 5
    remove("RICE", 9) // before its end
    let kept = [TimerRun(title: "EGG", from: t0, to: at(5)), TimerRun(title: "RICE", from: t0, to: at(9))]
    #expect(book.past == kept)
    #expect(TimerBook(folder: folder, alarms: FakeAlarms()).past == kept)
    await book.start(title: "OVEN", minutes: 10, now: at(2890))
    remove("OVEN", 2900)
    #expect(book.past.map(\.title) == ["OVEN"])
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
