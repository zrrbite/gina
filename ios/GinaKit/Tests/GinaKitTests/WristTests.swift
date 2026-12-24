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
    let asks: [WristAsk] = [.look, .start(title: "ÆBLE", minutes: 25), .remove(UUID())]
    for ask in asks { #expect(WristMail.open(WristAsk.self, WristMail.pack(ask)) == ask) }
    #expect(WristMail.open(WristAsk.self, [:]) == nil)
    #expect(WristMail.open(WristAsk.self, WristMail.pack("nonsense")) == nil)
}

@Test func theCrownAndTheLengths() {
    #expect(WristTime.choices.first == 1 && WristTime.choices.last == 240)
    #expect(WristTime.choices == WristTime.choices.sorted() && Set(WristTime.choices).count == WristTime.choices.count)
    for m in WristTime.choices { #expect(WristTime.length(m) == Kitchen.length(minutes: m)) }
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
