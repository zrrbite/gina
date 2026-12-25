import Combine
import GinaKit
import WatchConnectivity
import Wrist

/// The watch's way in. A message from it wakes the app in the background, so
/// this is set up as the app starts, not when its screen does.
@MainActor final class WristLink: NSObject {
    private let desk: WristDesk
    private let display: KitchenDisplay
    private var changes: AnyCancellable?
    private var sent: WristState?

    init(desk: WristDesk, book: TimerBook, display: KitchenDisplay) {
        self.desk = desk
        self.display = display
        super.init()
        guard WCSession.isSupported() else { return }
        WCSession.default.delegate = self
        WCSession.default.activate()
        // Published before the value is set: read on the next turn.
        changes = book.objectWillChange.merge(with: display.objectWillChange).receive(on: DispatchQueue.main).sink { [weak self] in self?.tell() }
    }

    /// The watch gets the latest, even if its app is closed now.
    private func tell() {
        let session = WCSession.default
        guard session.activationState == .activated, session.isWatchAppInstalled else { return }
        let state = desk.state
        guard state != sent, (try? session.updateApplicationContext(WristMail.pack(state))) != nil else { return }
        sent = state
    }
}

extension WristLink: WCSessionDelegate {
    nonisolated func session(_ session: WCSession, activationDidCompleteWith state: WCSessionActivationState,
                             error: Error?) {
        Task { @MainActor in tell() }
    }

    nonisolated func sessionWatchStateDidChange(_ session: WCSession) {
        Task { @MainActor in
            sent = nil // it may be a watch that has heard nothing yet
            tell()
        }
    }

    nonisolated func session(_ session: WCSession, didReceiveMessage mail: [String: Any],
                             replyHandler reply: @escaping ([String: Any]) -> Void) {
        let ask = WristMail.open(WristAsk.self, mail) ?? .look
        Task { @MainActor in
            await reply(WristMail.pack(desk.answer(ask)))
            // What runs in the kitchen follows when it is known: nobody waits for it.
            if ask == .look { await display.refresh() }
        }
    }

    nonisolated func sessionDidBecomeInactive(_ session: WCSession) {}
    nonisolated func sessionDidDeactivate(_ session: WCSession) { session.activate() } // on to another watch
}
