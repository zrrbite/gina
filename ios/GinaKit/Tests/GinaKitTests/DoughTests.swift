import Foundation
import Testing

@testable import GinaKit
@testable import GinaViews

@Test func theBoxsColourSaysHowItIs() {
    let box = BoxReadings(low: 25, high: 29, minutes: [])
    #expect(BoxState(celsius: 24.94, box: box).name == "Box, too cold")
    #expect(BoxState(celsius: 24.96, box: box).isRight && BoxState(celsius: 29.04, box: box).isRight)
    #expect(BoxState(celsius: 29.06, box: box).name == "Box, too warm")
    #expect(BoxState(celsius: nil, box: nil).name == "Box, no reading")
}
