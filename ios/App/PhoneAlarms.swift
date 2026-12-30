import ActivityKit
import AlarmKit
import GinaKit
import SwiftUI

/// The phone's own alarms (AlarmKit): they ring through silent mode and
/// Focus, with the app closed. While one counts down it shows on the lock
/// screen and the watch (ios/Countdown).
final class PhoneAlarms: Alarms {
    /// iOS takes anything off the lock screen after 8 hours. A longer timer,
    /// like a night in the fridge, is a plain alarm with no countdown, so
    /// that its ringing never hangs on one.
    private static let longestCountdownS = 8 * 3600.0

    func ring(_ id: UUID, title: String, at date: Date) async throws {
        let manager = AlarmManager.shared
        // Asks the first time, and remembers the answer.
        guard try await manager.requestAuthorization() == .authorized else { throw AlarmTrouble.notAllowed }

        let done = LocalizedStringResource(stringLiteral: StepWords.due(title))
        let stop = AlarmButton(text: "OK", textColor: .white, systemImageName: "checkmark")
        let alert = AlarmPresentation.Alert(title: done, stopButton: stop)
        let left = date.timeIntervalSinceNow // after the question, which can take a while
        let counts = left > 0 && left < Self.longestCountdownS

        let look = AlarmAttributes(
            presentation: AlarmPresentation(
                alert: alert, countdown: counts ? .init(title: LocalizedStringResource(stringLiteral: StepWords.wait(title))) : nil),
            metadata: TimerNote(title: title), tintColor: .orange)
        do {
            _ = try await manager.schedule(
                id: id,
                configuration: counts
                    ? .timer(duration: left, attributes: look) : .alarm(schedule: .fixed(date), attributes: look))
        } catch AlarmManager.AlarmError.maximumLimitReached {
            throw AlarmTrouble.tooMany
        }
    }

    /// An install over the app takes the countdowns off the lock screen and
    /// leaves their alarms: iOS ends the cards of the app it replaced. Such
    /// an alarm is set again for the time it has left, which puts its card
    /// back. `lost` is told a timer whose alarm could not be set again.
    func restoreCards(of timers: [KitchenTimer], lost: (KitchenTimer) -> Void) async {
        // Looked for twice: a card that is only late to be listed is no lost one.
        let first = cardless()
        guard !first.isEmpty else { return }
        try? await Task.sleep(for: .seconds(2))
        let missing = first.intersection(cardless())
        for timer in timers where missing.contains(timer.id) {
            // Soon over, it rings without one; and it is not to be missed for a card.
            guard timer.endsAt.timeIntervalSinceNow > 120 else { continue }
            cancel(timer.id)
            do {
                try await ring(timer.id, title: timer.title, at: timer.endsAt)
            } catch {
                try? await Task.sleep(for: .seconds(1))
                do { try await ring(timer.id, title: timer.title, at: timer.endsAt) } catch { lost(timer) }
            }
        }
    }

    /// The alarms that count down with no card on the lock screen.
    private func cardless() -> Set<UUID> {
        guard let alarms = try? AlarmManager.shared.alarms else { return [] }
        let shown = Set(Activity<AlarmAttributes<TimerNote>>.activities.map(\.content.state.alarmID))
        return Set(alarms.filter { $0.state == .countdown }.map(\.id)).subtracting(shown)
    }

    func cancel(_ id: UUID) {
        // One that has rung and been stopped is gone already: nothing to do.
        try? AlarmManager.shared.cancel(id: id)
    }
}
