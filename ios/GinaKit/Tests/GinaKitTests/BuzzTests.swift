import Foundation
import Testing
@testable import Wrist

private let t0 = Date(timeIntervalSince1970: 1_000_000)
private func at(_ s: Double) -> Date { t0.addingTimeInterval(s) }

private func coffee(_ grams: Double, at s: Double) -> WristBrew {
    WristBrew(phase: .coffee, zone: .under, grams: grams, targetG: 250, doseMinG: 15, doseMaxG: 16, elapsedS: 0, readAt: at(s))
}

private func water(_ grams: Double, of target: Double = 250, at s: Double, phase: WristBrew.Phase = .brewing,
                   step: Int? = nil, pouredS: Double? = nil) -> WristBrew {
    WristBrew(phase: phase, zone: grams < target - 2 ? .under : grams > target + 2 ? .over : .on, grams: grams,
              targetG: target, doseMinG: 15, doseMaxG: 16, elapsedS: s, readAt: at(s), pouredS: pouredS,
              pourWindow: 105...120, step: step)
}

private struct Felt { let s: Double; let buzz: Buzz }

/// A reading every 0.4 s, that old when it comes, and a look in between
/// twenty times a second, as on the watch.
private func felt(from start: Double = 0, for length: Double, _ reading: (Double) -> WristBrew) -> [Felt] {
    var feel = BrewFeel()
    var all: [Felt] = []
    for i in 0...Int(length * 20) {
        let s = start + Double(i) / 20
        if i % 8 == 0, let buzz = feel.hear(reading(s - 0.4), at: at(s)) { all.append(Felt(s: s, buzz: buzz)) }
        if let buzz = feel.tick(at: at(s)) { all.append(Felt(s: s, buzz: buzz)) }
    }
    return all
}

@Test func theTicksQuickenAsTheWaterNearsItsTarget() throws {
    // 6 g a second, stopped at 250 g after 41.7 s.
    let all = felt(for: 60) { water(min($0 * 6, 250), at: $0) }
    let ticks = all.filter { $0.buzz == .near }.map(\.s)
    let first = try #require(ticks.first)
    #expect((35.5...37.5).contains(first)) // about 30 g before
    #expect((6...16).contains(ticks.count))
    let pauses = zip(ticks, ticks.dropFirst()).map { $1 - $0 }
    #expect(pauses.allSatisfy { $0 >= 0.29 && $0 <= 1.06 })
    #expect(zip(pauses, pauses.dropFirst()).allSatisfy { $1 <= $0 + 0.06 })
    #expect(all.filter { $0.buzz != .near }.map(\.buzz) == [.enough])
    // Told a little early, and then it is quiet.
    #expect(all.last?.buzz == .enough && (40.5...41.7).contains(all.last?.s ?? 0))
}

@Test func aPourThatStopsShortStopsTheTicks() {
    let all = felt(for: 60) { water(min($0 * 6, 235), at: $0) }
    #expect(!all.isEmpty && all.allSatisfy { $0.buzz == .near && $0.s < 42 })
}

@Test func wordToStopThatCameTooEarlyIsGivenAgain() {
    // Stopped on the word at 240 g, then poured on after 5 s.
    let all = felt(for: 70) { water($0 < 45 ? min($0 * 6, 243) : min(243 + ($0 - 45) * 3, 250), at: $0) }
    #expect(all.filter { $0.buzz == .enough }.count <= 2 && all.last?.buzz == .enough && (all.last?.s ?? 0) > 45)
}

@Test func aScaleAtRestIsQuiet() {
    // 0.15 g of noise, close to the target.
    #expect(felt(for: 30) { water(240 + 0.15 * sin($0 * 7), at: $0) }.isEmpty)
    #expect(felt(for: 30) { coffee(14.5 + 0.15 * sin($0 * 7), at: $0) }.isEmpty)
}

@Test func theCoffeeIsFeltToo() {
    // A gram a second up to 15.3 g, and swaying about the 15 it needs.
    let all = felt(for: 40) { coffee($0 < 15.3 ? $0 : 15.1 + 0.2 * sin($0 * 5), at: $0) }
    #expect(all.filter { $0.buzz == .enough }.count == 1)
    #expect(all.first?.buzz == .near && (11...13).contains(all.first?.s ?? 0))
    #expect(Set(all.map(\.buzz)) == [.near, .enough])
}

@Test func aWetFilterIsNotTooMuchAndADripperIsNoCoffee() {
    #expect(felt(for: 10) { coffee($0 < 5 ? 0 : 20, at: $0) }.map(\.buzz) == [.enough])
    #expect(felt(for: 10) { coffee($0 < 5 ? 0 : 310, at: $0) }.isEmpty)
}

private func after(_ readings: [WristBrew?]) -> [Buzz?] {
    var feel = BrewFeel()
    return readings.enumerated().map { feel.hear($1, at: at($1.map { $0.elapsedS } ?? Double($0))) }
}

@Test func theBrewIsFeltFromTheDoseToTheEnd() {
    #expect(after([water(0, at: 0, phase: .ready), water(4, at: 1)]) == [nil, .clockStarts])
    #expect(after([water(249, at: 118), water(253, at: 119)]) == [nil, .over])
    #expect(after([water(244, at: 118), water(253, at: 119), water(253, at: 120)]) == [nil, .over, nil])
    #expect(after([water(250, at: 200, pouredS: 110), water(250, at: 201, phase: .done, pouredS: 110)]) == [nil, .done])
    var feel = BrewFeel()
    #expect(feel.hear(coffee(15.5, at: 0), at: at(0)) == nil)
    #expect(feel.hear(water(0, at: 1, phase: .ready), at: at(1)) == .next)
}

@Test func aCarafeLiftedAndPutBackIsQuiet() {
    // Poured to 250 g, lifted at 50 s, set down hard at 54 s and at rest a moment later.
    let all = felt(for: 70) { s in
        let grams = s < 50 ? min(s * 6, 250) : s < 54 ? -310 : s < 54.5 ? 290 : 250
        return water(grams, at: s)
    }
    #expect(all.filter { $0.buzz != .near }.map(\.buzz) == [.enough])
    #expect(all.allSatisfy { $0.s < 42 })
}

@Test func aClockThatIsCalledOffIsFelt() {
    #expect(after([water(4, at: 1), water(0, at: 0, phase: .ready)]) == [nil, .back])
    #expect(after([water(4, at: 1), coffee(0, at: 2)]) == [nil, .back])
}

@Test func aBrewNobodyCameBackToEndsQuietly() {
    var ended = water(120, at: 900, phase: .done)
    ended.isAbandoned = true
    #expect(after([water(120, at: 899), ended]) == [nil, nil])
}

@Test func coffeeThatIsNoLongerWeighedIsTold() {
    var feel = BrewFeel()
    #expect(feel.hear(coffee(8, at: 0), at: at(0)) == nil)
    #expect(feel.hear(nil, at: at(6)) == .lost)
    // An empty scale is nobody's loss.
    #expect(feel.hear(coffee(0, at: 10), at: at(10)) == nil)
    #expect(feel.hear(nil, at: at(16)) == nil)
}

@Test func theTimeToPourIsFelt() {
    #expect(after([water(200, at: 104.6), water(202, at: 105), water(204, at: 105.4)]) == [nil, .windowOpens, nil])
    #expect(after([water(230, at: 119.8), water(231, at: 120.2)]) == [nil, .timeIsUp])
    #expect(after([water(250, at: 104.6, pouredS: 100), water(250, at: 105, pouredS: 100)]) == [nil, nil])
}

@Test func eachStepOfARecipeHasItsOwnTarget() {
    #expect(after([
        water(146, of: 150, at: 70, step: 1), water(149, of: 150, at: 71, step: 2), // in: wait
        water(149, of: 150, at: 72, step: 2), water(149, of: 250, at: 73, step: 3), // pour on
        water(247, of: 250, at: 74, step: 3), water(249, of: 250, at: 75, step: 3),
    ]) == [nil, .enough, nil, .next, nil, .enough])
}

@Test func aBrewThatIsGoneIsToldOnce() {
    var feel = BrewFeel()
    #expect(feel.hear(water(100, at: 10), at: at(10)) == nil)
    #expect(feel.hear(nil, at: at(16)) == .lost)
    #expect(feel.hear(nil, at: at(17)) == nil)
    // Opened again long after: nothing that is news.
    #expect(feel.hear(water(100, at: 20), at: at(20)) == nil)
    #expect(feel.hear(nil, at: at(900)) == nil)
    #expect(feel.hear(water(100, at: 1000), at: at(1000)) == nil)
    #expect(feel.hear(water(250, at: 1100), at: at(1100)) == nil)
}

@Test func theTimersLastSecondsAreFelt() {
    let state = WristState(
        timers: [WristTimer(id: UUID(), title: "RICE", startedAt: t0, endsAt: at(60))],
        kitchen: [WristKitchenTimer(title: "OVEN", startedAt: t0, endsAt: at(100), isMuted: true)])
    var all: [Felt] = []
    for i in 1...1200 {
        let s = Double(i) / 10
        if let buzz = state.buzz(after: at(s - 0.1), through: at(s)) { all.append(Felt(s: s.rounded(), buzz: buzz)) }
    }
    #expect(all.map(\.s) == [57, 58, 59, 60, 97, 98, 99, 100])
    #expect(all.map(\.buzz) == [.soon, .soon, .soon, .rang, .soon, .soon, .soon, .rang])
    #expect(state.isNearAnEnd(at: at(56)) && !state.isNearAnEnd(at: at(50)) && !state.isNearAnEnd(at: at(61)))
}

@Test func whatWasAskedForIsFelt() {
    let id = UUID()
    #expect(WristAsk.look.buzz == nil && WristAsk.brew.buzz == nil)
    #expect(WristAsk.start(title: "", minutes: 3).buzz == .started && WristAsk.step(1).buzz == .started)
    #expect(WristAsk.remove(id).buzz == .stopped && WristAsk.rings(id, true).buzz == .changed)
}
