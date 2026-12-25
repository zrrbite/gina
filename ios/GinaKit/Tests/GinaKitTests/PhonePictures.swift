import AppKit
import GinaKit
import SwiftUI
import Testing

@testable import GinaViews

/// SOURDOUGH through a bake as a picture, to look at without a phone:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheBake
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheBake() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Date(timeIntervalSince1970: 1_798_200_000)
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    /// A bake with these steps started, each at its minute.
    func book(_ steps: [(Int, Double)]) async -> TimerBook {
        let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
        for (step, minute) in steps { await book.startStep(Bake.steps[step], now: at(minute)) }
        return book
    }
    func skipped() async -> TimerBook {
        let fresh = await book([])
        fresh.skipStep(now: at(0))
        return fresh
    }
    let folds: [(Int, Double)] = [(0, 0), (1, 20), (2, 50), (2, 110)]
    let shots = [
        Shot(name: "Ready", page: SourdoughPage(book: await book([]), now: at(0))),
        Shot(name: "The preferment skipped", page: SourdoughPage(book: await skipped(), now: at(1))),
        Shot(name: "A step runs", page: SourdoughPage(book: await book([(0, 0), (1, 20)]), now: at(31.6))),
        Shot(name: "A fold runs", page: SourdoughPage(book: await book(folds), now: at(126))),
        Shot(name: "Fold again, or the fridge", page: SourdoughPage(book: await book(folds), now: at(171))),
        Shot(name: "Out of turn", page: SourdoughPage(book: await book([(0, 0)]), now: at(7.6), asked: 2)),
        Shot(name: "Out of turn, nothing running", page: SourdoughPage(book: await book([]), now: at(0), asked: 1)),
        Shot(name: "Over", page: SourdoughPage(book: await book([(1, 20), (2, 50), (2, 110), (3, 171)]), now: at(171))),
    ]
    // The width of an iPhone 13 mini.
    let sheet = Grid(horizontalSpacing: 20, verticalSpacing: 20) {
        GridRow { ForEach(0..<4) { shots[$0] } }
        GridRow { ForEach(4..<8) { shots[$0] } }
    }
    .padding(20)
    .background(Color(white: 0.25))
    let renderer = ImageRenderer(content: sheet.environment(\.colorScheme, .dark))
    renderer.scale = 2
    let image = try #require(renderer.cgImage)
    let png = try #require(NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:]))
    try png.write(to: folder.appending(path: "sourdough.png"))
}

private struct Shot: View {
    let name: String
    let page: SourdoughPage

    var body: some View {
        VStack(spacing: 8) {
            page.frame(width: 375, height: 700, alignment: .top)
                .background(Look.paper, in: RoundedRectangle(cornerRadius: 30))
            Text(name).foregroundStyle(.white)
        }
    }
}

@MainActor private final class Quiet: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}
