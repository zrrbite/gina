import Foundation
import Testing

@testable import GinaKit

private let t0 = Date(timeIntervalSince1970: 1_000_000)

/// A step of an hour, `minutes` into it, in a box that was this warm.
private func pace(_ celsius: Double, given: Int = 60, meant: Int = 60, minutes: Int = 30) -> BoxPace? {
    pace({ _ in celsius }, given: given, meant: meant, minutes: minutes)
}

private func pace(_ celsius: (Int) -> Double, given: Int = 60, meant: Int = 60, minutes: Int = 30) -> BoxPace? {
    let timer = KitchenTimer(id: UUID(), title: "COIL FOLD 1", minutes: given,
                             endsAt: t0.addingTimeInterval(Double(given) * 60))
    // Before the step began it was colder still, which is not of it.
    let box = BoxReadings(low: 25, high: 29, minutes: (-60..<minutes).map {
        .init(at: t0.addingTimeInterval(Double($0) * 60), celsius: $0 < 0 ? 10 : celsius($0))
    })
    return BoxPace(box, timer: timer, meant: meant, now: t0.addingTimeInterval(Double(minutes) * 60))
}

@Test func aColdBoxTakesLonger() {
    #expect(pace(25) == nil && pace(27) == nil && pace(29) == nil)
    #expect(pace(24.8) == nil) // two minutes
    #expect(pace(24)?.moreMinutes == 10)
    #expect(pace(22.5)?.moreMinutes == 25)
    #expect(pace(20)?.moreMinutes == 60)
    #expect(pace(12)?.moreMinutes == 60) // twice the time at most
    #expect(pace(22.5)?.box == .cold && pace(22.5)?.readyAt == t0.addingTimeInterval(85 * 60))
}

@Test func aWarmBoxIsSooner() {
    #expect(pace(31)?.moreMinutes == -15 && pace(31)?.box == .warm)
    // Over already: the alarm goes to the next moment there is.
    #expect(pace(40, minutes: 40)?.readyAt == t0.addingTimeInterval(45 * 60))
}

@Test func whatIsToComeGoesByTheBoxNow() {
    // Cold for half an hour, and right for the last quarter: what it lost stays.
    let warmed = pace({ $0 < 30 ? 20 : 27 }, minutes: 45)
    #expect(warmed?.moreMinutes == 15 && warmed?.box == .right)
}

@Test func whatItWasGivenCounts() {
    #expect(pace(22.5, given: 85) == nil)
    #expect(pace(20, given: 85)?.moreMinutes == 35)
    #expect(pace(27, given: 85)?.moreMinutes == -25) // moved for the cold, which is over
    // A quarter of an hour is nothing to a starter's six.
    #expect(pace(24.7, given: 360, meant: 360) == nil)
    #expect(pace(22.5, given: 360, meant: 360)?.moreMinutes == 150)
}

@Test func aFewMinutesSayNothing() {
    #expect(pace(20, minutes: 9) == nil)
    #expect(pace(20, minutes: 10) != nil)
}

@Test func keptIsKeptUntilItIsAnother() {
    #expect(pace(22.5)?.isNews(after: nil) == true)
    #expect(pace(22.5)?.isNews(after: 25) == false && pace(22.5)?.isNews(after: 20) == false)
    #expect(pace(20)?.isNews(after: 25) == true && pace(31)?.isNews(after: 25) == true)
}
