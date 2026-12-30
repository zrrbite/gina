import AppKit
import Foundation
import SwiftUI
import Testing

@testable import GinaViews

private let t0 = Date(timeIntervalSince1970: 1_798_200_000)
private func at(_ minutes: Double) -> Date { t0.addingTimeInterval(minutes * 60) }
private let page = URL(string: "http://box.local:8790")!

/// As the box's page answers; its clock is an hour off from the phone's.
private func answer(celsius: String, secondsAgo: Double) -> Data {
    let there = 5_000.0
    return Data("""
    {"now": \(there), "low": 25, "high": 29, "sensors": [
      {"id": "box", "name": "Box", "celsius": \(celsius), "readAt": \(there - secondsAgo), "minutes": []}]}
    """.utf8)
}

@Test func theBoxsAnswerIsTakenByItsAge() throws {
    let note = try #require(BoxNote(page: page).taken(from: answer(celsius: "26.84", secondsAgo: 120), now: at(10)))
    #expect(note.page == page && note.celsius == 26.84 && note.low == 25 && note.high == 29)
    #expect(note.readAt == at(8))
    #expect(note.degrees?.hasPrefix("26") == true && note.state == "in range")
    // No temperature, or something else: what was known stays.
    #expect(BoxNote(page: page).taken(from: answer(celsius: "null", secondsAgo: 0), now: at(10)) == nil)
    #expect(BoxNote(page: page).taken(from: Data("not it".utf8)) == nil)
}

@Test func theNoteIsReadAsItWasWritten() {
    let folder = FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)")
    #expect(BoxNote.read(from: folder) == BoxNote())
    let note = BoxNote(page: page, celsius: 24.2, readAt: at(0))
    #expect(note.write(to: folder) && BoxNote.read(from: folder) == note)
    #expect(!note.write(to: nil) && BoxNote.read(from: nil) == BoxNote())
}

@Test func onlyANoteThatSaysMoreIsWritten() {
    let note = BoxNote(page: page, celsius: 26.81, readAt: at(0))
    #expect(note.saysMore(than: BoxNote()))
    #expect(!BoxNote(page: page, celsius: 26.83, readAt: at(0.5)).saysMore(than: note)) // the same tenth, seconds later
    #expect(BoxNote(page: page, celsius: 26.83, readAt: at(1)).saysMore(than: note))
    #expect(BoxNote(page: page, celsius: 26.9, readAt: at(0.1)).saysMore(than: note))
    #expect(BoxNote(page: nil, celsius: 26.81, readAt: at(0)).saysMore(than: note))
}

@Test func anOldReadingIsNotTheNumber() {
    let note = BoxNote(page: page, celsius: 24.2, readAt: at(0))
    #expect(!note.isOld(at: at(30)) && note.isOld(at: at(31)))
    #expect(note.state == "too cold")
    #expect(note.line(at: at(5)).hasPrefix("Box 24") && note.line(at: at(5)).contains("at "))
    #expect(note.line(at: at(31)).hasPrefix("Box: none since"))
    #expect(BoxNote().isOld(at: at(0)) && BoxNote().line(at: at(0)) == "Box: open Gina")
    // Drawn now, and again when it gets old.
    #expect(note.moments(from: at(5)).count == 2 && note.isOld(at: note.moments(from: at(5))[1]))
    #expect(note.moments(from: at(40)) == [at(40)])
    #expect(BoxNote(celsius: 29.4, readAt: at(0)).state == "too warm")
}

/// The lock screen's widget as a picture, to look at without a phone:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheBoxNote
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheBoxNote() throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let notes: [(String, BoxNote, Double)] = [
        ("In range", BoxNote(celsius: 26.8, readAt: at(0)), 4),
        ("Too cold", BoxNote(celsius: 23.9, readAt: at(0)), 12),
        ("Too warm", BoxNote(celsius: 30.2, readAt: at(0)), 12),
        ("Old", BoxNote(celsius: 26.8, readAt: at(0)), 45),
        ("Never read", BoxNote(), 0),
    ]
    // An iPhone 13 mini's widget under the clock, and the line above it.
    let sheet = VStack(alignment: .leading, spacing: 16) {
        ForEach(notes, id: \.0) { name, note, minute in
            HStack(spacing: 16) {
                BoxNoteView(note: note, now: at(minute)).frame(width: 160, height: 72)
                    .background(Color(white: 0.2), in: RoundedRectangle(cornerRadius: 8))
                BoxNoteView(note: note, now: at(minute), isInline: true).font(.subheadline.weight(.semibold))
                    .frame(width: 230, alignment: .leading)
                Text(name).foregroundStyle(Color(white: 0.6))
            }
        }
    }
    .foregroundStyle(.white)
    let renderer = ImageRenderer(content: sheet.padding(20).background(Color(white: 0.1)).environment(\.colorScheme, .dark))
    renderer.scale = 2
    let image = try #require(renderer.cgImage)
    let png = try #require(NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:]))
    try png.write(to: folder.appending(path: "box-widget.png"))
}
