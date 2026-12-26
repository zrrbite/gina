import Foundation
import Testing
import Wrist

@testable import GinaKit

@MainActor private final class Quiet: Alarms {
    var set: [UUID: Date] = [:]
    func ring(_ id: UUID, title: String, at date: Date) async throws { set[id] = date }
    func cancel(_ id: UUID) { set[id] = nil }
}

/// Stands in for the Pi: takes what it is asked, and nothing rings.
@MainActor private final class FakeLink: DisplayLink {
    struct Away: Error {}
    var isAway = false
    var answer = DisplayAnswer.taken
    var asked: [DisplayRequest] = []
    var running: [DisplayTimer] = []
    var whileAsked: (() -> Void)?

    var past: [TimerRun] = []
    func page() async throws -> DisplayPage {
        if isAway { throw Away() }
        return DisplayPage(timers: running, past: past)
    }

    var log = ""
    var logAsked = 0
    func brews() async throws -> String {
        logAsked += 1
        return log
    }

    var brewing: KitchenBrew?
    func brew() async throws -> KitchenBrew? {
        if isAway { throw Away() }
        return brewing
    }

    func ask(_ r: DisplayRequest) async throws -> DisplayAnswer {
        whileAsked?()
        whileAsked = nil
        if isAway { throw Away() }
        asked.append(r)
        guard answer == .taken else { return answer }
        if r.kind == .mute || r.kind == .unmute {
            running = running.map {
                $0.step == r.title && $0.endsAt == r.endsAt
                    ? DisplayTimer(step: $0.step, muted: r.kind == .mute, lengthS: $0.lengthS, endsAt: $0.endsAt) : $0
            }
        } else if r.kind == .start {
            running.append(DisplayTimer(step: r.title, muted: false, lengthS: r.lengthS, endsAt: r.endsAt))
        } else {
            running.removeAll { $0.step == r.title && $0.endsAt == r.endsAt }
        }
        return .taken
    }
}

@MainActor private struct Home {
    let link = FakeLink()
    let store = UserDefaults(suiteName: "gina-\(UUID().uuidString)")!
    let alarms = Quiet()
    let display: KitchenDisplay
    let book: TimerBook

    init(rings: Bool = true) {
        display = KitchenDisplay(link: link, store: store)
        book = TimerBook(folder: FileManager.default.temporaryDirectory.appending(path: UUID().uuidString), alarms: alarms)
        display.isOn = true
        display.ringsThere = rings
        book.onStart = { [display] in display.started($0) }
        book.onRemove = { [display] in display.removed($0) }
    }
}

@MainActor @Test func aTimerIsSharedAndTakenBack() async {
    let h = Home()
    await h.book.start(title: "pizza", minutes: 20)
    await h.display.refresh()
    #expect(h.link.asked.map(\.kind) == [.start] && h.link.asked[0].lengthS == 1200)
    #expect(h.display.isFound && h.display.has(h.book.timers[0]))
    #expect(h.display.others(than: h.book.timers).isEmpty)
    h.book.remove(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.running.isEmpty && h.display.timers.isEmpty)
    await h.display.refresh()
    #expect(h.link.asked.map(\.kind) == [.start, .stop])
}

@Test func thePageTellsOfTheTimersThatAreOver() throws {
    let json = #"{"now": 1, "timers": [], "recents": [], "log": [{"step": "OVEN", "startedAt": 100, "endedAt": 200}]}"#
    let page = try JSONDecoder().decode(DisplayPage.self, from: Data(json.utf8))
    #expect(page.past == [TimerRun(title: "OVEN", from: Date(timeIntervalSince1970: 100), to: Date(timeIntervalSince1970: 200))])
    let older = try JSONDecoder().decode(DisplayPage.self, from: Data(#"{"timers": []}"#.utf8))
    #expect(older.past.isEmpty)
}

@MainActor @Test func onlyTheBakesStepsAreOnTheGraph() async {
    let h = Home()
    let start = Date(timeIntervalSince1970: Date.now.timeIntervalSince1970.rounded(.down) - 600)
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    func titles() -> [String] { bakeRuns(book: h.book, display: h.display).map(\.title) }
    await h.book.start(title: "rice", minutes: 20, now: at(-5))
    #expect(titles().isEmpty)
    await h.book.startStep(Bake.steps[1], now: start)
    await h.book.startStep(Bake.steps[2], now: at(9))
    // There under names of their own, beside the display's own bake.
    h.link.past = [TimerRun(title: "OVEN", from: at(-60), to: at(5)), TimerRun(title: "COIL FOLD 1", from: at(-60), to: at(2)),
                   TimerRun(title: "BREAD STRETCH", from: start, to: at(9.1))]
    await h.display.refresh()
    #expect(h.link.running.map(\.step).contains("BREAD FOLD 1"))
    #expect(titles() == ["FIRST STRETCH", "COIL FOLD 1", "COIL FOLD 1"])
    #expect(bakeRuns(book: h.book, display: h.display)[0].to == at(9))
    // Out of reach, what is known stays.
    h.link.isAway = true
    await h.display.refresh()
    #expect(titles().count == 3)
}

@MainActor @Test func aNewBakeHasTheGraphToItself() async {
    let h = Home()
    let start = Date(timeIntervalSince1970: Date.now.timeIntervalSince1970.rounded(.down) - 600 * 60)
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    func titles() -> [String] { bakeRuns(book: h.book, display: h.display).map(\.title) }
    h.link.past = [TimerRun(title: "PREFERMENT", from: at(5), to: at(9))]
    await h.display.refresh()
    await h.book.startStep(Bake.steps[2], now: at(0))
    await h.book.startStep(Bake.steps[2], now: at(60))
    #expect(titles() == ["COIL FOLD 1", "COIL FOLD 2", "PREFERMENT"])
    await h.book.startStep(Bake.steps[3], now: at(120))
    #expect(titles().isEmpty) // its record has them
    h.book.newBake(now: at(290))
    await h.book.startStep(Bake.steps[1], now: at(300))
    #expect(titles() == ["FIRST STRETCH"])
}

@MainActor @Test func onceConnectedTheKitchenRingsUnlessToldNotTo() async {
    let store = UserDefaults(suiteName: "gina-\(UUID().uuidString)")!
    let fresh = KitchenDisplay(link: FakeLink(), store: store)
    #expect(!fresh.isOn && fresh.ringsThere)
    fresh.ringsThere = false
    #expect(!KitchenDisplay(link: FakeLink(), store: store).ringsThere)
    let h = Home(rings: false)
    await h.book.start(title: "pizza", minutes: 20)
    h.book.remove(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.asked.isEmpty && h.display.isFound)
}

@MainActor @Test func aBakesStepRingsThereUnderANameOfItsOwn() async {
    let h = Home()
    for (step, name) in zip(Bake.steps, ["BREAD PREFERMENT", "BREAD STRETCH", "BREAD FOLD 1"]) {
        await h.book.startStep(step)
        await h.display.refresh()
        #expect(h.link.asked.last?.kind == .start && h.link.asked.last?.title == name && name.count <= 16)
        #expect(h.display.has(h.book.timers[0]) && h.display.others(than: h.book.timers).isEmpty)
        h.book.remove(h.book.timers[0])
        await h.display.refresh()
        #expect(h.link.asked.last?.kind == .stop && h.link.running.isEmpty)
    }
    await h.book.startStep(Bake.steps[3]) // the cold retard has no timer
    await h.display.refresh()
    #expect(h.link.asked.count == 6)
}

@MainActor @Test func aStepOfTheKitchensOwnBakeIsNotListedTwice() async {
    let h = Home()
    let ends = Int(Date.now.timeIntervalSince1970) + 700
    h.link.running = [DisplayTimer(step: "COIL FOLD 2", muted: false, lengthS: 3600, endsAt: ends)]
    await h.display.refresh()
    await h.book.ringToo(h.display.timers[0])
    #expect(h.display.others(than: h.book.timers).isEmpty && h.display.has(h.book.timers[0]))
}

@MainActor @Test func itWaitsForThePiAndForgetsWhatIsOver() async {
    let h = Home()
    h.link.isAway = true
    await h.book.start(title: "rice", minutes: 10)
    await h.book.start(title: "pizza", minutes: 20)
    await h.display.refresh()
    #expect(!h.display.isFound && h.display.waiting.count == 2 && h.alarms.set.count == 2)
    // Kept over a restart; the rice is done before the Pi is back.
    let again = KitchenDisplay(link: h.link, store: h.store)
    h.link.isAway = false
    await again.refresh(now: .now.addingTimeInterval(900))
    #expect(h.link.asked.map(\.title) == ["PIZZA"] && again.waiting.isEmpty)
}

@MainActor @Test func oneNeverSentIsJustDropped() async {
    let h = Home()
    h.link.isAway = true
    await h.book.start(title: "pizza", minutes: 20)
    h.book.remove(h.book.timers[0])
    #expect(h.display.waiting.isEmpty)
}

@MainActor @Test func oneRemovedOnItsWayIsStoppedToo() async {
    let h = Home()
    await h.book.start(title: "pizza", minutes: 20)
    h.link.whileAsked = { h.book.remove(h.book.timers[0]) }
    await h.display.refresh()
    await h.display.refresh()
    #expect(h.link.asked.map(\.kind) == [.start, .stop] && h.link.running.isEmpty)
}

@MainActor @Test func aFullDisplayStillHearsAStop() async {
    let h = Home()
    await h.book.start(title: "a", minutes: 20)
    await h.display.refresh()
    await h.book.start(title: "b", minutes: 30)
    h.link.answer = .full
    await h.display.refresh()
    #expect(h.display.waiting.count == 1)
    h.book.remove(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.asked.last?.kind == .stop)
}

@MainActor @Test func aKitchenTimerCanRingHereToo() async {
    let h = Home()
    let ends = Int(Date.now.timeIntervalSince1970) + 700
    h.link.running = [DisplayTimer(step: "OVEN", muted: true, lengthS: 1200, endsAt: ends)]
    await h.display.refresh()
    #expect(h.display.others(than: h.book.timers).map(\.step) == ["OVEN"])
    await h.book.ringToo(h.display.timers[0])
    #expect(h.alarms.set.values.first == Date(timeIntervalSince1970: Double(ends)))
    #expect(h.display.others(than: h.book.timers).isEmpty && h.display.waiting.isEmpty)
    // The kitchen's own stays there when the phone's copy goes.
    h.book.remove(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.asked.isEmpty)
}

@MainActor @Test func theKitchenCanBeKeptSilent() async {
    let h = Home()
    await h.book.start(title: "pizza", minutes: 20)
    await h.display.refresh()
    let copy = h.display.copy(of: h.book.timers[0])!
    h.display.mute(copy, true)
    h.display.mute(copy, false)
    h.display.mute(copy, true) // three quick presses: the last one counts
    await h.display.refresh()
    #expect(h.link.asked.map(\.kind) == [.start, .mute])
    #expect(h.display.copy(of: h.book.timers[0])?.muted == true)
    #expect(h.alarms.set.count == 1)
}

@MainActor @Test func oneAlreadyRunningCanBeSent() async {
    let h = Home(rings: false)
    await h.book.start(title: "pizza", minutes: 20)
    #expect(!h.display.canShare(h.book.timers[0])) // not in reach yet
    await h.display.refresh()
    #expect(h.display.canShare(h.book.timers[0]))
    h.display.share(h.book.timers[0])
    h.display.share(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.asked.map(\.kind) == [.start] && !h.display.canShare(h.book.timers[0]))
    h.book.remove(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.running.isEmpty)
    await h.book.startStep(Bake.steps[0])
    #expect(h.display.canShare(h.book.timers[0]))
}

@MainActor @Test func oneButtonRingsAndSilencesTheKitchen() async {
    let h = Home(rings: false)
    await h.book.start(title: "pizza", minutes: 20)
    let timer = h.book.timers[0]
    #expect(h.display.rings(timer) == nil) // not in reach yet
    await h.display.refresh()
    #expect(h.display.rings(timer) == false)
    for rings in [true, false, true] {
        h.display.setRings(timer, rings)
        await h.display.refresh()
        #expect(h.display.rings(timer) == rings)
    }
    #expect(h.link.asked.map(\.kind) == [.start, .mute, .unmute])
    #expect(h.alarms.set.count == 1)
}

@MainActor @Test func theKitchensBrewsComeNowAndThen() async {
    let h = Home()
    var heard: [String] = []
    h.display.onBrews = { heard.append($0) }
    h.link.log = "x"
    let t = Date.now
    for s in [0.0, 5, 50, 70, 75] { await h.display.refresh(now: t.addingTimeInterval(s)) }
    #expect(heard == ["x", "x"] && h.link.logAsked == 2)
}

@Test func thePagesOwnWordsAreRead() throws {
    let json = #"{"step": "SKOLE", "message": "Nu", "muted": true, "lengthS": 1200, "endsAt": 5000}"#
    let t = try JSONDecoder().decode(DisplayTimer.self, from: Data(json.utf8))
    #expect(t.step == "SKOLE" && t.muted && t.lengthS == 1200 && t.endsAt == 5000)
}

/// As tools/timer_page.py's /brew.json has it.
private let pourOver = #"""
    {"abandoned": false, "phase": "brewing", "netG": 157.6, "waterG": 142.0, "targetG": 250.0, "doseMinG": 15.0,
     "doseMaxG": 16.0, "doseG": 15.6, "elapsedS": 62.2, "pourFromS": 105.0, "pourToS": 120.0, "zone": "under", "battery": 27, "batteryLow": true, "profile": "Pour-over",
     "step": 1, "steps": 5, "now": "Pour to 150 g by 1:15", "then": "Wait until 1:30"}
    """#

private func brew(_ json: String) throws -> KitchenBrew {
    try JSONDecoder().decode(KitchenBrew.self, from: Data(json.utf8))
}

@MainActor @Test func theKitchensBrewIsRead() throws {
    let b = try brew(pourOver)
    #expect(b.look.phase == .brewing && b.look.zone == .under && b.look.waterG == 142 && b.look.targetG == 250)
    #expect(b.look.doseG == 15.6 && b.look.elapsedS == 62.2 && b.look.battery == 27 && b.look.step == 1)
    #expect(b.look.batteryIsLow && !b.look.batteryIsOld)
    #expect(b.profile == "Pour-over" && b.steps == 5 && b.now == "Pour to 150 g by 1:15")
    #expect(b.then == "Wait until 1:30" && b.look.pouredS == nil && !b.look.isAbandoned)
    #expect(b.look.pourWindow == 105...120 && b.look.chase?.text == "0:58 left")
    // A free brew, before the coffee; and a range that is upside down.
    let free = try brew(#"""
        {"abandoned": false, "phase": "coffee", "netG": 0, "waterG": 0, "targetG": 250, "doseMinG": 15,
         "doseMaxG": 14, "elapsedS": 0, "zone": "under"}
        """#)
    #expect(free.look.phase == .weighingCoffee && free.profile == nil && free.look.doseG == nil)
    #expect(free.look.doseRange == 15...15 && free.look.pourWindow == nil)
    #expect(throws: (any Error).self) { try brew(#"{"phase": "brewing"}"#) }
}

@MainActor @Test func theKitchensPourIsFeltOnThePhone() async throws {
    let h = Home()
    let t = Date.now
    let coffee = Coffee(link: NoScale(), store: h.store)
    var felt: [(s: Double, buzz: Buzz, near: Double)] = []
    var now = 0.0
    let feel = PourFeel(coffee: coffee, display: h.display) { felt.append((now, $0, $1)) }
    // 6 g a second to 250 g at 41.7 s, seen 0.3 s old every 0.3 s; away from 60 s.
    for i in 0...1400 {
        now = Double(i) / 20
        if i % 6 == 0 {
            let grams = min(max(now - 0.3, 0) * 6, 250)
            h.link.isAway = now >= 60
            h.link.brewing = try brew("""
                {"abandoned": false, "phase": "brewing", "netG": \(grams + 15), "waterG": \(grams), "targetG": 250,
                 "doseMinG": 15, "doseMaxG": 16, "elapsedS": \(now), "zone": "\(grams < 248 ? "under" : "on")"}
                """)
            await h.display.refreshBrew(now: t.addingTimeInterval(now))
        }
        feel.look(at: t.addingTimeInterval(now))
    }
    let ticks = felt.filter { $0.buzz == .near }
    #expect((6...16).contains(ticks.count))
    #expect((35.5...37.5).contains(ticks.first?.s ?? 0))
    #expect(zip(ticks, ticks.dropFirst()).allSatisfy { $1.near >= $0.near - 0.05 } && (ticks.last?.near ?? 0) > 0.75)
    let words = felt.filter { $0.buzz != .near }
    #expect(words.map(\.buzz) == [.enough, .lost])
    #expect((40.5...41.7).contains(words.first?.s ?? 0) && (62.5...64).contains(words.last?.s ?? 0))
}

@MainActor private final class NoScale: ScaleLink {
    var onEvent: ((ScaleEvent) -> Void)?
    func connect() {}
    func disconnect() {}
}

@MainActor @Test func aShortGapKeepsTheKitchensBrewAndALongOneDoesNot() async throws {
    let h = Home()
    let t = Date.now
    h.link.brewing = try brew(pourOver)
    await h.display.refreshBrew(now: t)
    #expect(h.display.brew?.look.waterG == 142)
    h.link.isAway = true
    await h.display.refreshBrew(now: t.addingTimeInterval(2))
    #expect(h.display.brew != nil)
    await h.display.refreshBrew(now: t.addingTimeInterval(4))
    #expect(h.display.brew == nil)
    h.link.isAway = false
    await h.display.refreshBrew(now: t.addingTimeInterval(5))
    #expect(h.display.brew != nil)
    h.link.brewing = nil // the display has let go of her
    await h.display.refreshBrew(now: t.addingTimeInterval(6))
    #expect(h.display.brew == nil)
}

@MainActor @Test func theKitchensBrewGoesWhenItIsNoLongerFollowed() async throws {
    let h = Home()
    h.link.brewing = try brew(pourOver)
    let following = Task { await h.display.followBrew() }
    for _ in 0..<100 where h.display.brew == nil { try await Task.sleep(for: .milliseconds(10)) }
    #expect(h.display.brew != nil)
    following.cancel()
    await following.value
    #expect(h.display.brew == nil)
    await h.display.refreshBrew()
    h.display.isOn = false
    #expect(h.display.brew == nil)
    await h.display.refreshBrew()
    #expect(h.display.brew == nil) // off: nothing is asked
}
