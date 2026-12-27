import GinaKit
import UserNotifications

/// The plans' reminders, as notifications: a nudge, not an alarm. They show
/// with the app open too, and on the watch.
final class PhoneReminders: Reminders {
    private struct NotAllowed: Error {}
    private let shower = Shower()

    init() { UNUserNotificationCenter.current().delegate = shower }

    func set(_ reminders: [Reminder]) async throws {
        let center = UNUserNotificationCenter.current()
        // The app sends no others.
        center.removeAllPendingNotificationRequests()
        guard !reminders.isEmpty else { return }
        // Asks the first time, and remembers the answer.
        guard try await center.requestAuthorization(options: [.alert, .sound]) else { throw NotAllowed() }
        for reminder in reminders {
            let left = reminder.at.timeIntervalSinceNow
            guard left > 0 else { continue }
            let content = UNMutableNotificationContent()
            content.title = reminder.title
            content.body = reminder.text
            content.sound = .default
            let trigger = UNTimeIntervalNotificationTrigger(timeInterval: left, repeats: false)
            try await center.add(UNNotificationRequest(identifier: reminder.id, content: content, trigger: trigger))
        }
    }
}

/// Without it iOS keeps them from the screen while the app is open.
private final class Shower: NSObject, UNUserNotificationCenterDelegate {
    func userNotificationCenter(_ center: UNUserNotificationCenter,
                                willPresent notification: UNNotification) async -> UNNotificationPresentationOptions {
        [.banner, .sound]
    }
}
