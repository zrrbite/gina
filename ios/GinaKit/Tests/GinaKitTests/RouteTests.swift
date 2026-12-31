import Foundation
import Testing
@testable import GinaKit
@testable import GinaViews

@MainActor private final class FakeAlarms: Alarms {
    var set: [UUID: Date] = [:]
    var titles: [UUID: String] = [:]
    var refuse: AlarmTrouble?
    func ring(_ id: UUID, title: String, at date: Date) async throws {
        if let refuse { throw refuse }
        (set[id], titles[id]) = (date, title)
    }
    func cancel(_ id: UUID) { (set[id], titles[id]) = (nil, nil) }
}

private func freshFolder() -> URL { FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)") }
private func at(_ minutes: Double) -> Date { Date(timeIntervalSince1970: 1_000_000 + minutes * 60) }

@MainActor private func fed(_ stops: [Stop], alarms: FakeAlarms, folder: URL = freshFolder()) async -> TimerBook {
    let book = TimerBook(folder: folder, alarms: alarms)
    book.setStops(stops, of: .starter)
    await book.start(.starter, from: at(0), now: at(0)) // 6 h
    return book
}

@MainActor @Test func aLevainGoesFromStopToStop() async throws {
    let (alarms, folder) = (FakeAlarms(), freshFolder())
    let book = await fed([Stop(action: "FEED", minutes: 240)], alarms: alarms, folder: folder)
    var told: [String] = []
    book.onStart = { told.append("+\($0.title) \($0.minutes)") }
    book.onRemove = { told.append("-\($0.title) \($0.minutes)") }
    let first = try #require(book.timer(of: .starter))
    #expect(first.title == "STARTER" && first.then == "FEED" && book.timers.count == 1)
    #expect(alarms.titles[first.id] == first.words && StepWords.wait(first.words) == "LEVAIN · FEED IN")
    var route = try #require(book.route(of: .starter, at: at(60)))
    #expect(route.rows.map(\.action) == ["FED", "FEED", "READY"] && route.rows.map(\.place) == [.done, .next, .end])
    #expect(route.rows.map(\.at) == [at(0), at(360), at(600)] && route.due == nil)
    // It rang, and nothing goes on by itself: 20 minutes late, the end is too.
    route = try #require(book.route(of: .starter, at: at(380)))
    #expect(route.due?.action == "FEED" && route.canSkip && route.readyAt == at(620))
    #expect(TimerBook(folder: folder, alarms: alarms).route(of: .starter, at: at(380)) == route)
    await book.arrive(.starter, now: at(380))
    let second = try #require(book.timer(of: .starter))
    #expect(second.startedAt == at(380) && second.endsAt == at(620) && second.then == nil && book.timers.count == 1)
    #expect(told == ["+STARTER 240"] && alarms.set == [second.id: at(620)])
    #expect(book.runs(of: .starter, at: at(400)).map(\.from) == [at(0), at(380)])
    route = try #require(book.route(of: .starter, at: at(400)))
    #expect(route.rows.map(\.place) == [.done, .done, .end] && route.rows.map(\.at) == [at(0), at(380), at(620)])
    // Put away it is over, and the next one has the same stops.
    book.remove(second, now: at(625))
    #expect(book.route(of: .starter, at: at(625)) == nil && book.stops(of: .starter).map(\.action) == ["FEED"])
    await book.start(.starter, from: at(700), now: at(700))
    #expect(book.timer(of: .starter)?.then == "FEED" && book.runs(of: .starter, at: at(700)).count == 1)
}

@MainActor @Test func aSkippedStopLeavesTheEnd() async throws {
    let alarms = FakeAlarms()
    let book = await fed([Stop(action: "FEED", minutes: 240)], alarms: alarms)
    await book.arrive(.starter, skip: true, now: at(100)) // not before it rang
    #expect(book.timer(of: .starter)?.endsAt == at(360))
    await book.arrive(.starter, skip: true, now: at(380))
    #expect(book.timer(of: .starter)?.endsAt == at(600))
    #expect(book.route(of: .starter, at: at(380))?.rows.map(\.place) == [.done, .skipped, .end])
    // Too late to be skipped: the leg after it would be over as well.
    let late = await fed([Stop(action: "FEED", minutes: 30)], alarms: alarms)
    #expect(late.route(of: .starter, at: at(400))?.canSkip == false)
    await late.arrive(.starter, skip: true, now: at(400))
    #expect(late.timer(of: .starter)?.endsAt == at(360))
}

@MainActor @Test func aStopIsDoneBeforeItsTime() async throws {
    let alarms = FakeAlarms()
    let book = await fed([Stop(action: "FEED", minutes: 240), Stop(action: "STIR", minutes: 60)], alarms: alarms)
    await book.arrive(.starter, now: at(300))
    let timer = try #require(book.timer(of: .starter))
    #expect(timer.endsAt == at(540) && timer.then == "STIR" && alarms.set == [timer.id: at(540)])
    #expect(book.runs(of: .starter, at: at(300)).map(\.to) == [at(300), at(540)])
    #expect(book.route(of: .starter, at: at(300))?.readyAt == at(600))
    // No alarm for the next leg: it stays at the stop it has come to.
    alarms.refuse = .tooMany
    await book.arrive(.starter, now: at(545))
    #expect(book.timer(of: .starter) == timer && book.route(of: .starter, at: at(545))?.due?.action == "STIR")
}

@MainActor @Test func onlyAFeedIsAFeeding() async {
    let stops = [Stop(action: "STIR", minutes: 60), Stop(action: "FEED", minutes: 60), Stop(action: "FEED", minutes: 60)]
    let book = await fed(stops, alarms: FakeAlarms())
    #expect(book.fedAt == at(0))
    await book.arrive(.starter, now: at(365)) // stirred
    #expect(book.fedAt == at(0))
    await book.arrive(.starter, now: at(430)) // fed
    #expect(book.fedAt == at(430))
    await book.arrive(.starter, skip: true, now: at(495))
    #expect(book.fedAt == at(430) && book.timer(of: .starter)?.startedAt == at(490))
}

@MainActor @Test func aRunningLevainGetsAStop() async throws {
    let (alarms, folder) = (FakeAlarms(), freshFolder())
    let book = await fed([], alarms: alarms, folder: folder)
    #expect(book.route(of: .starter, at: at(100)) == nil)
    await book.addStop(to: .starter, in: 90, action: "feed", then: 240, now: at(120))
    let timer = try #require(book.timer(of: .starter))
    #expect(timer.startedAt == at(0) && timer.endsAt == at(210) && timer.then == "FEED" && book.timers.count == 1)
    #expect(alarms.set == [timer.id: at(210)] && book.meant(.starter) == 210)
    #expect(book.route(of: .starter, at: at(120))?.readyAt == at(450))
    #expect(book.stops(of: .starter).isEmpty) // of this one only
    #expect(TimerBook(folder: folder, alarms: alarms).route(of: .starter, at: at(120)) == book.route(of: .starter, at: at(120)))
    // Before the one that is there.
    await book.addStop(to: .starter, in: 30, action: "", then: 60, now: at(120))
    #expect(book.route(of: .starter, at: at(120))?.rows.map(\.at) == [at(0), at(150), at(210), at(450)])
    // Taken away, nothing of it is left.
    book.remove(try #require(book.timer(of: .starter)), now: at(130))
    #expect(book.route(of: .starter, at: at(130)) == nil && alarms.set.isEmpty)
}

@MainActor @Test func anyRunningTimerIsMadeLongerOrShorter() async throws {
    let alarms = FakeAlarms()
    let book = TimerBook(folder: freshFolder(), alarms: alarms)
    var told: [String] = []
    book.onStart = { told.append("+\($0.minutes)") }
    book.onRemove = { told.append("-\($0.minutes)") }
    await book.start(title: "Rice", minutes: 12, now: at(0))
    var rice = try #require(book.timers.first)
    #expect(TimerBook.step(rice, 1) == 5 && TimerBook.step(rice, -1) == -5)
    await book.change(rice, by: 5, now: at(2))
    rice = try #require(book.timers.first)
    #expect(rice.minutes == 17 && rice.startedAt == at(0) && alarms.set == [rice.id: at(17)] && told == ["+12", "-12", "+17"])
    // Not to before now, and not one that rang.
    #expect(!book.canExtend(rice, by: -5, now: at(13)) && book.canExtend(rice, by: -5, now: at(11)))
    await book.change(rice, by: -5, now: at(13))
    #expect(book.timers == [rice] && !book.canExtend(rice, by: 5, now: at(17)))
    #expect(book.recents.map(\.minutes) == [12])
}

/// What was asked for is the time it is meant to take: the box's offer would take it back else.
@MainActor @Test func aChangeOfOnesOwnIsNotOfferedBack() async throws {
    let book = await fed([], alarms: FakeAlarms())
    let box = BoxReadings(low: 25, high: 28, minutes: (0...60).map { .init(at: at(Double($0)), celsius: 26.5) })
    await book.change(try #require(book.timer(of: .starter)), by: 60, now: at(60))
    let timer = try #require(book.timer(of: .starter))
    #expect(timer.minutes == 420 && book.meant(.starter) == 420 && book.minutes(of: .starter) == 360)
    #expect(BoxPace(box, timer: timer, meant: book.meant(.starter), now: at(60)) == nil)
    await book.startStep(Bake.steps[2], now: at(0))
    let fold = try #require(book.timers.first { $0.title == "COIL FOLD 1" })
    await book.extend(fold, by: 25, now: at(20)) // the box is cold
    #expect(book.given(Bake.steps[2]) == 60)
    await book.change(try #require(book.timers.first { $0.title == "COIL FOLD 1" }), by: 15, now: at(20))
    #expect(book.given(Bake.steps[2]) == 75 && book.timers.first { $0.title == "COIL FOLD 1" }?.minutes == 100)
}

@Test func aLegSaysWhatItRunsToward() {
    let words = StepWords.leg("STARTER", then: "FEED")
    #expect(StepWords.shown(words) == "LEVAIN" && StepWords.due(words) == "Levain: feed now")
    #expect(StepWords.when(words, "15.30") == "feed at 15.30" && CountdownWords.due(words) == "Levain: feed now")
    #expect(StepWords.leg("STARTER", then: nil) == "STARTER" && !StepWords.isLeg("STARTER"))
}

@MainActor @Test func theWidgetKnowsWhenTheRouteIsOver() async throws {
    let book = await fed([Stop(action: "FEED", minutes: 240)], alarms: FakeAlarms())
    let line = try #require(TimerBoard(book.timers, ready: book.readyTimes(at: at(10))).lines.first)
    #expect(line.readyAt == at(600) && line.endsAt == at(360) && StepWords.wait(line.title) == "LEVAIN · FEED IN")
}
