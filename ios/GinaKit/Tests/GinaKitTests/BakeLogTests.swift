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

@MainActor @Test func aBakeHasItsStars() {
    let folder = freshFolder()
    let log = BakeLog(folder: folder)
    let bake = record(100)
    log.add(bake)
    log.rate(bake, 4)
    #expect(BakeLog(folder: folder).bakes.first?.stars == 4)
    log.rate(bake, 6)
    #expect(log.bakes.first?.stars == 4)
    log.rate(bake, 4)
    #expect(log.bakes.first?.stars == nil)
}

@Test func twoBakesSideBySide() {
    func lap(_ step: Int, _ title: String, _ from: Double, _ to: Double) -> BakeRecord.Lap {
        .init(step: step, run: TimerRun(title: title, from: at(from), to: at(to)))
    }
    let one = BakeRecord(flourG: 500, waterPct: 75, folds: 2, laps: [
        lap(0, "PREFERMENT", -20, 0), lap(1, "FIRST STRETCH", 0, 30),
        lap(2, "COIL FOLD 1", 30, 90), lap(2, "COIL FOLD 2", 90, 150),
    ], fridgeAt: at(150), box: BoxReadings(low: 25, high: 29, minutes: [
        .init(at: at(0), celsius: 24.96), .init(at: at(1), celsius: 24.9),
        .init(at: at(30), celsius: 27), .init(at: at(60), celsius: 27.1),
    ]))
    let two = BakeRecord(flourG: 500, waterPct: 80, folds: 1, laps: [lap(1, "FIRST STRETCH", 1000, 1045), lap(2, "COIL FOLD 1", 1045, 1105)],
                         fridgeAt: at(1200))
    let both = BakeComparison(one, two)
    func line(_ name: String) -> [String?]? { both.lines.first { $0.name == name }.map { [$0.left, $0.right] } }
    #expect(both.lines.map(\.name) == ["BULK", "COIL FOLDS", "BOX AVERAGE", "IN THE GREEN", "FLOUR", "WATER",
                                       "PREFERMENT", "FIRST STRETCH", "COIL FOLD 1", "COIL FOLD 2"])
    #expect(line("BULK") == [Kitchen.length(minutes: 150), Kitchen.length(minutes: 200)])
    #expect(line("BOX AVERAGE") == ["26.0°", nil] && line("IN THE GREEN") == ["75 %", nil]) // 24.96 reads 25.0
    #expect(line("FIRST STRETCH") == [Kitchen.length(minutes: 30), Kitchen.length(minutes: 45)])
    #expect(line("COIL FOLD 2") == [Kitchen.length(minutes: 60), nil])
    #expect(both.lines.first { $0.name == "FLOUR" }?.isSame == true)
    #expect(both.left.map(\.run) == [0, 0, 1, 2] && both.left[2].hours == 0.5 && both.right.isEmpty)
}
