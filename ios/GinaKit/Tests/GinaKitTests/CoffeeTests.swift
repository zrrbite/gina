import Foundation
import Testing

@testable import GinaKit

/// Stands in for Bluetooth: no scale is touched.
@MainActor private final class FakeLink: ScaleLink {
    var onEvent: ((ScaleEvent) -> Void)?
    var isWanted = false
    func connect() { isWanted = true }
    func disconnect() { isWanted = false }
}

/// A Gina on the bench: grams in, her raw counts out, ten times a second.
@MainActor private final class Bench {
    let link = FakeLink()
    let coffee: Coffee
    var now = 1000.0
    var grams = 0.0

    init() {
        coffee = Coffee(link: link, store: UserDefaults(suiteName: "gina-\(UUID().uuidString)")!)
        coffee.clock = { [unowned self] in now }
    }

    func send(counts: UInt32) {
        link.onEvent?(.weight(withUnsafeBytes(of: counts.littleEndian) { Data($0) }))
    }

    func hold(_ seconds: Double) {
        for _ in 0..<Int(seconds * 10) {
            now += 0.1
            send(counts: UInt32(26944 + grams * 21.728))
        }
    }

    func pour(to end: Double, over seconds: Double) {
        let step = (end - grams) / (seconds * 10)
        for _ in 0..<Int(seconds * 10) {
            grams += step
            hold(0.1)
        }
    }

    func connected() -> Bench {
        coffee.connect()
        link.onEvent?(.connected)
        link.onEvent?(.calibration(Data([0xe0, 0x54, 0, 0])))
        hold(1)
        return self
    }
}

@MainActor @Test func aBrewRunsAsOnTheConsole() {
    let b = Bench().connected()
    #expect(b.coffee.look.phase == .weighingCoffee)
    b.grams = 15.5
    b.hold(3)
    #expect(b.coffee.look.phase == .ready)
    #expect(abs((b.coffee.look.doseG ?? 0) - 15.5) < 0.1)
    b.pour(to: 15.5 + 250, over: 60)
    #expect(b.coffee.look.phase == .brewing)
    #expect(abs(b.coffee.look.waterG - 250) < 1)
    #expect(b.coffee.look.zone == .on)
    b.hold(5)
    let poured = b.coffee.look.pouredS ?? 0
    #expect(poured > 55 && poured < 61)
    // The clock runs on without readings, from the first water.
    b.now += 30
    b.coffee.tick()
    #expect(abs(b.coffee.look.elapsedS - 95) < 2)
    b.coffee.stop()
    #expect(b.coffee.look.phase == .done)
}

@MainActor @Test func theRealRecordingReadsRight() throws {
    let csv = URL(filePath: #filePath).deletingLastPathComponent()
        .appending(path: "../../../../captures/2026-11-28-handson.csv").standardizedFileURL
    let b = Bench()
    b.coffee.connect()
    b.link.onEvent?(.connected)
    var heaviest = 0.0, lightest = 0.0, at80 = 0.0, readings = 0
    for line in try String(contentsOf: csv, encoding: .utf8).split(whereSeparator: \.isNewline).dropFirst() {
        let f = line.split(separator: ",")
        guard f[3] == "1522", let t = Double(f[1]), let raw = UInt32(f[5]) else { continue }
        b.now = t
        b.send(counts: raw)
        heaviest = max(heaviest, b.coffee.look.netG)
        lightest = min(lightest, b.coffee.look.netG)
        if t < 80 { at80 = b.coffee.look.netG }
        readings += 1
    }
    #expect(readings > 2900)
    #expect(abs(at80 - 208.4) < 0.3) // the 209 g object at rest
    #expect(abs(b.coffee.look.netG) < 0.3) // and gone again
    // A hand moved the Gina between 212 and -66 g. Her glitches would read
    // from -1100 to 498 g: none may show.
    #expect(heaviest < 213 && lightest > -67)
}

@MainActor @Test func theSizeSetsTheTargetAndIsKept() {
    let store = UserDefaults(suiteName: "gina-\(UUID().uuidString)")!
    let coffee = Coffee(link: FakeLink(), store: store)
    #expect(Coffee.sizes.map(\.name) == ["250 g", "375 g", "500 g", "750 g", "RATIO"])
    coffee.size = 2
    #expect(coffee.look.targetG == 500 && coffee.look.doseRange == 30...32)
    #expect(Coffee(link: FakeLink(), store: store).size == 2)
}

@MainActor @Test func theRatioFollowsTheCoffee() {
    let b = Bench().connected()
    b.coffee.size = 4
    b.grams = 18
    b.hold(3)
    b.coffee.coffeeIsIn()
    #expect(b.coffee.look.phase == .ready)
    #expect(b.coffee.look.targetG == 300)
}

@MainActor @Test func theGinaIsLetGoWhenNothingMoves() {
    let b = Bench().connected()
    #expect(b.link.isWanted)
    b.hold(Coffee.letGoAfterS - 2)
    b.coffee.tick()
    #expect(b.link.isWanted && b.coffee.link == .connected)
    b.hold(5)
    b.coffee.tick()
    #expect(!b.link.isWanted && b.coffee.link == .idle)
    #expect(b.coffee.note?.contains("Let go") == true)
}

@MainActor @Test func aBrewIsntLetGoInItsPause() {
    let b = Bench().connected()
    b.grams = 15.5
    b.hold(3)
    b.pour(to: 100, over: 20)
    b.hold(Coffee.letGoAfterS + 5)
    b.coffee.tick()
    #expect(b.link.isWanted && b.coffee.look.phase == .brewing)
}

@MainActor @Test func leavingTheAppAndComingBackKeepsTheBrew() {
    let b = Bench().connected()
    b.grams = 15.5
    b.hold(3)
    b.pour(to: 115.5, over: 20)
    b.coffee.pause()
    #expect(!b.link.isWanted)
    b.now += 40
    b.coffee.resume()
    #expect(b.link.isWanted && b.coffee.link == .searching)
    b.link.onEvent?(.connected)
    b.grams = 215.5
    b.hold(2)
    #expect(b.coffee.look.phase == .brewing)
    #expect(abs(b.coffee.look.waterG - 200) < 1)
    #expect(b.coffee.look.elapsedS > 60)
    // Not asked for: coming back connects to nothing.
    b.coffee.letGo()
    b.coffee.resume()
    #expect(!b.link.isWanted)
}

@MainActor @Test func aLostLinkIsLookedForAgainAndSaysWhy() {
    let b = Bench().connected()
    b.link.onEvent?(.lost)
    #expect(b.coffee.link == .searching && b.link.isWanted)
    #expect(b.coffee.note == nil)
    b.now += Coffee.hintAfterS + 1
    b.coffee.tick()
    #expect(b.coffee.note?.contains("kitchen display") == true)
    b.link.onEvent?(.connected)
    b.hold(1)
    #expect(b.coffee.note == nil)
    b.link.onEvent?(.unavailable("Bluetooth is off."))
    #expect(b.coffee.link == .idle && b.coffee.note == "Bluetooth is off.")
}

@MainActor @Test func theBatteryReadOnConnectingIsntBelievedAtOnce() {
    let b = Bench().connected()
    b.link.onEvent?(.battery(100, isRead: true))
    b.coffee.tick()
    #expect(b.coffee.look.battery == nil)
    b.link.onEvent?(.battery(74, isRead: false))
    b.coffee.tick()
    #expect(b.coffee.look.battery == 74)
}
