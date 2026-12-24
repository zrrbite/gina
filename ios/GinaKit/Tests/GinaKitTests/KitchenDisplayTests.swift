import Foundation
import Testing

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

    func timers() async throws -> [DisplayTimer] {
        if isAway { throw Away() }
        return running
    }

    var log = ""
    var logAsked = 0
    func brews() async throws -> String {
        logAsked += 1
        return log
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

@MainActor @Test func nothingIsSharedUnlessAskedFor() async {
    let fresh = KitchenDisplay(link: FakeLink(), store: UserDefaults(suiteName: "gina-\(UUID().uuidString)")!)
    #expect(!fresh.isOn && !fresh.ringsThere)
    let h = Home(rings: false)
    await h.book.start(title: "pizza", minutes: 20)
    h.book.remove(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.asked.isEmpty && h.display.isFound)
}

@MainActor @Test func aBakesStepStaysOnThePhone() async {
    let h = Home()
    await h.book.startStep(Bake.steps[0])
    h.book.remove(h.book.timers[0])
    await h.display.refresh()
    #expect(h.link.asked.isEmpty)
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
    #expect(!h.display.canShare(h.book.timers[0]))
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
