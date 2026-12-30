import Foundation
import Testing

@testable import GinaKit

@MainActor private final class Mute: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

private func at(_ minutes: Double) -> Date { Date(timeIntervalSince1970: 1_000_000 + minutes * 60) }

private func box(_ celsius: (Int) -> Double, to end: Int) -> BoxReadings {
    BoxReadings(low: 25, high: 29, minutes: (0..<end).map { .init(at: at(Double($0)), celsius: celsius($0)) })
}

@MainActor private func fresh(_ folder: URL = .temporaryDirectory.appending(path: UUID().uuidString)) -> TimerBook {
    TimerBook(folder: folder, alarms: Mute())
}

/// The starter in at 0, a stretch, and folds at 50, 110 and 170.
@MainActor private func folding(_ book: TimerBook) async {
    for (step, minute) in [(0, 0.0), (1, 20), (2, 50), (2, 110), (2, 170)] { await book.startStep(Bake.steps[step], now: at(minute)) }
}

@Test func theJarAndTheClockAreOneCurve() {
    let aim = BulkAim()
    #expect(abs(aim.risen(after: 330) - 30) < 0.001 && aim.risen(after: 0) == 0)
    #expect(aim.risen(after: 170) < 3 && aim.risen(after: 230) > 3) // from the third fold on
    #expect(abs(aim.risen(after: 330) - aim.risen(after: 270) - 20 * 0.8) < 3)
    for risen in [3, 12, 26, 30, 45] { #expect(abs(aim.risen(after: aim.done(risen: risen)) - Double(risen)) < 0.001) }
    #expect(aim.done(risen: 0) == aim.done(risen: 3))
}

@MainActor @Test func theBulkGoesByTheClockAndTheBox() async throws {
    let book = fresh()
    #expect(book.bulk(at: at(0), box: nil) == nil)
    await folding(book)
    let warm = try #require(book.bulk(at: at(180), box: nil))
    #expect(try abs(warm.done - 180) < 0.01 && abs(#require(warm.readyAt).timeIntervalSince(at(330))) < 1)
    #expect(!warm.isReady && warm.jar == nil && warm.cooling == 0)
    #expect(book.bulk(at: at(180), box: box({ _ in 27 }, to: 180)) == warm)
    // An hour 5° too cold is half an hour, and what is left takes twice as long.
    let cold = try #require(book.bulk(at: at(180), box: box({ $0 < 120 ? 27 : 20 }, to: 180)))
    #expect(try abs(cold.done - 150) < 1.5 && abs(#require(cold.readyAt).timeIntervalSince(at(540))) < 240)
    // Warm again, it only has that to catch up on.
    let again = try #require(book.bulk(at: at(240), box: box({ (120..<180).contains($0) ? 20 : 27 }, to: 240)))
    #expect(abs(try #require(again.readyAt).timeIntervalSince(at(360))) < 120)
    let hot = try #require(book.bulk(at: at(180), box: box({ $0 < 120 ? 27 : 34 }, to: 180)))
    #expect(try hot.done > 230 && #require(hot.readyAt) < at(240))
    let over = try #require(book.bulk(at: at(331), box: nil))
    #expect(over.isReady && over.readyAt == nil && over.share == 1)
}

@MainActor @Test func theJarPutsItRight() async throws {
    let folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let book = fresh(folder)
    await folding(book)
    #expect(try !#require(book.bulk(at: at(170), box: nil)).canRead)
    #expect(try #require(book.bulk(at: at(230), box: nil)).canRead)
    #expect(book.expectedInJar(at: at(230), box: nil) == 8 && book.freshJar(at: at(230)) == nil)
    for minute in [230.0, 231] { book.adjustJar(1, box: nil, now: at(minute)) }
    #expect(book.jars == [JarReading(at: at(230), risen: 12)]) // one reading, put right
    #expect(book.expectedInJar(at: at(231), box: nil) == 8) // by what came before it
    let ahead = try #require(book.bulk(at: at(245), box: nil))
    #expect(ahead.jar?.risen == 12 && abs(ahead.done - 273) < 2)
    #expect(abs(try #require(ahead.readyAt).timeIntervalSince(at(302))) < 120)
    #expect(abs(try #require(book.bulk(at: at(245), box: nil, byJar: false)?.readyAt).timeIntervalSince(at(330))) < 1)
    // Later it is another one, and a slip is taken back.
    book.adjustJar(-1, box: nil, now: at(290))
    #expect(book.jars.count == 2)
    book.forgetJar(now: at(291))
    book.forgetJar(now: at(291))
    #expect(book.jars.count == 1 && fresh(folder).jars == book.jars)
    // The alarm hasn't moved, and the record keeps the jar.
    #expect(book.timers.map(\.endsAt) == [at(230)])
    var baked: [BakeRecord] = []
    book.onBaked = { baked.append($0) }
    await book.startStep(Bake.steps[3], now: at(300))
    let record = try JSONDecoder().decode(BakeRecord.self, from: JSONEncoder().encode(try #require(baked.first)))
    #expect(record.jars?.map(\.risen) == [12] && book.jars.isEmpty && book.bulk(at: at(301), box: nil) == nil)
    #expect(BakeComparison(record, record).lines.contains { $0.name == "RISEN IN THE JAR" })
    #expect(book.reopen(record, now: at(310)) && book.jars == record.jars)
    // The next has none of it.
    book.stopBake(now: at(320))
    await folding(book)
    #expect(book.jars.isEmpty)
}

@MainActor @Test func theFridgeIsInTheBulk() async throws {
    let book = fresh()
    await folding(book)
    book.pauseBake(now: at(190))
    let night = try #require(book.bulk(at: at(900), box: box({ $0 < 190 ? 27 : 10 }, to: 900))) // the empty box says nothing
    #expect(night.cooling > 30 && abs(night.done - 190 - Double(night.cooling)) < 4)
    #expect(night.warm == 190) // by the clock, whatever the rest is rounded to
    let ready = try #require(night.readyAt)
    #expect(ready > at(900 + 330 - night.done))
    await book.takeOut(now: at(900))
    let out = try #require(book.bulk(at: at(900), box: nil))
    #expect(abs(try #require(out.readyAt).timeIntervalSince(ready)) < 120)
    let later = try #require(book.bulk(at: at(960), box: nil))
    #expect(try later.warmingUp > 0 && later.warmingUp < 60 && abs(#require(later.readyAt).timeIntervalSince(ready)) < 180)
    // A jar read then has counted all of it.
    book.adjustJar(1, box: nil, now: at(960))
    let read = try #require(book.bulk(at: at(960), box: nil))
    #expect(read.cooling == 0 && read.warmingUp == 0 && read.jar != nil)
}

@MainActor @Test func theAimIsKept() async throws {
    let folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let book = fresh(folder)
    await folding(book)
    book.adjustAim(minutes: 2)
    book.adjustAim(risen: -1)
    #expect(book.aim.minutes == 360 && book.aim.risen == 25 && fresh(folder).aim == book.aim)
    #expect(abs(try #require(book.bulk(at: at(100), box: nil)?.readyAt).timeIntervalSince(at(360))) < 1)
    book.stopBake(now: at(110))
    #expect(book.aim.minutes == 360)
    // A bake begun with an earlier app has neither.
    let file = folder.appending(path: "gina.json")
    var saved = try #require(try JSONSerialization.jsonObject(with: Data(contentsOf: file)) as? [String: Any])
    (saved["aim"], saved["jars"]) = (nil, nil)
    try JSONSerialization.data(withJSONObject: saved).write(to: file)
    #expect(fresh(folder).aim == BulkAim() && fresh(folder).jars.isEmpty)
}

@MainActor @Test func aBakeThatIsOverTellsAllOfIt() async throws {
    let book = fresh()
    var baked: [BakeRecord] = []
    book.onBaked = { baked.append($0) }
    for (step, minute) in [(0, 0.0), (1, 20), (2, 50)] { await book.startStep(Bake.steps[step], now: at(minute)) }
    book.pauseBake(now: at(80))
    #expect(book.boxWanted == DateInterval(start: at(0), end: at(80))) // the preferment too
    book.keep(BoxReadings(low: 25, high: 29, minutes: (0..<80).map { .init(at: at(Double($0)), celsius: 23) }),
              for: try #require(book.boxWanted))
    await book.takeOut(now: at(700))
    book.measured(12, now: at(760))
    await book.startStep(Bake.steps[2], now: at(900))
    book.adjustJar(1, box: nil, now: at(905))
    let risen = try #require(book.jars.last).risen
    let last = try #require(book.bulk(at: at(960), box: nil))
    await book.startStep(Bake.steps[3], now: at(960))
    let bake = try JSONDecoder().decode(BakeRecord.self, from: JSONEncoder().encode(try #require(baked.first)))
    // As the page had it the moment before.
    let progress = try #require(bake.progress)
    #expect(abs(progress.done - last.done) < 0.01 && progress.aim == last.aim && progress.jar == last.jar)
    #expect(bake.events.map(\.what) == [
        .step("PREFERMENT"), .step("FIRST STRETCH"), .step("COIL FOLD 1"), .pause, .step("COIL FOLD 1"),
        .dough(12), .notDone("COIL FOLD 2"), .jar(risen), .over, // it had time on top still
    ])
    #expect(bake.events.map(\.minutes) == [20, 30, 30, 620, 135, nil, 60, nil, nil]) // until each rang
    #expect(bake.folds == 1 && bake.foldsDone.map(\.number) == [1] && bake.foldsDone.map(\.at) == [at(835)])
    #expect(bake.boxInBulk?.celsius == 23 && bake.boxInBulk?.right == 0)
    // Its box average is of the bulk, as before: the preferment isn't of it.
    #expect(BakeComparison(bake, bake).left.count == 60)
    // One kept before there was an aim has no bar, and its events all the same.
    let old = BakeRecord(flourG: 400, waterPct: 80, folds: 0, laps: Array(bake.laps.prefix(2)), fridgeAt: at(60))
    let whole = BakeRecord(flourG: 400, waterPct: 80, folds: 2, laps: bake.laps, fridgeAt: at(960))
    #expect(whole.foldsDone.map(\.at) == [at(835), at(960)] && whole.events.map(\.what).suffix(2) == [.step("COIL FOLD 2"), .over])
    #expect(old.progress == nil && old.events.map(\.what) == [.step("PREFERMENT"), .step("FIRST STRETCH"), .over])
}
