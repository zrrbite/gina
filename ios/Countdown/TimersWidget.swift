import GinaViews
import SwiftUI
import WidgetKit

/// Every running timer on the home screen. The lock screen folds two
/// countdowns into one card; here they are side by side. The app writes the
/// timers down for it whenever they change, and has it drawn anew.
struct TimersWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: TimerBoard.kind, provider: Timers()) { entry in
            Board(entry: entry).containerBackground(TimerBoardView.paper, for: .widget)
        }
        .configurationDisplayName("Timers")
        .description("Every timer that runs in Gina.")
        .supportedFamilies([.systemSmall, .systemMedium])
    }
}

private struct Moment: TimelineEntry {
    let date: Date
    let board: TimerBoard
}

private struct Board: View {
    let entry: Moment
    @Environment(\.widgetFamily) private var family

    var body: some View {
        TimerBoardView(board: entry.board, now: entry.date, isWide: family != .systemSmall)
    }
}

private struct Timers: TimelineProvider {
    /// In the list of widgets, before any timer was read.
    private var sample: TimerBoard {
        let now = Date.now
        return TimerBoard(lines: [
            .init(title: "COIL FOLD 1", startsAt: now.addingTimeInterval(-600), endsAt: now.addingTimeInterval(3000)),
            .init(title: "STARTER", startsAt: now.addingTimeInterval(-1800), endsAt: now.addingTimeInterval(9000)),
        ])
    }

    func placeholder(in context: Context) -> Moment { Moment(date: .now, board: sample) }

    func getSnapshot(in context: Context, completion: @escaping (Moment) -> Void) {
        let board = TimerBoard.read(from: TimerBoard.shared)
        completion(Moment(date: .now, board: context.isPreview && board.lines.isEmpty ? sample : board))
    }

    /// Now, and again as each timer ends, to say so. The app asks for a new
    /// one whenever the timers change.
    func getTimeline(in context: Context, completion: @escaping (Timeline<Moment>) -> Void) {
        let board = TimerBoard.read(from: TimerBoard.shared)
        completion(Timeline(entries: board.moments(from: .now).map { Moment(date: $0, board: board) }, policy: .never))
    }
}
