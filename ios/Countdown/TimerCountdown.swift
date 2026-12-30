import AlarmKit
import GinaViews
import SwiftUI
import WidgetKit

/// What the app shows outside itself.
@main struct Outside: WidgetBundle {
    var body: some Widget {
        TimerCountdown()
        TimersWidget()
        BoxWidget()
    }
}

/// A running timer on the lock screen, in the Dynamic Island and, small, in
/// the watch's Smart Stack. The alarm it belongs to puts it up and takes it
/// away.
struct TimerCountdown: Widget {
    var body: some WidgetConfiguration {
        ActivityConfiguration(for: AlarmAttributes<TimerNote>.self) { context in
            Card(title: context.title, mode: context.state.mode)
                .activityBackgroundTint(.black)
                .activitySystemActionForegroundColor(.white)
        } dynamicIsland: { context in
            DynamicIsland {
                DynamicIslandExpandedRegion(.bottom) {
                    Card(title: context.title, mode: context.state.mode)
                }
            } compactLeading: {
                Image(systemName: "timer").foregroundStyle(.orange)
            } compactTrailing: {
                Clock(mode: context.state.mode).frame(maxWidth: 64)
            } minimal: {
                Image(systemName: "timer").foregroundStyle(.orange)
            }
        }
        .supplementalActivityFamilies([.small])
    }
}

private extension ActivityViewContext where Attributes == AlarmAttributes<TimerNote> {
    var title: String { attributes.metadata?.title ?? "TIMER" }
}

private struct Card: View {
    let title: String
    let mode: AlarmPresentationState.Mode
    @Environment(\.activityFamily) private var family

    var body: some View {
        if case .countdown(let c) = mode {
            CountdownRow(title: CountdownWords.wait(title), starts: c.startDate, ends: c.fireDate, isSmall: family == .small)
        } else {
            HStack {
                // A step of the bake isn't done when it rings: it is time for it.
                Text(CountdownWords.due(title) ?? title).font(.headline).foregroundStyle(.white).lineLimit(1)
                Spacer()
                if CountdownWords.due(title) == nil { Clock(mode: mode) }
            }
            .padding()
        }
    }
}

private struct Clock: View {
    let mode: AlarmPresentationState.Mode

    var body: some View {
        switch mode {
        case .countdown(let c): CountdownClock(starts: c.startDate, ends: c.fireDate).foregroundStyle(.orange)
        case .paused: Text("paused").foregroundStyle(.orange) // the app has no pause
        case .alert: Text("done").foregroundStyle(.orange)
        @unknown default: EmptyView()
        }
    }
}
