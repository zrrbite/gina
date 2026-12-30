import AppKit
import Foundation
import SwiftUI
import Testing

@testable import ProofingKit

private let now = Date(timeIntervalSince1970: 1_798_200_000)

private typealias Minutes = [(ago: Int, celsius: Double)]

/// As ../server/proofing_box.py's /temperature.json has it, from a machine
/// whose clock is a minute ahead: the box's, and the other's if any.
private func reading(_ celsius: String, readAgo: Double = 1, minutes: Minutes = [],
                     other: String = "null", otherMinutes: Minutes = []) throws -> ProofingReading {
    let there = now.timeIntervalSince1970 + 60
    func sensor(_ id: String, _ name: String, _ celsius: String, _ readAt: String, _ minutes: Minutes) -> String {
        let list = minutes.map { "[\(Int(there) - $0.ago * 60), \($0.celsius)]" }.joined(separator: ", ")
        return #"{"id": "\#(id)", "name": "\#(name)", "celsius": \#(celsius), "readAt": \#(readAt), "minutes": [\#(list)]}"#
    }
    let box = sensor("box", "Box", celsius, "\(there - readAgo)", minutes)
    let beside = sensor("other", "Radio Shimmer", other, other == "null" ? "null" : "\(there - 3)", otherMinutes)
    let json = #"{"now": \#(there), "low": 25.0, "high": 29.0, "sensors": [\#(box), \#(beside)]}"#
    let decoder = JSONDecoder()
    decoder.userInfo[ProofingReading.clock] = now
    return try decoder.decode(ProofingReading.self, from: Data(json.utf8))
}

@MainActor private final class FakeBox: ProofingLink {
    struct Away: Error {}
    var isAway = false
    var now: ProofingReading
    init(_ now: ProofingReading) { self.now = now }
    func reading() async throws -> ProofingReading {
        if isAway { throw Away() }
        return now
    }
}

@Test func bothAreRead() throws {
    let r = try reading("27.24", minutes: [(12, 24), (11, 25.5), (5, 27), (4, 27.1)], other: "22.5")
    #expect(r.main.id == .box && r.main.celsius == 27.24 && r.state == .right && r.range == 25...29)
    #expect(r.main.readAt == now.addingTimeInterval(-1)) // by its age, not the other clock
    #expect(r.main.points.map(\.run) == [0, 0, 1, 1] && r.main.points.last?.at == now.addingTimeInterval(-240))
    #expect(r.others.map(\.id) == [.other] && r.others.first?.celsius == 22.5) // and the state is the main one's
    #expect(r.sensors.map(\.name) == ["Box", "Radio Shimmer"])
    #expect(try reading("24.9").state == .cold && reading("29.1").state == .warm)
    #expect(try reading("24.95").state == .right && reading("24.94").state == .cold) // as shown: 25.0 and 24.9
    #expect(try reading("29.04").state == .right && reading("29.05").state == .warm)
    let silent = try reading("null", readAgo: 600)
    #expect(silent.main.celsius == nil && silent.state == nil && silent.main.readAt == now.addingTimeInterval(-600))
    #expect(silent.others.first?.readAt == nil && !silent.main.isFaulty)
}

@Test func theHoursShownEndTogether() throws {
    let r = try reading("27", minutes: [(90, 24), (70, 25), (30, 26), (10, 27)], other: "27", otherMinutes: [(80, 20), (65, 21), (40, 22)])
    #expect(r.lines(hours: 1).map { $0.points.map(\.celsius) } == [[26, 27], [21, 22]]) // sixty minutes, not sixty-one
    #expect(try reading("null").lines(hours: 1).isEmpty)
}

@Test func theMinutesInTheRangeAreCounted() throws {
    // Its edges count; the gap, the other one and what is before the hour don't.
    let r = try reading("27", minutes: [(90, 27), (50, 24.94), (49, 24.98), (20, 27), (19, 29.04), (18, 29.1)],
                        other: "27", otherMinutes: [(20, 27), (19, 27), (18, 27)])
    #expect(r.minutesRight(hours: 1) == (3, 5))
    #expect(r.minutesRight(hours: 3) == (4, 6))
    #expect(try reading("null").minutesRight(hours: 1) == (0, 0))
}

@Test func theGraphEndsAtTheTopOfTheRangeUnlessALineGoesOver() throws {
    // The range here is 25 to 29.
    func scale(_ celsius: Double) throws -> ClosedRange<Double> {
        let r = try reading("27", minutes: [(2, 27), (1, 27)], other: "20", otherMinutes: [(2, celsius)])
        return r.scale(r.lines(hours: 1))
    }
    #expect(try scale(27) == 23...29)
    #expect(try scale(23.8) == 23...29)
    #expect(try scale(20.2) == 19...29)
    // What shows as 29.0 is in the range; over it, there is room above the line.
    #expect(try scale(29.04) == 23...29)
    #expect(try scale(29.1) == 23...30)
    #expect(try scale(31) == 23...32)
}

@Test func aFaultIsNoTemperature() throws {
    let json = #"{"now": 5, "low": 25, "high": 29, "sensors": [{"id": "box", "name": "Box", "celsius": null, "fault": true, "readAt": 2, "seenAt": 4, "minutes": []}]}"#
    let decoder = JSONDecoder()
    decoder.userInfo[ProofingReading.clock] = now
    let r = try decoder.decode(ProofingReading.self, from: Data(json.utf8))
    #expect(r.main.isFaulty && r.state == nil)
    #expect(r.main.readAt == now.addingTimeInterval(-3) && r.main.seenAt == now.addingTimeInterval(-1))
}

@Test func anUnknownSensorIsPassedOver() throws {
    func read(_ ids: String...) throws -> ProofingReading {
        let all = ids.map { #"{"id": "\#($0)", "name": "It", "celsius": 20, "readAt": 4, "minutes": []}"# }.joined(separator: ", ")
        return try JSONDecoder().decode(ProofingReading.self, from: Data(#"{"now": 5, "low": 25, "high": 29, "sensors": [\#(all)]}"#.utf8))
    }
    #expect(try read("oven", "other").main.id == .other)
    #expect(throws: (any Error).self) { try read("oven") }
}

private func mark(_ name: String, _ from: Double, _ to: Double) -> ProofingMark {
    ProofingMark(name: name, from: now.addingTimeInterval(-from * 60), to: now.addingTimeInterval(-to * 60))
}

@Test func aMarkSaysHowWarmItWasThen() throws {
    let r = try reading("27", minutes: [(100, 20), (50, 24), (49, 26), (20, 27), (19, 28), (1, 30)], other: "27",
                        otherMinutes: [(50, 5)])
    let marks = [mark("FOLD 2", 20.5, -40), mark("FOLD 1", 50.5, 20.5), mark("LONG AGO", 200, 90), mark("AHEAD", -5, -9)]
    let hour = r.marked(marks, hours: 1, now: now)
    #expect(hour.map(\.id) == [1, 2] && hour.map(\.mark.name) == ["FOLD 1", "FOLD 2"])
    #expect(hour.map(\.isOver) == [true, false])
    #expect(hour[0].summary?.mean == 25 && hour[0].summary?.right == 1 && hour[0].summary?.of == 2)
    #expect(hour[1].summary?.right == 2 && hour[1].summary?.of == 3) // still on
    #expect(r.marked(marks, hours: 3).map(\.mark.name) == ["LONG AGO", "FOLD 1", "FOLD 2"])
    #expect(r.marked([mark("IN THE GAP", 40, 30)], hours: 1).first?.summary == nil)
    #expect(try reading("null").marked(marks, hours: 1).isEmpty)
}

@Test func aWhileIsSummedUp() throws {
    let it = try #require(ProofingReading.Summary([24.94, 24.98, 26, 29.3, 27.1], range: 25...29))
    #expect(it.lowest == 24.9 && it.highest == 29.3 && it.rise == 2.2)
    #expect(it.cold == 1 && it.right == 3 && it.warm == 1 && it.of == 5) // as shown: 25.0 is right
    #expect(ProofingReading.Summary([27, 26.5], range: 25...29)?.rise == -0.5)
    #expect(ProofingReading.Summary([], range: 25...29) == nil)
}

@Test func aWhileIsABarOfSpans() throws {
    let r = try reading("27", minutes: [(50, 24.94), (49, 24.96), (47, 27), (46, 29.2), (20, 27)])
    let spans = r.spans(r.main.points)
    #expect(spans.map(\.state) == [.cold, .right, .warm, .right]) // as shown: 24.96 is 25.0
    // A minute missed isn't a gap; 25 of them are.
    #expect(spans.map { $0.to.timeIntervalSince($0.from) / 60 } == [1, 3, 1, 1])
    #expect(spans[1].to == spans[2].from && spans[2].to < spans[3].from)
    #expect(r.spans([]).isEmpty)
    let hour = r.marked([mark("FOLD 1", 50, 45), mark("FOLD 2", 45, 30), mark("FOLD 3", 21, 19)], hours: 1, now: now)
    #expect(hour.map(\.spans.count) == [3, 0, 1])
    #expect(hour.map(\.verdict) == ["1 min cold, 1 min warm", "No readings then", "✓ all in the green"])
}

@Test func aMarkHasItsStretchOfTheLine() throws {
    let r = try reading("27", minutes: [(70, 24), (50, 25), (31, 26), (30, 27), (29, 28), (1, 27)], other: "20",
                        otherMinutes: [(50, 20), (30, 20)])
    let marks = [mark("FOLD 1", 75, 30.5), mark("FOLD 2", 30.5, 5), mark("LONG AGO", 300, 200)]
    let hour = r.marked(marks, hours: 1)
    // The hour's only, and up to where the next one begins: no break between them.
    #expect(hour.map { $0.points.map(\.celsius) } == [[25, 26, 27], [27, 28]])
    // The number is of those shown; the colour is its own, whichever are.
    #expect(hour.map(\.id) == [1, 2] && hour.map(\.place) == [1, 2])
    #expect(r.marked(marks, hours: 12).map(\.place) == [0, 1, 2])
}

@Test func oneBesideLeavesTheOthersTheirs() throws {
    let r = try reading("27", minutes: [(50, 25), (40, 26), (20, 27)])
    let folds = [mark("FOLD 1", 45, 30), mark("FOLD 2", 30, -30)]
    let from = now.addingTimeInterval(-55 * 60)
    let starter = ProofingMark(name: "STARTER", from: from, to: now.addingTimeInterval(3600), isBeside: true)
    let both = r.marked([starter] + folds, hours: 1, now: now)
    #expect(Array(both.prefix(2)) == r.marked(folds, hours: 1, now: now))
    #expect(both.map(\.label) == ["1", "2", "S"] && Set(both.map(\.id)).count == 3)
    #expect(both.last?.summary?.mean == 26 && both.last?.isOver == false)
}

@Test func whatIsKeptIsReadAgain() throws {
    let r = try reading("27", minutes: [(50, 25), (49, 26), (20, 27)])
    let kept = ProofingReading(past: r.main.points.map { ($0.at, $0.celsius) }, range: r.range)
    #expect(kept.main.points == r.main.points && kept.range == r.range) // its gap too
    #expect(kept.marked([mark("FOLD 1", 50, 30)], hours: 24 * 365, now: now).first?.summary?.mean == 25.5)
    #expect(ProofingReading(past: [], range: 25...29).lines(hours: 1).isEmpty)
}

@Test func oneJustBegunIsClearOfTheEdge() throws {
    let r = try reading("27", minutes: [(61, 26), (31, 27), (1, 27)])
    let lines = r.lines(hours: 3)
    let whole = now.addingTimeInterval(-61 * 60)...now.addingTimeInterval(-60)
    #expect(r.span(lines, []) == whole)
    // Begun after the newest reading, as they mostly are.
    let span = r.span(lines, r.marked([mark("COIL FOLD 3", 0, -60)], hours: 3))
    #expect(span.lowerBound == whole.lowerBound && span.contains(now))
    #expect(abs(span.upperBound.timeIntervalSince(now) - 183) < 1) // a twentieth of 61 minutes
}

@MainActor @Test func aShortGapIsNotToldAndALongOneIs() async throws {
    let link = FakeBox(try reading("27"))
    let box = ProofingBox(link: link)
    await box.refresh(now: now)
    #expect(box.isFound && box.reading?.main.celsius == 27)
    link.isAway = true
    await box.refresh(now: now.addingTimeInterval(10))
    #expect(box.isFound)
    await box.refresh(now: now.addingTimeInterval(20))
    #expect(!box.isFound && box.reading != nil) // its graph stays
    link.isAway = false
    await box.refresh(now: now.addingTimeInterval(25))
    #expect(box.isFound)
}

/// The screen as a picture, to look at without a phone:
///
///     PICTURES=/tmp/proofing app/ios/check.sh --filter drawTheScreen
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["PICTURES"] != nil)) func drawTheScreen() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    // Typed and in steps: in one expression the compiler gives up on them.
    let warming = (1...180).reversed().map { (ago: Int) -> (ago: Int, celsius: Double) in
        let start: Double = 6 * exp(-Double(180 - ago) / 25)
        return (ago, 27.1 - start + 0.4 * sin(Double(ago) / 17))
    }
    let cooling = (1...170).reversed().map { (ago: Int) -> (ago: Int, celsius: Double) in
        if ago > 60 { return (ago, 27 + 0.3 * sin(Double(ago) / 20)) }
        return (ago, 27 - Double(60 - ago) / 20)
    }
    func box(_ reading: ProofingReading?) async throws -> ProofingBox {
        let link = try FakeBox(reading ?? ProofingKitTests.reading("null"))
        link.isAway = reading == nil
        let box = ProofingBox(link: link)
        await box.refresh()
        return box
    }
    let boxes = try await [
        box(nil), box(reading("27.2", minutes: warming)),
        box(reading("24.1", minutes: cooling, other: "21.3", otherMinutes: warming.map { ($0.ago, $0.celsius - 6) })),
        box(reading("null", readAgo: 900, minutes: cooling.filter { !(100...130).contains($0.ago) && $0.ago > 15 })),
    ]
    let folds = [mark("FIRST STRETCH", 165, 135), mark("COIL FOLD 1", 135, 75), mark("COIL FOLD 2", 75, 15),
                 // The view goes by the clock: this one is still on.
                 ProofingMark(name: "COIL FOLD 3", from: now, to: Date.now.addingTimeInterval(3600)),
                 ProofingMark(name: "STARTER", from: now.addingTimeInterval(-110 * 60),
                              to: Date.now.addingTimeInterval(4 * 3600), isBeside: true)]
    let sheet = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<boxes.count, id: \.self) {
            ProofingView(box: boxes[$0], marks: $0 == 2 ? folds : []).frame(width: 375, height: 1100)
                .clipShape(RoundedRectangle(cornerRadius: 30))
        }
    }
    .padding(20)
    .background(Color(white: 0.25))
    let renderer = ImageRenderer(content: sheet.environment(\.colorScheme, .dark))
    renderer.scale = 2
    let image = try #require(renderer.cgImage)
    let png = try #require(NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:]))
    try png.write(to: folder.appending(path: "proofing.png"))

    // Scrolled as on a phone: the bar is there only once the number is away.
    for (name, down) in [("top", 0.0), ("scrolled", 520.0)] {
        let page = NSHostingView(rootView: ProofingScreen(box: boxes[2], marks: folds).environment(\.colorScheme, .dark))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 375, height: 680), styleMask: .borderless,
                              backing: .buffered, defer: false)
        window.contentView = page
        page.layoutSubtreeIfNeeded()
        try await Task.sleep(for: .milliseconds(300))
        func scroller(_ view: NSView) -> NSScrollView? {
            view as? NSScrollView ?? view.subviews.lazy.compactMap(scroller).first
        }
        let scroll = try #require(scroller(page))
        scroll.contentView.scroll(to: NSPoint(x: 0, y: down))
        scroll.reflectScrolledClipView(scroll.contentView)
        try await Task.sleep(for: .milliseconds(600))
        let bitmap = try #require(page.bitmapImageRepForCachingDisplay(in: page.bounds))
        page.cacheDisplay(in: page.bounds, to: bitmap)
        try #require(bitmap.representation(using: .png, properties: [:]))
            .write(to: folder.appending(path: "proofing-\(name).png"))
    }
}
