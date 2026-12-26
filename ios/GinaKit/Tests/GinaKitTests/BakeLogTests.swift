import Foundation
import ProofingKit
import Testing

@testable import GinaKit
@testable import GinaViews

@MainActor private final class Quiet: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

private let t0 = Date(timeIntervalSince1970: 1_000_000)
private func at(_ minutes: Double) -> Date { t0.addingTimeInterval(minutes * 60) }
private func freshFolder() -> URL {
    FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)")
}

@MainActor @Test func aBakeIsKeptWhenItGoesIntoTheFridge() async throws {
    let folder = freshFolder()
    var baked: [BakeRecord] = []
    func book() -> TimerBook {
        let book = TimerBook(folder: folder, alarms: Quiet())
        book.onBaked = { baked.append($0) }
        return book
    }
    let first = book()
    await first.startStep(Bake.steps[0], now: at(0))
    await first.startStep(Bake.steps[1], now: at(300))
    await first.startStep(Bake.steps[2], now: at(320)) // before the stretch had rung
    let second = book() // after a restart
    await second.startStep(Bake.steps[2], now: at(390)) // ten minutes after the fold rang
    second.remove(second.timers[0], now: at(391)) // a slip
    await second.startStep(Bake.steps[2], now: at(392))
    await second.startStep(Bake.steps[3], now: at(455))
    let bake = try #require(baked.first)
    #expect(baked.count == 1 && second.kept == bake.id && bake.folds == 2)
    #expect(bake.flourG == second.bake.flourG && bake.waterPct == second.bake.waterPct)
    #expect(bake.laps.map(\.step) == [0, 1, 2, 2])
    #expect(bake.laps[1].run.to == at(320) && bake.laps[2].run.to == at(380))
    #expect(bake.bulk == DateInterval(start: at(300), end: at(455))) // without the preferment
    // The steps done stay ticked until the next.
    #expect(second.line(at: at(456)).rows.map(\.place) == [.done, .done, .done, .over])
    // The next bake has nothing of this one.
    await second.startStep(Bake.steps[2], now: at(2000))
    await second.startStep(Bake.steps[3], now: at(2030))
    #expect(baked.count == 2 && baked[1].laps.map(\.run.from) == [at(2000)])
}

@MainActor @Test func theFridgeAloneIsNoBake() async {
    let book = TimerBook(folder: freshFolder(), alarms: Quiet())
    book.onBaked = { _ in Issue.record("nothing was baked") }
    await book.startStep(Bake.steps[3], now: t0)
    #expect(book.kept == nil)
}

private func record(_ fridge: Double) -> BakeRecord {
    BakeRecord(flourG: 400, waterPct: 80, folds: 1,
               laps: [.init(step: 2, run: TimerRun(title: "COIL FOLD 1", from: at(fridge - 60), to: at(fridge)))],
               fridgeAt: at(fridge))
}

@MainActor @Test func theBakesComeBackNewestFirst() throws {
    let folder = freshFolder()
    let log = BakeLog(folder: folder)
    let (old, new) = (record(100), record(5000))
    log.add(new)
    log.add(old)
    // The box is asked for the one it still knows of.
    #expect(log.waiting(now: at(5001))?.id == new.id && log.waiting(now: at(5000 + 721)) == nil)
    let box = BoxReadings(low: 25, high: 29, minutes: [.init(at: at(4950), celsius: 27)])
    log.keep(box, for: new)
    #expect(log.waiting(now: at(5001)) == nil)
    let again = BakeLog(folder: folder)
    #expect(again.bakes.map(\.id) == [new.id, old.id] && again.bakes.first?.box == box && again.trouble == nil)
    again.remove(new)
    #expect(BakeLog(folder: folder).bakes.map(\.id) == [old.id])
}

@MainActor @Test func bakesThatCannotBeReadAreNotWrittenOver() throws {
    let folder = freshFolder()
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let file = folder.appending(path: "bakes.json")
    try Data("not a log".utf8).write(to: file)
    let log = BakeLog(folder: folder)
    #expect(log.trouble != nil)
    log.add(record(0))
    #expect(try String(contentsOf: file, encoding: .utf8) == "not a log")
}

@MainActor @Test func aBakeHasTheBoxsMinutesInItsTime() throws {
    let minutes = [0, 60, 120, 180].map { "[\(Int(t0.timeIntervalSince1970) + $0 * 60), \(25 + $0 / 60)]" }
    let json = #"{"now": \#(Date.now.timeIntervalSince1970), "low": 25, "high": 29, "sensors": [{"id": "box", "name": "Box", "celsius": 27, "readAt": 0, "minutes": [\#(minutes.joined(separator: ","))]}]}"#
    let reading = try JSONDecoder().decode(ProofingReading.self, from: Data(json.utf8))
    // By age, so to within the time the decoding took.
    let kept = BoxForBakes.readings(reading, in: DateInterval(start: at(30), end: at(150)))
    #expect(kept.minutes.map(\.celsius) == [26, 27] && kept.low == 25 && kept.high == 29)
}
