import SwiftUI
import WatchConnectivity
import WatchKit
import Wrist

/// The phone, which has the timers and their alarms. What it told last is
/// kept, so the timers show at once and count on with the phone away.
@MainActor final class Phone: NSObject, ObservableObject {
    @Published private(set) var state = WristState()
    @Published private(set) var isAsking = false
    @Published var trouble: String?
    /// What it last saw of the brew, and why there is nothing to see.
    @Published private(set) var brew: WristBrew?
    @Published private(set) var brewNote: String?
    private let awake = Awake()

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
        guard let new = await send(ask) else {
            // It may have got there and only the answer been lost.
            if ask != .look { trouble = "No answer from the phone. Check there before trying again." }
            return false
        }
        state = new
        trouble = new.trouble
        return new.trouble == nil
    }

    private func send(_ ask: WristAsk) async -> WristState? {
        let mail: [String: Any]? = await withCheckedContinuation { done in
            WCSession.default.sendMessage(WristMail.pack(ask), replyHandler: { done.resume(returning: $0) },
                                          errorHandler: { _ in done.resume(returning: nil) })
        }
        return mail.flatMap { WristMail.open(WristState.self, $0) }
    }

    /// Asks for the brew again and again, until the task is cancelled: often
    /// on its own page, where the app also stays in front with the wrist down.
    func followBrew(staysInFront: Bool) async {
        while !Task.isCancelled {
            await lookAtBrew()
            let isOn = brew?.isOn == true
            if staysInFront {
                if isOn { awake.hold() } else { awake.letGo() }
            }
            try? await Task.sleep(for: .seconds(staysInFront ? (isOn ? 0.5 : 2) : (isOn ? 2 : 10)))
        }
        if staysInFront { awake.letGo() }
    }

    func lookAtBrew() async {
        guard WCSession.default.activationState == .activated else { return }
        guard let new = await send(.brew) else {
            // A short gap keeps the last weight; an old one isn't now's.
            if brew?.isOld(at: .now) ?? true { (brew, brewNote) = (nil, "Can't reach the phone.") }
            return
        }
        if new.brew == nil, new.trouble != nil, brew?.isOld(at: .now) == false { return }
        if let buzz = new.brew?.buzz(since: brew) { WKInterfaceDevice.current().play(buzz.haptic) }
        (brew, brewNote) = (new.brew, new.trouble)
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

private extension WristBrew.Buzz {
    var haptic: WKHapticType {
        switch self {
        case .step: .directionUp
        case .windowOpens: .start
        case .onTarget: .success
        }
    }
}

/// Keeps the app in front, and able to buzz, with the wrist down: watchOS
/// allows it for 10 minutes at a time, more than a brew.
@MainActor private final class Awake {
    private var session: WKExtendedRuntimeSession?

    /// Once a brew: one that has run out isn't asked for again.
    func hold() {
        guard session == nil else { return }
        session = WKExtendedRuntimeSession()
        session?.start()
    }

    func letGo() {
        if session?.state == .running { session?.invalidate() }
        session = nil
    }
}
