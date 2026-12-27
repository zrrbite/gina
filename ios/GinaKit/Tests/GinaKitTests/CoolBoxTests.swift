import Foundation
import Testing

@testable import GinaKit

private let t0 = Date(timeIntervalSince1970: 1_000_000)

/// A step of an hour, half an hour into it, in a box that was this warm.
private func cool(_ celsius: Double, given: Int = 60, meant: Int = 60, minutes: Int = 30) -> CoolBox? {
    let timer = KitchenTimer(id: UUID(), title: "COIL FOLD 1", minutes: given,
                             endsAt: t0.addingTimeInterval(Double(given) * 60))
    // Before the step began it was colder still, which is not of it.
    let box = BoxReadings(low: 25, high: 29, minutes: (-60..<minutes).map {
        .init(at: t0.addingTimeInterval(Double($0) * 60), celsius: $0 < 0 ? 10 : celsius)
    })
    return CoolBox(box, timer: timer, meant: meant, now: t0.addingTimeInterval(1800))
}

@Test func aColdBoxTakesLonger() {
    #expect(cool(25) == nil && cool(27) == nil && cool(31) == nil)
    #expect(cool(24.8) == nil) // two minutes
    #expect(cool(24)?.moreMinutes == 10)
    #expect(cool(22.5)?.moreMinutes == 25)
    #expect(cool(20)?.moreMinutes == 60)
    #expect(cool(12)?.moreMinutes == 60) // twice the time at most
    #expect(abs((cool(22.5)?.celsius ?? 0) - 22.5) < 0.001)
}

@Test func whatItWasGivenCounts() {
    #expect(cool(22.5, given: 85) == nil)
    #expect(cool(20, given: 85)?.moreMinutes == 35)
    // A quarter of an hour is nothing to a starter's six.
    #expect(cool(24.7, given: 360, meant: 360) == nil)
    #expect(cool(22.5, given: 360, meant: 360)?.moreMinutes == 150)
}

@Test func aFewMinutesSayNothing() {
    #expect(cool(20, minutes: 9) == nil)
    #expect(cool(20, minutes: 10) != nil)
}
