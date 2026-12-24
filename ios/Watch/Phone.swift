import SwiftUI
import WatchConnectivity
import Wrist

/// The phone, which has the timers and their alarms. What it told last is
/// kept, so the timers show at once and count on with the phone away.
@MainActor final class Phone: NSObject, ObservableObject {
    @Published private(set) var state = WristState()
    @Published private(set) var isAsking = false
    @Published var trouble: String?

    override init() {
        super.init()
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    /// True once the phone has done it.
    @discardableResult func ask(_ ask: WristAsk) async -> Bool {
        guard WCSession.default.activationState == .activated else {
            if ask != .look { trouble = "Can't reach the phone yet. Try again." }
            return false
        }
        isAsking = ask != .look // looking holds nothing up
        defer { isAsking = false }
        let mail: [String: Any]? = await withCheckedContinuation { done in
            WCSession.default.sendMessage(WristMail.pack(ask), replyHandler: { done.resume(returning: $0) },
                                          errorHandler: { _ in done.resume(returning: nil) })
        }
        guard let mail, let new = WristMail.open(WristState.self, mail) else {
            // It may have got there and only the answer been lost.
            if ask != .look { trouble = "No answer from the phone. Check there before trying again." }
            return false
        }
        state = new
        trouble = new.trouble
        return new.trouble == nil
    }

    private func hear(_ mail: [String: Any]) {
        if let new = WristMail.open(WristState.self, mail) { state = new }
    }
}

extension Phone: WCSessionDelegate {
    nonisolated func session(_ session: WCSession, activationDidCompleteWith state: WCSessionActivationState,
                             error: Error?) {
        let mail = session.receivedApplicationContext
        Task { @MainActor in
            hear(mail)
            await ask(.look)
        }
    }

    nonisolated func session(_ session: WCSession, didReceiveApplicationContext mail: [String: Any]) {
        Task { @MainActor in hear(mail) }
    }
}
