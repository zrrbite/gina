import Foundation
import Testing
import Wrist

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

@MainActor @Test func thePhonesOwnPourIsFelt() {
    let b = Bench().connected()
    var felt: [Buzz] = []
    let display = KitchenDisplay(link: NetworkDisplay(), store: UserDefaults(suiteName: "gina-\(UUID().uuidString)")!)
    let feel = PourFeel(coffee: b.coffee, display: display) { buzz, _ in felt.append(buzz) }
    let start = Date.now, startS = b.now
    func step(to grams: Double, over seconds: Double) {
        let from = b.grams
        for i in 1...Int(seconds * 10) {
            b.grams = from + (grams - from) * Double(i) / (seconds * 10)
            b.hold(0.1)
            feel.look(at: start.addingTimeInterval(b.now - startS))
        }
    }
    step(to: 15.5, over: 15)
    step(to: 15.5, over: 4)
    #expect(felt.last == .next && felt.filter { $0 == .enough }.count == 1 && felt.contains(.near))
    felt = []
    step(to: 15.5 + 250, over: 50)
    step(to: 15.5 + 250, over: 3)
    #expect(felt.first == .clockStarts && felt.last == .enough)
    #expect(Set(felt) == [.clockStarts, .near, .enough] && felt.filter { $0 == .enough }.count == 1)
    felt = []
    b.link.onEvent?(.lost)
    b.now += 0.3
    feel.look(at: start.addingTimeInterval(b.now - startS))
    #expect(felt == [.lost])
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
    #expect(b.coffee.note?.contains("Disconnected") == true)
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
    #expect(b.coffee.look.battery == 74 && b.coffee.look.batteryText == "battery 74 %")
}

@MainActor @Test func aLowBatteryAsksForTheCharger() {
    let b = Bench().connected()
    b.link.onEvent?(.battery(30, isRead: false))
    b.coffee.tick()
    #expect(!b.coffee.look.batteryIsLow)
    b.link.onEvent?(.battery(29, isRead: false))
    b.coffee.tick()
    #expect(b.coffee.look.batteryIsLow && b.coffee.look.batteryText == "battery 29 %, charge soon")
}

/// She drains with nobody listening, and answers 100 at first when she is back.
@MainActor @Test func aLevelFromBeforeTheLinkWasLostIsOld() {
    let b = Bench().connected()
    b.link.onEvent?(.battery(43, isRead: false))
    b.link.onEvent?(.lost)
    b.link.onEvent?(.connected)
    b.link.onEvent?(.battery(100, isRead: true))
    b.hold(1)
    #expect(b.coffee.look.battery == 43 && b.coffee.look.batteryIsOld)
    #expect(b.coffee.look.batteryText == "battery 43 % at last reading")
    b.link.onEvent?(.battery(41, isRead: false))
    b.hold(1)
    #expect(b.coffee.look.battery == 41 && !b.coffee.look.batteryIsOld)
}

@MainActor @Test func theProfilesAreTheConsoles() {
    #expect(Coffee.profiles.map(\.name) == ["Pour-over", "Full immersion", "Hybrid: immersion first",
                                            "Hybrid: pour-over first"])
    #expect(Coffee.profiles[0].steps == ["Open the valve", "Pour to 30 g: bloom", "Wait until 0:40",
                                         "Pour to 150 g by 1:15", "Pour to 250 g by 2:00", "Drawdown: let it drain"])
}

@MainActor @Test func aProfileWalksThroughItsStepsAndIsLogged() {
    let b = Bench()
    var logged: [String] = []
    b.coffee.onFinish = { logged.append($0) }
    b.coffee.wallClock = { Calendar(identifier: .gregorian).date(from: DateComponents(year: 2026, month: 12, day: 24, hour: 8, minute: 5))! }
    b.coffee.profile = Coffee.profiles[0]
    _ = b.connected()
    b.grams = 15.5
    b.hold(3)
    #expect(b.coffee.look.phase == .ready && b.coffee.look.step == 0 && b.coffee.look.waitsForTap)
    b.coffee.confirmStep()
    #expect(b.coffee.look.step == 1 && b.coffee.look.targetG == 30)
    b.coffee.confirmStep() // a pour isn't done because you say so
    #expect(b.coffee.look.step == 1)
    b.pour(to: 45.5, over: 10)
    #expect(b.coffee.look.step == 2 && b.coffee.look.targetG == 30)
    b.hold(32)
    #expect(b.coffee.look.step == 3 && b.coffee.look.targetG == 150)
    b.pour(to: 165.5, over: 25)
    b.pour(to: 265.5, over: 34)
    b.hold(3)
    #expect(b.coffee.look.step == 5 && b.coffee.look.waitsForTap && logged.isEmpty)
    b.coffee.confirmStep()
    #expect(b.coffee.look.phase == .done)
    b.coffee.tick()
    b.coffee.tick()
    #expect(logged.count == 1)
    #expect(logged.first?.hasPrefix("2026-12-24 08:05,Pour-over,15.5,250") == true)
    // The next one starts at the first step.
    b.coffee.tare()
    #expect(b.coffee.look.step == 0)
}

@MainActor @Test func theProfileIsKeptAndSurvivesConnecting() {
    let store = UserDefaults(suiteName: "gina-\(UUID().uuidString)")!
    let coffee = Coffee(link: FakeLink(), store: store)
    #expect(coffee.profile == nil)
    coffee.profile = Coffee.profiles[1]
    let again = Coffee(link: FakeLink(), store: store)
    #expect(again.profile?.name == "Full immersion")
    again.connect()
    #expect(again.look.targetG == 250 && again.look.step == 0)
    again.profile = nil
    #expect(Coffee(link: FakeLink(), store: store).profile == nil)
}

@MainActor @Test func aFreeBrewIsLoggedWhenStoppedAndOnlyOnce() {
    let b = Bench().connected()
    var logged: [String] = []
    b.coffee.onFinish = { logged.append($0) }
    b.coffee.stop() // nothing runs
    #expect(logged.isEmpty)
    b.grams = 15.5
    b.hold(3)
    b.pour(to: 265.5, over: 112)
    b.hold(3)
    b.coffee.stop()
    b.coffee.stop()
    #expect(logged.count == 1 && logged[0].contains(",free brew,15.5,250") && logged[0].hasSuffix(",yes\n"))
}

@MainActor @Test func theTimeToPourIsTheSameForEverySize() {
    let b = Bench().connected()
    #expect(b.coffee.look.chase == nil) // the coffee is still going in
    b.coffee.size = 3 // 750 g
    b.grams = 46
    b.hold(3)
    #expect(b.coffee.look.chase?.text == "2:00 left")
    b.pour(to: 46 + 400, over: 60)
    let half = b.coffee.look.chase
    #expect(half?.pace == .early && half?.isOver == false && abs((half?.gone ?? 0) - 0.5) < 0.02)
    #expect(half?.windowStart == 0.875)
    b.pour(to: 46 + 750, over: 52)
    b.hold(3)
    #expect(b.coffee.look.chase?.pace == .onTime && b.coffee.look.chase?.text == "on time")
}

@Test func theChaseSaysHowItStands() {
    var look = CoffeeLook()
    look.phase = .brewing
    #expect(look.chase == nil) // nothing to race
    look.pourWindow = 105...120
    look.elapsedS = 57.9
    #expect(look.chase?.text == "1:03 left")
    look.elapsedS = 120.9 // the clock still says 2:00
    #expect(look.chase?.pace == .onTime && look.chase?.text == "0:00 left")
    look.elapsedS = 125
    #expect(look.chase?.pace == .late && look.chase?.text == "0:05 late" && look.chase?.gone == 1)
    look.pouredS = 92.3
    #expect(look.chase?.pace == .early && look.chase?.text == "0:13 early" && look.chase?.isOver == true)
}

@MainActor @Test func aForgottenBrewCountsIfAllTheWaterWentIn() {
    for (water, counts) in [(100.0, 0), (250.0, 1)] {
        let b = Bench().connected()
        var logged = 0
        b.coffee.onFinish = { _ in logged += 1 }
        b.grams = 15.5
        b.hold(3)
        b.pour(to: 15.5 + water, over: 60)
        b.hold(620)
        #expect(b.coffee.look.isAbandoned && logged == counts)
    }
}

@MainActor @Test func theLogIsKeptAndAKnockCanGo() throws {
    let folder = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
    let log = BrewLog(folder: folder)
    #expect(log.brews.isEmpty && log.trouble == nil)
    log.add("2026-12-24 08:05,Pour-over,15.5,250.1,150,104,yes\n")
    log.add("2026-12-24 09:00,free brew,,0.1,22,13,no\n")
    #expect(log.brews.map(\.when) == ["2026-12-24 09:00", "2026-12-24 08:05"])
    #expect(log.brews[1].profile == "Pour-over" && log.brews[1].doseG == 15.5 && log.brews[1].onTime == true)
    #expect(log.brews[0].doseG == nil && log.count == .init(brews: 2, onTime: 1, streak: 0, bestStreak: 1))
    log.remove(log.brews[0])
    let again = BrewLog(folder: folder)
    #expect(again.brews.map(\.waterG) == [250.1] && again.count.streak == 1)
    #expect(try String(contentsOf: folder.appending(path: "brews.csv"), encoding: .utf8)
        == "when,profile,dose_g,water_g,seconds,pour_s,on_time\n2026-12-24 08:05,Pour-over,15.5,250.1,150,104,yes\n")
}

@MainActor @Test func theKitchensBrewsAreShownWithThePhones() throws {
    let folder = FileManager.default.temporaryDirectory.appending(path: UUID().uuidString)
    let log = BrewLog(folder: folder)
    log.add("2026-12-24 08:05,Pour-over,15.5,250.1,150,104,yes\n")
    log.kitchen("when,profile,dose_g,water_g,seconds,pour_s,on_time\n2026-12-23 08:00,free brew,15.0,250.0,170,105,yes\nnonsense\n2026-12-25 08:00,free brew,15.0,250.0,170,130,no\n")
    #expect(log.brews.map(\.isKitchens) == [true, false, true] && log.brews.map(\.when).last == "2026-12-23 08:00")
    #expect(log.count == .init(brews: 3, onTime: 2, streak: 0, bestStreak: 2))
    log.remove(log.brews[0]) // not the phone's to remove
    #expect(log.brews.count == 3)
    log.kitchen("") // nothing heard isn't an empty log
    let again = BrewLog(folder: folder)
    #expect(again.brews == log.brews)
    #expect(try !String(contentsOf: folder.appending(path: "brews.csv"), encoding: .utf8).contains("free brew"))
    log.remove(log.brews[1])
    #expect(log.brews.allSatisfy(\.isKitchens) && log.brews.count == 2)
}
