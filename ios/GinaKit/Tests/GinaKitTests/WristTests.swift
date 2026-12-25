import Foundation
import Testing
import Wrist

@testable import GinaKit

@MainActor private final class Quiet: Alarms {
    var set: [UUID: Date] = [:]
    var refuse = false
    func ring(_ id: UUID, title: String, at date: Date) async throws {
        if refuse { throw AlarmTrouble.notAllowed }
        set[id] = date
    }
    func cancel(_ id: UUID) { set[id] = nil }
}

private let t0 = Date(timeIntervalSince1970: 1_000_000)

@MainActor private func desk() -> (WristDesk, TimerBook, Quiet) {
    let alarms = Quiet()
    let book = TimerBook(folder: FileManager.default.temporaryDirectory.appending(path: UUID().uuidString), alarms: alarms)
    return (WristDesk(book: book), book, alarms)
}

@MainActor @Test func theWatchStartsAndRemovesThePhonesTimers() async {
    let (desk, book, alarms) = desk()
    var shared = 0
    book.onStart = { _ in shared += 1 }
    let after = await desk.answer(.start(title: "", minutes: 12), now: t0)
    #expect(after.timers.map(\.title) == ["TIMER"] && after.trouble == nil && shared == 1)
    #expect(after.timers[0].startedAt == t0 && after.timers[0].endsAt == t0.addingTimeInterval(720))
    #expect(alarms.set.count == 1 && after.recents == [WristRecent(title: "TIMER", minutes: 12)])
    let gone = await desk.answer(.remove(after.timers[0].id), now: t0)
    #expect(gone.timers.isEmpty && alarms.set.isEmpty)
    #expect(await desk.answer(.remove(after.timers[0].id), now: t0).trouble == nil)
}

@MainActor @Test func theWatchHearsWhyNot() async {
    let (desk, book, alarms) = desk()
    alarms.refuse = true
    #expect(await desk.answer(.start(title: "RICE", minutes: 5), now: t0).trouble?.contains("Settings") == true)
    alarms.refuse = false
    for minutes in [0, -5, 1441, Int.max] {
        #expect(await desk.answer(.start(title: "RICE", minutes: minutes), now: t0).trouble != nil)
    }
    #expect(book.timers.isEmpty)
    // An old complaint of the phone's isn't the watch's.
    #expect(await desk.answer(.look, now: t0).trouble == nil)
}

@Test func theMailArrivesAsItWasSent() {
    let asks: [WristAsk] = [
        .look, .brew, .start(title: "ÆBLE", minutes: 25), .remove(UUID()), .rings(UUID(), true), .step(2),
        .mute(WristKitchenTimer(title: "OVEN", startedAt: t0, endsAt: t0.addingTimeInterval(60), isMuted: false), true),
    ]
    for ask in asks { #expect(WristMail.open(WristAsk.self, WristMail.pack(ask)) == ask) }
    #expect(WristMail.open(WristAsk.self, [:]) == nil)
    #expect(WristMail.open(WristAsk.self, WristMail.pack("nonsense")) == nil)
}

@Test func theCrownAndTheLengths() {
    #expect(WristTime.choices.first == 1 && WristTime.choices.last == 240)
    #expect(WristTime.choices == WristTime.choices.sorted() && Set(WristTime.choices).count == WristTime.choices.count)
    for m in WristTime.choices { #expect(WristTime.length(m) == Kitchen.length(minutes: m)) }
    for s in [-3, 0, 0.2, 9, 59.5, 60, 750, 3599.1, 3600, 45296.0] { #expect(WristTime.left(s) == Kitchen.left(s)) }
    #expect(WristTime.choices[WristTime.stop(25)] == 25 && WristTime.choices[WristTime.stop(1000)] == 240)
}

@Test func theTimeLeftIsSaid() {
    func timer(_ title: String, _ left: Double) -> WristTimer {
        WristTimer(id: UUID(), title: title, startedAt: t0.addingTimeInterval(-9000), endsAt: t0.addingTimeInterval(left))
    }
    #expect(WristState().spoken(at: t0) == "No timers are running.")
    let state = WristState(timers: [timer("RICE", 0), timer("EGG", 40), timer("PIZZA", 700), timer("OVEN", 5400)])
    #expect(state.spoken(at: t0)
        == "RICE is done. EGG has a minute left. PIZZA has 12 minutes left. OVEN has 1 h 30 min left.")
}

/// The kitchen display with a brew on, or out of reach.
@MainActor private final class Pi: DisplayLink {
    struct Away: Error {}
    var json: String?
    var isAway = false
    var running: [DisplayTimer] = []
    var asked: [DisplayRequest] = []
    func timers() async throws -> [DisplayTimer] { running }
    func brews() async throws -> String { "" }
    func ask(_ r: DisplayRequest) async throws -> DisplayAnswer {
        asked.append(r)
        return .taken
    }
    func brew() async throws -> KitchenBrew? {
        if isAway { throw Away() }
        return try json.map { try JSONDecoder().decode(KitchenBrew.self, from: Data($0.utf8)) }
    }
}

private let pourOver = #"""
    {"abandoned": false, "phase": "brewing", "netG": 157.6, "waterG": 142.0, "targetG": 250.0, "doseMinG": 15.0,
     "doseMaxG": 16.0, "doseG": 15.6, "elapsedS": 62.2, "pourFromS": 105.0, "pourToS": 120.0, "zone": "under",
     "profile": "Pour-over", "step": 1, "steps": 5, "now": "Pour to 150 g by 1:15", "then": "Wait until 1:30"}
    """#

@MainActor @Test func theWatchSeesTheKitchensBrew() async {
    let pi = Pi()
    let display = KitchenDisplay(link: pi, store: UserDefaults(suiteName: "gina-\(UUID().uuidString)")!)
    let folder = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
    let desk = WristDesk(book: TimerBook(folder: folder, alarms: Quiet()), display: display)
    var seen = await desk.answer(.brew)
    #expect(seen.brew == nil && seen.trouble?.contains("TIMERS") == true) // not connected
    display.isOn = true
    seen = await desk.answer(.brew)
    #expect(seen.brew == nil && seen.trouble == nil) // connected, and no brew
    pi.json = pourOver
    seen = await desk.answer(.brew)
    #expect(seen.brew?.phase == .brewing && seen.brew?.grams == 142 && seen.brew?.leftG == 108)
    #expect(seen.brew?.step == 1 && seen.brew?.now == "Pour to 150 g by 1:15" && seen.brew?.pourWindow == 105...120)
    #expect(display.brew == nil) // the phone's own pages have nothing to forget
    #expect(WristMail.open(WristState.self, WristMail.pack(seen)) == seen)
    #expect(await desk.answer(.look).brew == nil && desk.state.brew == nil)
    pi.isAway = true
    seen = await desk.answer(.brew)
    #expect(seen.brew == nil && seen.trouble != nil)
}

@MainActor @Test func theWatchBakesAndReachesTheKitchensTimers() async throws {
    let pi = Pi()
    let ends = Int(Date.now.timeIntervalSince1970) + 700
    pi.running = [DisplayTimer(step: "OVEN", muted: false, lengthS: 1200, endsAt: ends)]
    let display = KitchenDisplay(link: pi, store: UserDefaults(suiteName: "gina-\(UUID().uuidString)")!)
    display.isOn = true
    let alarms = Quiet()
    let book = TimerBook(folder: FileManager.default.temporaryDirectory.appending(path: UUID().uuidString), alarms: alarms)
    let desk = WristDesk(book: book, display: display)
    await display.refresh()
    let oven = try #require(desk.state.kitchen.first)
    #expect(oven.title == "OVEN" && oven.endsAt.timeIntervalSince(oven.startedAt) == 1200 && !oven.isMuted)
    #expect(await desk.answer(.mute(oven, true)).trouble == nil && pi.asked.map(\.kind) == [.mute])
    let both = await desk.answer(.ringToo(oven))
    #expect(both.timers.map(\.title) == ["OVEN"] && both.timers[0].rings == true && both.kitchen.isEmpty)
    let old = WristKitchenTimer(title: "RICE", startedAt: t0, endsAt: t0.addingTimeInterval(60), isMuted: false)
    #expect(await desk.answer(.mute(old, true)).trouble != nil)
    #expect(await desk.answer(.ringToo(old)).trouble != nil)

    #expect(desk.state.bake.steps.count == Bake.steps.count && !desk.state.bake.isUnderWay)
    let baking = await desk.answer(.step(2))
    #expect(baking.trouble == nil && baking.bake.folds == 1 && baking.bake.isUnderWay)
    #expect(baking.timers.filter(baking.bake.has).map(\.title) == ["COIL FOLD 1"])
    #expect(await !desk.answer(.step(3)).bake.isUnderWay) // the fridge ends it
    alarms.refuse = true
    #expect(await desk.answer(.step(0)).trouble != nil)
}

private func pouring(_ grams: Double, at elapsed: Double, zone: WristBrew.Zone = .under, step: Int? = nil) -> WristBrew {
    WristBrew(phase: .brewing, zone: zone, grams: grams, targetG: 250, doseMinG: 15, doseMaxG: 16, elapsedS: elapsed,
              readAt: t0, pourWindow: 105...120, step: step)
}

@Test func theBrewsClockGoesOnBetweenReadingsButNotForEver() {
    let brew = pouring(106.4, at: 57)
    #expect(brew.leftG == 144 && brew.chase(at: t0)?.text == "1:03 left")
    #expect(brew.chase(at: t0.addingTimeInterval(2))?.text == "1:01 left" && !brew.isOld(at: t0.addingTimeInterval(2)))
    #expect(brew.isOld(at: t0.addingTimeInterval(60)) && brew.elapsed(at: t0.addingTimeInterval(60)) == 62)
    #expect(brew.elapsed(at: t0.addingTimeInterval(-1)) == 57) // the two clocks can differ a little
    var done = brew
    done.phase = .done
    #expect(done.elapsed(at: t0.addingTimeInterval(3)) == 57)
}

@Test func theWristFeelsWhatCounts() {
    #expect(pouring(250, at: 110, zone: .on).buzz(since: pouring(247, at: 109)) == .onTarget)
    #expect(pouring(250, at: 111, zone: .on).buzz(since: pouring(250, at: 110, zone: .on)) == nil)
    #expect(pouring(249, at: 112, zone: .on).buzz(since: pouring(254, at: 111, zone: .over)) == nil)
    #expect(pouring(200, at: 105).buzz(since: pouring(199, at: 104.6)) == .windowOpens)
    #expect(pouring(201, at: 105.5).buzz(since: pouring(200, at: 105)) == nil)
    #expect(pouring(150, at: 75, step: 2).buzz(since: pouring(149, at: 74, step: 1)) == .step)
    #expect(pouring(200, at: 105).buzz(since: nil) == nil) // looked at first now
}
