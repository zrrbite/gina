import AppIntents
import GinaKit
import Wrist

/// Timers by voice, and in Shortcuts, for hands in dough. They run in the app
/// without showing it, and ask the same desk the watch does.
struct StartTimerIntent: AppIntent {
    static let title: LocalizedStringResource = "Start a Timer"
    static let description = IntentDescription("Starts a timer in Gina, with an alarm at the end.")

    @Parameter(title: "Minutes", inclusiveRange: (1, 1440), requestValueDialog: "How many minutes?")
    var minutes: Int
    @Parameter(title: "Name")
    var name: String?

    @Dependency private var desk: WristDesk

    static var parameterSummary: some ParameterSummary { Summary("Start \(\.$minutes) minutes for \(\.$name)") }

    @MainActor func perform() async throws -> some IntentResult & ProvidesDialog {
        let after = await desk.answer(.start(title: name ?? "", minutes: minutes))
        if let trouble = after.trouble { return .result(dialog: "\(trouble)") }
        return .result(dialog: "\(WristTime.length(minutes)), started.")
    }
}

struct TimersLeftIntent: AppIntent {
    static let title: LocalizedStringResource = "Time Left"
    static let description = IntentDescription("Tells how much time is left on Gina's timers.")

    @Dependency private var desk: WristDesk

    @MainActor func perform() async throws -> some IntentResult & ProvidesDialog {
        .result(dialog: "\(desk.state.spoken(at: .now))")
    }
}

struct GinaShortcuts: AppShortcutsProvider {
    static var appShortcuts: [AppShortcut] {
        AppShortcut(intent: StartTimerIntent(),
                    phrases: ["Start a \(.applicationName) timer", "Start a timer in \(.applicationName)"],
                    shortTitle: "Start a Timer", systemImageName: "timer")
        AppShortcut(intent: TimersLeftIntent(),
                    phrases: ["How long is left in \(.applicationName)", "\(.applicationName) time left"],
                    shortTitle: "Time Left", systemImageName: "hourglass")
    }
}
