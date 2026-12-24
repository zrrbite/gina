import AlarmKit
import GinaKit
import SwiftUI

/// The phone's own alarms (AlarmKit): they ring through silent mode and
/// Focus, with the app closed.
///
/// An alarm at a time, not AlarmKit's timer: its countdown on the lock
/// screen needs a widget extension, and without one the system may drop it.
final class PhoneAlarms: Alarms {
    private struct Nothing: AlarmMetadata {}

    func ring(_ id: UUID, title: String, at date: Date) async throws {
        let manager = AlarmManager.shared
        // Asks the first time, and remembers the answer.
        guard try await manager.requestAuthorization() == .authorized else { throw AlarmTrouble.notAllowed }

        let done = LocalizedStringResource(stringLiteral: "\(title) is done")
        let stop = AlarmButton(text: "OK", textColor: .white, systemImageName: "checkmark")
        let look = AlarmAttributes<Nothing>(
            presentation: AlarmPresentation(alert: .init(title: done, stopButton: stop)), tintColor: .orange)
        do {
            _ = try await manager.schedule(id: id, configuration: .alarm(schedule: .fixed(date), attributes: look))
        } catch AlarmManager.AlarmError.maximumLimitReached {
            throw AlarmTrouble.tooMany
        }
    }

    func cancel(_ id: UUID) {
        // One that has rung and been stopped is gone already: nothing to do.
        try? AlarmManager.shared.cancel(id: id)
    }
}
