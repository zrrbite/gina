import Foundation
import Testing

@testable import GinaKit

@MainActor private final class Rung: Alarms {
    var set: Set<UUID> = []
    var fails = false
    func ring(_ id: UUID, title: String, at date: Date) async throws {
        if fails { throw AlarmTrouble.notAllowed }
        set.insert(id)
    }
    func cancel(_ id: UUID) { set.remove(id) }
}

private func at(_ minutes: Double) -> Date { Date(timeIntervalSince1970: 1_000_000 + minutes * 60) }

@MainActor private func freshBook(_ alarms: Rung? = nil, _ folder: URL = .temporaryDirectory.appending(path: UUID().uuidString)) -> TimerBook {
    TimerBook(folder: folder, alarms: alarms ?? Rung())
}

/// A stretch and two folds, the second begun at 90.
@MainActor private func folding(_ book: TimerBook) async {
    for (step, minute) in [(1, 0.0), (2, 30), (2, 90)] { await book.startStep(Bake.steps[step], now: at(minute)) }
}

@Test func aDoughWarmsUpSlowly() throws {
    // As the calculation it stands for: half a kilo 3 hours, one 5 and two 8½.
    #expect(abs(DoughHeat.warmMinutes(grams: 500) - 171) < 5)
    #expect(abs(DoughHeat.warmMinutes(grams: 1000) - 298) < 5)
    #expect(abs(DoughHeat.warmMinutes(grams: 2000) - 519) < 5)
    let heat = DoughHeat(at: at(0), celsius: 3, toward: 27, tauS: DoughHeat.tauS(warmMinutes: 300))
    #expect(abs(heat.celsius(at: at(300)) - 25) < 0.01)
    #expect(abs(try #require(heat.warmAt(from: at(10))).timeIntervalSince(at(300))) < 1)
    #expect(heat.warmAt(from: at(300)) == nil && heat.extraMinutes(for: 60, from: at(300)) == 0)
    // The later it starts, the less a step gets on top; and a long one no more than the dough lost in all.
    let extra = [0.0, 60, 120, 240].map { heat.extraMinutes(for: 60, from: at($0)) }
    #expect(extra == extra.sorted(by: >) && extra[0] > 120 && extra[0] < 240 && extra[3] < 20)
    #expect(heat.extraMinutes(for: 600, from: at(0)) == heat.extraMinutes(for: 1200, from: at(0)))
    // On its way into the cold it goes on for a while, and then hardly.
    let cold = DoughHeat(at: at(0), celsius: 27, toward: 3, tauS: heat.tauS)
    #expect(cold.done(from: at(0), to: at(60)) > 30 && cold.done(from: at(600), to: at(660)) < 5)
}

@MainActor @Test func aBakeWaitsInTheFridgeAndGoesOn() async throws {
    let alarms = Rung(), folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let book = freshBook(alarms, folder)
    var baked: [BakeRecord] = [], removed: [String] = []
    book.onBaked = { baked.append($0) }
    book.onRemove = { removed.append($0.title) }
    book.pauseBake(now: at(-1)) // no bake
    #expect(book.pause == nil)
    await folding(book)
    book.pauseBake(now: at(115))
    let pause = try #require(book.pause)
    #expect(pause.title == "COIL FOLD 2" && pause.minutesLeft == 35)
    #expect(alarms.set.isEmpty && removed.last == "COIL FOLD 2" && baked.isEmpty)
    let line = book.line(at: at(200))
    #expect(line.rows.map(\.place) == [.skipped, .done, .paused(pause), .next] && line.folds == 1 && line.isUnderWay && line.canStop)
    #expect(book.bulkS(at: at(700)) == 6900.0) // it stands still
    // A night, and a restart: it isn't forgotten.
    let again = freshBook(alarms, folder)
    again.onBaked = { baked.append($0) }
    again.wake(now: at(115 + 20 * 60))
    #expect(again.line(at: at(1315)) == book.line(at: at(1315)) && again.pause == pause)
    let out = 115 + 14 * 60.0
    let extra = again.extraMinutes(for: 35, at: at(out))
    #expect(extra > 90 && extra % 5 == 0)
    await again.takeOut(now: at(out))
    let timer = try #require(again.timers.first)
    #expect(again.pause == nil && again.timers.count == 1 && timer.title == "COIL FOLD 2")
    #expect(timer.endsAt == at(out + 35 + Double(extra)) && alarms.set == [timer.id])
    #expect(again.given(Bake.steps[2]) == 35 + extra) // the box's pace goes by that
    #expect(again.line(at: at(out)).rows[2].place == .running(timer) && again.line(at: at(out)).folds == 1)
    // It rang in the evening: nothing ends the bake for the night it was away.
    again.wake(now: at(out + 300))
    #expect(again.line(at: at(out + 300)).folds == 2 && again.line(at: at(out + 300)).isUnderWay)
    // The next fold has less on top.
    let later = again.extraMinutes(for: 60, at: at(out + 35 + Double(extra)))
    #expect(later < extra)
    let third = out + 35 + Double(extra)
    await again.startStep(Bake.steps[2], now: at(third))
    #expect(again.timers.first?.minutes == 60 + later && again.timers.first?.title == "COIL FOLD 3")
    await again.startStep(Bake.steps[3], now: at(third + 100))
    let bake = try #require(baked.first)
    #expect(bake.folds == 3 && bake.pauses == [DateInterval(start: at(115), end: at(out))])
    #expect(bake.laps.map(\.run.title) == ["FIRST STRETCH", "COIL FOLD 1", "COIL FOLD 2", "COIL FOLD 2", "COIL FOLD 3"])
    #expect(bake.pausedS == 14 * 3600 && bake.bulkS == (third + 100 - 14 * 60) * 60)
    #expect(try JSONDecoder().decode(BakeRecord.self, from: JSONEncoder().encode(bake)) == bake)
    // And the next bake has nothing of it.
    await again.startStep(Bake.steps[2], now: at(third + 3000))
    #expect(again.timers.first?.minutes == 60 && again.warming(at: at(third + 3000)) == nil)
}

@MainActor @Test func aPauseBetweenTwoSteps() async throws {
    let book = freshBook()
    await folding(book)
    book.pauseBake(now: at(155)) // it rang, and wasn't put away
    let pause = try #require(book.pause)
    #expect(pause.title == nil && book.timers.isEmpty && book.line(at: at(155)).folds == 2)
    #expect(book.line(at: at(155)).rows.map(\.place) == [.skipped, .done, .paused(pause), .later])
    // Out, the next one starts: its hour, and the time the dough takes to warm up.
    let first = book.extraMinutes(for: 60, at: at(1000))
    await book.takeOut(now: at(1000))
    #expect(book.pause == nil && book.timers.map(\.title) == ["COIL FOLD 3"] && book.timers[0].minutes == 60 + first)
    #expect(book.line(at: at(1000)).folds == 2)
    // Stopped, it is ready, and the dough goes on warming.
    book.remove(book.timers[0], now: at(1001))
    #expect(book.timers.isEmpty && book.line(at: at(1001)).rows.map(\.place) == [.skipped, .done, .ready, .choice])
    let warm = try #require(book.warming(at: at(1030)))
    #expect(warm.celsius > 3 && warm.celsius < 12 && warm.warmAt > at(1200))
    let extra = book.extraMinutes(for: 60, at: at(1030))
    await book.startStep(Bake.steps[2], now: at(1030))
    #expect(extra > 60 && book.timers.first?.minutes == 60 + extra)
    // Again into the fridge, while it is cold: what it has left is as of a warm dough.
    book.pauseBake(now: at(1030 + Double(extra)))
    let left = try #require(book.pause).minutesLeft
    #expect(left > 30 && left <= 60)
}

@MainActor @Test func thePausedBakeCanEndOrBeStopped() async throws {
    let book = freshBook()
    var baked: [BakeRecord] = []
    book.onBaked = { baked.append($0) }
    await folding(book)
    book.pauseBake(now: at(155))
    // It stays there: the bake was over when it went in.
    await book.startStep(Bake.steps[3], now: at(900))
    #expect(baked.first?.fridgeAt == at(155) && baked.first?.pauses == nil && baked.first?.folds == 2)
    #expect(book.pause == nil && book.line(at: at(900)).rows.last?.place == .over)
    await folding(book)
    book.pauseBake(now: at(115))
    book.stopBake(now: at(200))
    #expect(book.pause == nil && baked.count == 1 && !book.line(at: at(200)).isUnderWay && book.steps.isEmpty)
}

@MainActor @Test func aStepStartedFromTheWatchTakesItOut() async throws {
    let book = freshBook()
    await folding(book)
    book.pauseBake(now: at(150))
    let extra = book.extraMinutes(for: 60, at: at(900))
    await book.startStep(Bake.steps[2], now: at(900))
    #expect(book.pause == nil && book.timers.map(\.title) == ["COIL FOLD 3"] && book.timers[0].minutes == 60 + extra)
    // Stopped, it is ready again; and the one before stays counted.
    book.remove(book.timers[0], now: at(910))
    #expect(book.line(at: at(910)).folds == 2)
}

@MainActor @Test func aResumedStepThatIsStoppedIsGoneWhole() async throws {
    let alarms = Rung(), book = freshBook(alarms)
    await folding(book)
    book.pauseBake(now: at(115))
    alarms.fails = true
    await book.takeOut(now: at(600))
    #expect(book.pause != nil && book.trouble != nil) // no alarm: it waits still
    alarms.fails = false
    await book.takeOut(now: at(600))
    book.remove(book.timers[0], now: at(610))
    #expect(book.steps.map(\.title) == ["FIRST STRETCH", "COIL FOLD 1"] && book.line(at: at(610)).folds == 1)
}

@MainActor @Test func theTimeToWarmUpCanBeSet() async {
    let folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let book = freshBook(Rung(), folder)
    await folding(book)
    book.pauseBake(now: at(115))
    let (before, extra) = (book.warmMinutes, book.extraMinutes(for: 35, at: at(900)))
    #expect(before == 300) // of 985 g
    // Less flour warms up sooner.
    for _ in 0..<2 { book.bake.adjustFlour(-1) }
    #expect(book.bake.flourG == 400 && book.warmMinutes == 240)
    for _ in 0..<2 { book.bake.adjustFlour(1) }
    for _ in 0..<8 { book.adjustWarmth(-1) }
    #expect(book.warmMinutes == 180 && book.extraMinutes(for: 35, at: at(900)) < extra)
    let again = freshBook(Rung(), folder)
    #expect(again.warmMinutes == 180)
    again.adjustWarmth(1)
    #expect(again.warmMinutes == 195)
    for _ in 0..<40 { again.adjustWarmth(-1) }
    #expect(again.warmMinutes == 30)
}

@MainActor @Test func theBoxIsAskedBeforeItForgets() async throws {
    let book = freshBook()
    var baked: [BakeRecord] = []
    book.onBaked = { baked.append($0) }
    await folding(book)
    #expect(book.boxWanted == nil)
    book.pauseBake(now: at(115))
    let time = try #require(book.boxWanted)
    #expect(time == DateInterval(start: at(0), end: at(115)))
    func box(_ minutes: [Double]) -> BoxReadings { .init(low: 25, high: 29, minutes: minutes.map { .init(at: at($0), celsius: 27) }) }
    book.keep(box([0, 60]), for: time)
    #expect(book.boxWanted == nil)
    await book.takeOut(now: at(1000))
    await book.startStep(Bake.steps[3], now: at(1300))
    let bake = try #require(baked.first)
    let log = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    log.add(bake)
    #expect(bake.readings?.minutes.count == 2 && log.waiting(now: at(1301))?.id == bake.id)
    log.keep(box([60, 1010, 1200]), for: bake)
    #expect(log.bakes[0].box?.minutes.map(\.at) == [0, 60, 1010, 1200].map(at) && log.bakes[0].early == nil)
    // Beside another, the night in the fridge isn't there.
    #expect(BakeComparison(log.bakes[0], bake).left.map { ($0.hours * 60).rounded() } == [0, 60, 125, 315])
}

@MainActor @Test func aPlanWaitsWithTheDough() async throws {
    let book = freshBook()
    var plan = Plan(.bread, readyAt: at(1095))
    plan.start(now: at(-200))
    await folding(book)
    plan.follow(book, now: at(115))
    #expect(!plan.reminders(now: at(115)).isEmpty)
    func fridge(_ now: Double) -> Double? {
        plan.entries(at: at(now)).first { $0.step == .fridge }.map { $0.at.timeIntervalSince(at(0)) / 60 }
    }
    #expect(fridge(115) == 270) // two of its four folds are left
    book.pauseBake(now: at(115))
    plan.follow(book, now: at(600))
    let extra = Double(book.extraMinutes(for: 35, at: at(600)))
    #expect(plan.isPaused == true && plan.reminders(now: at(600)).isEmpty && fridge(600) == 755 + extra)
    await book.takeOut(now: at(600))
    plan.follow(book, now: at(600))
    #expect(plan.isPaused == nil && !plan.reminders(now: at(600)).isEmpty && fridge(600) == 755 + extra)
}

@MainActor @Test func aBakeThatEndedTooSoonGoesOn() async throws {
    let folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let ended = freshBook(Rung(), folder)
    var baked: [BakeRecord] = []
    ended.onBaked = { baked.append($0) }
    // On the way to the first fold, and the wrong button.
    await ended.startStep(Bake.steps[0], now: at(0))
    await ended.startStep(Bake.steps[1], now: at(20))
    await ended.startStep(Bake.steps[3], now: at(55))
    // Another app by now: all there is of it is what was kept.
    let book = freshBook(Rung(), folder)
    let record = try JSONDecoder().decode(BakeRecord.self, from: JSONEncoder().encode(try #require(baked.first)))
    book.wake(now: at(700))
    #expect(book.reopen(record, now: at(700)))
    let pause = try #require(book.pause)
    #expect(pause.at == at(55) && pause.title == nil && book.kept == nil)
    #expect(book.line(at: at(700)).rows.map(\.place) == [.done, .done, .paused(pause), .later] && book.line(at: at(700)).folds == 0)
    #expect(book.steps.map(\.title) == ["PREFERMENT", "FIRST STRETCH"] && book.bulkS(at: at(700)) == 2100.0)
    #expect(book.boxWanted == DateInterval(start: at(20), end: at(55)))
    #expect(!book.reopen(record, now: at(700))) // once
    let again = freshBook(Rung(), folder)
    again.onBaked = { baked.append($0) }
    await again.takeOut(now: at(720))
    #expect(again.timers.map(\.title) == ["COIL FOLD 1"] && (again.timers.first?.minutes ?? 0) > 150)
    await again.startStep(Bake.steps[3], now: at(1000))
    #expect(baked.count == 2 && baked[1].laps.count == 3 && baked[1].pauses == [DateInterval(start: at(55), end: at(720))])
}

@MainActor @Test func aFoldCutShortByTheEndGoesOnToo() async throws {
    let book = freshBook()
    var baked: [BakeRecord] = []
    book.onBaked = { baked.append($0) }
    await folding(book)
    await book.startStep(Bake.steps[3], now: at(110))
    var record = try #require(baked.first)
    record.box = BoxReadings(low: 25, high: 29, minutes: [.init(at: at(50), celsius: 27)])
    #expect(book.reopen(record, now: at(200)))
    #expect(book.pause?.title == "COIL FOLD 2" && book.pause?.minutesLeft == 40 && book.line(at: at(200)).folds == 1)
    #expect(book.boxWanted == nil) // it has told already
    await book.takeOut(now: at(200))
    #expect(book.timers.map(\.title) == ["COIL FOLD 2"] && book.line(at: at(200)).folds == 1)
    // One that rang before the fridge is a whole one.
    await book.startStep(Bake.steps[3], now: at(1000))
    #expect(book.reopen(try #require(baked.last), now: at(1100)))
    #expect(book.pause?.title == nil && book.line(at: at(1100)).folds == 2)
    // Not once the next one is on the page.
    await book.startStep(Bake.steps[3], now: at(1200))
    book.newBake(now: at(1201))
    #expect(!book.reopen(try #require(baked.last), now: at(1202)))
}

@Test func whatADoughHasRisenInTheCold() {
    let tauS = DoughHeat.tauS(warmMinutes: 300)
    var track = DoughTrack()
    #expect(track.rise(from: at(0), to: at(90)) == .init(warm: 90, cooling: 0, warmingUp: 0) && track.celsius(at: at(5)) == 27)
    let none = track.measure(20, at: at(5))
    #expect(none == nil && track.readings.isEmpty) // never in the cold: nothing to put right
    track.heats = [DoughHeat(at: at(120), celsius: 27, toward: 3, tauS: tauS)]
    track.heats.append(DoughHeat(at: at(960), celsius: track.celsius(at: at(960)), toward: 27, tauS: tauS))
    let rise = track.rise(from: at(0), to: at(1500))
    #expect(rise.warm > 120 + 200 && rise.warm < 120 + 260) // warm again from about 25° on
    #expect(rise.cooling == 100 && rise.warmingUp == 150) // added up apart from the app: 99 and 152
    #expect(rise.total == rise.warm + rise.cooling + rise.warmingUp)
    #expect(abs(track.done(from: at(0), to: at(1500)) - Double(rise.total)) < 6)
    #expect(track.rise(from: at(0), to: at(120)).total == 120 && track.rise(from: at(2), to: at(1)).total == 0)
}

@Test func aThermometerPutsTheEstimateRight() throws {
    let tauS = DoughHeat.tauS(warmMinutes: 300)
    var track = DoughTrack()
    track.heats = [DoughHeat(at: at(0), celsius: 3, toward: 27, tauS: tauS)]
    // Well on its way: it goes slower, and has all along.
    let thought = track.celsius(at: at(100))
    let measured = track.measure(thought - 3, at: at(100))
    let learned = try #require(measured)
    #expect(learned > tauS && track.heats.count == 1 && abs(track.celsius(at: at(100)) - (thought - 3)) < 0.01)
    #expect(track.celsius(at: at(50)) < DoughHeat(at: at(0), celsius: 3, toward: 27, tauS: tauS).celsius(at: at(50)))
    // Nearly there, or just begun, it goes on from what was measured, as fast as before.
    let late = track.measure(26, at: at(500))
    #expect(late == nil && track.heats.count == 2 && track.heats[1].tauS == learned)
    #expect(track.celsius(at: at(500)) == 26 && track.celsius(at: at(499)) != 26)
    #expect(track.readings.map(\.celsius) == [thought - 3, 26])
    var begun = DoughTrack()
    begun.heats = [DoughHeat(at: at(0), celsius: 3, toward: 27, tauS: tauS)]
    let early = begun.measure(9, at: at(5))
    #expect(early == nil && begun.celsius(at: at(5)) == 9)
    // Nothing it can say makes nonsense of it.
    for celsius in [0.0, 3, 15, 27, 40] {
        var any = track
        _ = any.measure(celsius, at: at(560))
        #expect(any.celsius(at: at(560)) == celsius && any.celsius(at: at(900)).isFinite)
    }
}

@MainActor @Test func aMeasuredDoughMovesItsAlarm() async throws {
    let alarms = Rung(), folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let book = freshBook(alarms, folder)
    await folding(book)
    #expect(book.bulk(at: at(100), box: nil)?.cooling == 0)
    book.pauseBake(now: at(115))
    #expect(try #require(book.bulk(at: at(700), box: nil)).cooling > 0)
    await book.takeOut(now: at(900))
    let (before, first) = (book.warmMinutes, try #require(book.timers.first))
    #expect(book.pace(at: at(960)) == nil) // as was thought
    // Far warmer than that.
    book.measured(book.track.celsius(at: at(960)) + 6, now: at(960))
    #expect(book.warmMinutes < before && book.timers == [first]) // nothing moves by itself
    let sooner = try #require(book.pace(at: at(960)))
    #expect(sooner.moreMinutes < 0 && sooner.readyAt > at(960))
    await book.follow(sooner, now: at(960))
    #expect(book.timers.count == 1 && book.timers[0].endsAt == sooner.readyAt && alarms.set == [book.timers[0].id])
    #expect(book.pace(at: at(961)) == nil && book.line(at: at(961)).folds == 1)
    // Colder after all, after a restart.
    let again = freshBook(alarms, folder)
    #expect(again.track == book.track && again.warmMinutes == book.warmMinutes)
    again.measured(again.track.celsius(at: at(980)) - 6, now: at(980))
    #expect(try #require(again.pace(at: at(980))).moreMinutes > 0)
    // As warm as can be, and its time is up: it isn't over before now.
    again.measured(27, now: at(1010))
    #expect(again.pace(at: at(1010)).map { $0.readyAt > at(1010) } ?? true)
}

@MainActor @Test func theRecordKeepsTheDough() async throws {
    let book = freshBook()
    var baked: [BakeRecord] = []
    book.onBaked = { baked.append($0) }
    await folding(book)
    book.pauseBake(now: at(115))
    await book.takeOut(now: at(700))
    book.measured(14, now: at(790))
    let track = book.track
    await book.startStep(Bake.steps[3], now: at(1100))
    let record = try JSONDecoder().decode(BakeRecord.self, from: JSONEncoder().encode(try #require(baked.first)))
    #expect(record.dough == track && book.track.isEmpty)
    let rise = try #require(record.rise)
    #expect(rise.warm >= 115 && rise.cooling > 0 && rise.warmingUp > 0)
    #expect(BakeComparison(record, record).lines.contains { $0.name == "RISEN AS IF WARM" })
    // Not done after all: it is the same dough, back in the cold since.
    #expect(book.reopen(record, now: at(1200)))
    #expect(book.track.readings == track.readings && book.track.heats.dropLast() == track.heats[...])
    #expect(book.track.celsius(at: at(1099)) > book.track.celsius(at: at(1200)))
    // And one that was never paused has none.
    let plain = freshBook()
    plain.onBaked = { baked.append($0) }
    await folding(plain)
    await plain.startStep(Bake.steps[3], now: at(150))
    #expect(baked.last?.dough == nil && baked.last?.rise == nil)
}

@MainActor @Test func aPauseFromAnEarlierAppIsStillThere() async throws {
    let folder = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let book = freshBook(Rung(), folder)
    await folding(book)
    book.pauseBake(now: at(115))
    let file = folder.appending(path: "gina.json")
    var saved = try #require(try JSONSerialization.jsonObject(with: Data(contentsOf: file)) as? [String: Any])
    let track = try #require(saved.removeValue(forKey: "track") as? [String: Any])
    saved["heat"] = try #require(track["heats"] as? [Any]).last
    try JSONSerialization.data(withJSONObject: saved).write(to: file)
    let again = freshBook(Rung(), folder)
    #expect(again.pause == book.pause && again.track == book.track && !again.track.isEmpty)
    #expect(again.extraMinutes(for: 35, at: at(900)) == book.extraMinutes(for: 35, at: at(900)))
}

@MainActor @Test func theGraphLeavesOutTheEmptyBox() async throws {
    let book = freshBook()
    await folding(book)
    book.pauseBake(now: at(115))
    func box(_ minutes: [Double]) -> BoxReadings { .init(low: 25, high: 29, minutes: minutes.map { .init(at: at($0), celsius: 27) }) }
    book.keep(box([0, 60, 110]), for: try #require(book.boxWanted))
    await book.takeOut(now: at(900))
    #expect(book.boxMinutes(box([110, 300, 899, 901, 950]), from: at(30), without: book.timesInFridge).map(\.at) == [60, 110, 901, 950].map(at))
    #expect(book.boxMinutes(nil, from: at(0), without: []).count == 3)
}
