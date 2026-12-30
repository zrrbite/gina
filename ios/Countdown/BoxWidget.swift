import GinaViews
import SwiftUI
import WidgetKit

/// The proofing box's temperature under the lock screen's clock, or in the
/// line above it. It asks the box by itself when iOS lets it draw anew,
/// every 15 minutes to an hour, and says when the reading is from.
struct BoxWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: BoxNote.kind, provider: Box()) { entry in
            Reading(entry: entry).containerBackground(.clear, for: .widget)
        }
        .configurationDisplayName("Proofing box")
        .description("The box's temperature, and when it was read.")
        .supportedFamilies([.accessoryRectangular, .accessoryInline])
    }
}

private struct BoxMoment: TimelineEntry {
    let date: Date
    let note: BoxNote
}

private struct Reading: View {
    let entry: BoxMoment
    @Environment(\.widgetFamily) private var family

    var body: some View {
        BoxNoteView(note: entry.note, now: entry.date, isInline: family == .accessoryInline)
    }
}

private struct Box: TimelineProvider {
    /// In the list of widgets, before any reading.
    private var sample: BoxNote { BoxNote(celsius: 26.8, readAt: .now) }

    func placeholder(in context: Context) -> BoxMoment { BoxMoment(date: .now, note: sample) }

    func getSnapshot(in context: Context, completion: @escaping (BoxMoment) -> Void) {
        let note = BoxNote.read(from: TimerBoard.shared)
        completion(BoxMoment(date: .now, note: context.isPreview && note.readAt == nil ? sample : note))
    }

    /// The box is asked; out of reach, what was last known stands, with its
    /// time, until it is old.
    func getTimeline(in context: Context, completion: @escaping (Timeline<BoxMoment>) -> Void) {
        Task {
            var note = BoxNote.read(from: TimerBoard.shared)
            if let fresh = await note.asked() {
                note = fresh
                note.write(to: TimerBoard.shared)
            }
            let now = Date.now
            completion(Timeline(entries: note.moments(from: now).map { BoxMoment(date: $0, note: note) },
                                policy: .after(now.addingTimeInterval(BoxNote.againS))))
        }
    }
}
