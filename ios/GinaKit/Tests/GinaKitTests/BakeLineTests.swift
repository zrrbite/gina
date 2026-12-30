import Foundation
import Testing

@testable import GinaKit

@MainActor private final class Quiet: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

private let t0 = Date(timeIntervalSince1970: 1_000_000)
private func minutes(_ n: Double) -> Date { t0.addingTimeInterval(n * 60) }

@MainActor private func freshBook(_ folder: URL = .temporaryDirectory.appending(path: UUID().uuidString)) -> TimerBook {
    TimerBook(folder: folder, alarms: Quiet())
}

/// The places as words; a running step by its timer's title.
private func words(_ line: BakeLine) -> [String] {
    line.rows.map {
        if case .running(let timer) = $0.place { timer.title } else { "\($0.place)" }
    }
}

@MainActor @Test func aBakeGoesDownTheLine() async {
    let book = freshBook()
    #expect(words(book.line(at: t0)) == ["ready", "later", "later", "later"] && !book.line(at: t0).isUnderWay)
    await book.startStep(Bake.steps[0], now: t0)
    #expect(words(book.line(at: t0)) == ["PREFERMENT", "next", "later", "later"])
    // It rings: the next one is ready, whether the timer is put away or not.
    #expect(words(book.line(at: minutes(20))) == ["done", "ready", "later", "later"])
    book.remove(book.timers[0], now: minutes(21))
    #expect(words(book.line(at: minutes(21))) == ["done", "ready", "later", "later"])
    await book.startStep(Bake.steps[1], now: minutes(21))
    // Not put away, but the next one started: it goes by itself.
    await book.startStep(Bake.steps[2], now: minutes(60))
    #expect(words(book.line(at: minutes(60))) == ["done", "done", "COIL FOLD 1", "next"])
    #expect(book.line(at: minutes(60)).folds == 0 && book.timers.count == 1)
    #expect(words(book.line(at: minutes(120))) == ["done", "done", "ready", "choice"])
    #expect(book.line(at: minutes(120)).folds == 1)
}

@MainActor @Test func theFridgeEndsItUntilTheNextBake() async {
    let folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let book = freshBook(folder)
    await book.startStep(Bake.steps[2], now: t0)
    await book.startStep(Bake.steps[2], now: minutes(60))
    await book.startStep(Bake.steps[3], now: minutes(120))
    let again = freshBook(folder) // and after a restart
    let line = again.line(at: minutes(120))
    #expect(words(line) == ["skipped", "skipped", "done", "over"] && line.folds == 2 && line.isUnderWay)
    again.newBake()
    #expect(words(again.line(at: minutes(120))) == ["ready", "later", "later", "later"])
    #expect(again.line(at: minutes(120)).folds == 0)
}

@MainActor @Test func aFoldCutShortByTheFridgeIsNotCounted() async {
    let book = freshBook()
    await book.startStep(Bake.steps[2], now: t0)
    await book.startStep(Bake.steps[3], now: minutes(10))
    #expect(words(book.line(at: minutes(10)))[2] == "skipped" && book.line(at: minutes(10)).folds == 0)
}

@MainActor @Test func skippedStepsAreSeenAndCanBeGoneBackTo() async {
    let book = freshBook()
    await book.startStep(Bake.steps[1], now: t0)
    #expect(words(book.line(at: t0)) == ["skipped", "FIRST STRETCH", "next", "later"])
    await book.startStep(Bake.steps[0], now: t0)
    #expect(words(book.line(at: t0)) == ["PREFERMENT", "next", "later", "later"])
}

@MainActor @Test func aStepCanBeLeftOutWithoutStartingTheNext() async {
    let book = freshBook()
    book.skipStep(now: t0)
    #expect(words(book.line(at: t0)) == ["skipped", "ready", "later", "later"] && book.timers.isEmpty)
    #expect(!book.line(at: t0).isUnderWay) // the recipe can still be set
    await book.startStep(Bake.steps[1], now: t0)
    #expect(book.line(at: t0).isUnderWay)
    book.skipStep(now: minutes(5)) // it runs: there is nothing to leave out
    #expect(words(book.line(at: minutes(5))) == ["skipped", "FIRST STRETCH", "next", "later"])
    book.remove(book.timers[0], now: minutes(5))
    book.skipStep(now: minutes(6))
    #expect(words(book.line(at: minutes(6))) == ["skipped", "skipped", "ready", "later"])
    book.skipStep(now: minutes(7)) // the folds end with the fridge
    #expect(words(book.line(at: minutes(7))) == ["skipped", "skipped", "ready", "later"])
}

@MainActor @Test func skippingAfterOneThatRangPutsItAway() async {
    let book = freshBook()
    await book.startStep(Bake.steps[0], now: t0)
    book.skipStep(now: minutes(21))
    #expect(words(book.line(at: minutes(21))) == ["done", "skipped", "ready", "later"] && book.timers.isEmpty)
}

@MainActor @Test func aStoppedStepIsReadyAgain() async {
    let book = freshBook()
    await book.startStep(Bake.steps[0], now: t0)
    await book.startStep(Bake.steps[1], now: minutes(20))
    book.remove(book.timers[0], now: minutes(25))
    #expect(words(book.line(at: minutes(25))) == ["done", "ready", "later", "later"])
    // Skipped after all.
    await book.startStep(Bake.steps[2], now: minutes(26))
    #expect(words(book.line(at: minutes(26))) == ["done", "skipped", "COIL FOLD 1", "next"])
}

@MainActor @Test func aBakeLeftAloneGoesOnUntilItIsEnded() async {
    // No timer for more than half a day, on the counter overnight: the dough
    // ferments on, and so does its bake, until it goes into the fridge or is stopped.
    let book = freshBook()
    await book.startStep(Bake.steps[2], now: t0)
    book.wake(now: minutes(14 * 60))
    #expect(book.line(at: minutes(14 * 60)).isUnderWay && book.bake.isUnderWay)
    #expect(book.fermentation(at: minutes(14 * 60))?.wholeS == 14 * 3600.0)
    book.stopBake(now: minutes(14 * 60))
    #expect(!book.line(at: minutes(14 * 60)).isUnderWay && book.fermentation(at: minutes(14 * 60)) == nil)
}
