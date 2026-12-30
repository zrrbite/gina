import AppKit
import Foundation
import GinaKit
import SwiftUI
import Testing

@testable import GinaViews

private let t0 = Date(timeIntervalSince1970: 1_798_200_000)
private func at(_ minutes: Double) -> Date { t0.addingTimeInterval(minutes * 60) }
private func line(_ title: String, _ from: Double, _ to: Double) -> TimerBoard.Line {
    .init(title: title, startsAt: at(from), endsAt: at(to))
}

@Test func theBoardIsReadAsItWasWritten() {
    let folder = FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)")
    #expect(TimerBoard.read(from: folder) == TimerBoard())
    let board = TimerBoard(lines: [line("STARTER", 0, 180), line("COIL FOLD 1", 10, 70)])
    #expect(board.lines.map(\.title) == ["COIL FOLD 1", "STARTER"]) // soonest first
    #expect(board.write(to: folder))
    #expect(TimerBoard.read(from: folder) == board)
    // The same again changes nothing: the widget isn't drawn anew.
    #expect(!board.write(to: folder))
    #expect(TimerBoard().write(to: folder))
    #expect(TimerBoard.read(from: folder).lines.isEmpty)
}

@Test func withoutASharedFolderTheBoardIsEmpty() {
    #expect(!TimerBoard(lines: [line("RICE", 0, 12)]).write(to: nil))
    #expect(TimerBoard.read(from: nil) == TimerBoard())
}

@Test func theBoardIsDrawnNowAndAsEachTimerEnds() {
    let board = TimerBoard(lines: [line("STARTER", 0, 180), line("COIL FOLD 1", 10, 70), line("RICE", 0, 12)])
    #expect(board.moments(from: at(20)) == [at(20), at(70), at(180)])
    #expect(TimerBoard().moments(from: at(20)) == [at(20)])
}

@Test func moreTimersThanRoomAreCounted() {
    let four = TimerBoard(lines: (1...4).map { line("T\($0)", 0, Double($0) * 10) })
    #expect(four.shown.lines.map(\.title) == ["T1", "T2"] && four.shown.more == 2)
    let three = TimerBoard(lines: Array(four.lines.prefix(3)))
    #expect(three.shown.lines.count == 3 && three.shown.more == 0)
}

@MainActor @Test func theBoardTakesTheBooksTimers() async {
    let book = TimerBook(folder: FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)"),
                         alarms: NoAlarms())
    #expect(await book.start(title: "rice", minutes: 12, now: t0))
    await book.start(.starter, from: at(-30), now: t0)
    let board = TimerBoard(book.timers)
    #expect(board.lines.map(\.title) == ["RICE", "STARTER"])
    #expect(board.lines[0].endsAt == at(12) && board.lines[1].startsAt == at(-30))
}

@MainActor private final class NoAlarms: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}

/// The widget as a picture, in an iPhone 13 mini's sizes, to look at without a phone:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheBoard
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheBoard() throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let two = [line("COIL FOLD 1", 0, 60), line("STARTER", -20, 160)]
    let boards: [(String, TimerBoard, Double)] = [
        ("Two timers", TimerBoard(lines: two), 5),
        ("Three", TimerBoard(lines: two + [line("RICE", 0, 12)]), 5),
        ("Five", TimerBoard(lines: two + [line("RICE", 0, 12), line("EGGS", 0, 7), line("PIZZA RISE", 0, 120)]), 5),
        ("The fold is due", TimerBoard(lines: two), 61),
        ("None", TimerBoard(), 5),
    ]
    func widget(_ board: TimerBoard, _ minute: Double, wide: Bool) -> some View {
        TimerBoardView(board: board, now: at(minute), isWide: wide)
            .padding(16)
            .frame(width: wide ? 329 : 155, height: 155)
            .background(TimerBoardView.paper, in: RoundedRectangle(cornerRadius: 22))
    }
    let sheet = VStack(alignment: .leading, spacing: 16) {
        ForEach(boards, id: \.0) { name, board, minute in
            HStack(spacing: 16) {
                widget(board, minute, wide: false)
                widget(board, minute, wide: true)
                Text(name).foregroundStyle(.white)
            }
        }
    }
    let renderer = ImageRenderer(content: sheet.padding(20).background(Color(white: 0.25)).environment(\.colorScheme, .dark))
    renderer.scale = 2
    let image = try #require(renderer.cgImage)
    let png = try #require(NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:]))
    try png.write(to: folder.appending(path: "widget.png"))
}
