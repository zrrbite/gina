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
    private var feel = BrewFeel()
    /// Until then something is being felt, which another haptic would cut short.
    private var busyUntil = Date.distantPast

    override init() {
        super.init()
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    /// True once the phone has done it.
    @discardableResult func ask(_ ask: WristAsk) async -> Bool {
        guard WCSession.default.activationState == .activated else {
            if ask != .look { fail("Can't reach the phone yet. Try again.") }
            return false
        }
        isAsking = ask != .look // looking holds nothing up
        defer { isAsking = false }
        guard let new = await send(ask) else {
            // It may have got there and only the answer been lost.
            if ask != .look { fail("No answer from the phone. Check the phone before trying again.") }
            return false
        }
        state = new
        trouble = new.trouble
        if let buzz = ask.buzz { play(new.trouble == nil ? buzz : .failed) }
        return new.trouble == nil
    }

    private func fail(_ why: String) {
        trouble = why
        play(.failed)
    }

    private func play(_ buzz: Buzz) {
        let haptics = buzz.haptics
        busyUntil = .now.addingTimeInterval(0.5 * Double(haptics.count) + 0.5)
        WKInterfaceDevice.current().play(haptics[0])
        guard haptics.count > 1 else { return }
        Task {
            for haptic in haptics.dropFirst() {
                try? await Task.sleep(for: .seconds(0.5)) // or the first is cut short
                WKInterfaceDevice.current().play(haptic)
            }
        }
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
        let ticking = staysInFront ? Task { await tickAlong() } : nil
        defer { ticking?.cancel() }
        while !Task.isCancelled {
            await lookAtBrew()
            let isUnderWay = brew?.isUnderWay == true
            if staysInFront {
                if isUnderWay { awake.hold() } else { awake.letGo() }
            }
            try? await Task.sleep(for: .seconds(staysInFront ? (isUnderWay ? 0.25 : 1) : (isUnderWay ? 2 : 10)))
        }
        if staysInFront { awake.letGo() }
    }

    /// The ticks near the target come between the readings.
    private func tickAlong() async {
        while !Task.isCancelled {
            if let buzz = feel.tick(at: .now) { play(buzz) }
            try? await Task.sleep(for: .seconds(brew?.isUnderWay == true ? 0.05 : 0.5))
        }
    }

    /// The timers' last seconds, until the task is cancelled. The phone's
    /// alarm is what rings; this is for the wrist, while the app is open.
    func feelTimers() async {
        var then = Date.now
        while !Task.isCancelled {
            try? await Task.sleep(for: .seconds(state.isNearAnEnd(at: .now) ? 0.1 : 1))
            let now = Date.now
            // An end that passed while the app was asleep is no news.
            let buzz = state.buzz(after: max(then, now.addingTimeInterval(-2)), through: now)
            then = now
            // While something is weighed out, a tick is about the weight.
            guard let buzz, buzz != .soon || brew?.isUnderWay != true else { continue }
            // The end of a timer can wait a second; the word to stop can't.
            if buzz == .rang { try? await Task.sleep(for: .seconds(max(busyUntil.timeIntervalSinceNow, 0))) }
            play(buzz)
        }
    }

    func lookAtBrew() async {
        guard WCSession.default.activationState == .activated else { return }
        guard let new = await send(.brew) else {
            // A short gap keeps the last weight; an old one isn't now's.
            if brew?.isOld(at: .now) ?? true { show(nil, "Can't reach the phone.") }
            return
        }
        if new.brew == nil, new.trouble != nil, brew?.isOld(at: .now) == false { return }
        show(new.brew, new.trouble)
    }

    private func show(_ new: WristBrew?, _ note: String?) {
        if let buzz = feel.hear(new, at: .now) { play(buzz) }
        (brew, brewNote) = (new, note)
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

private extension Buzz {
    /// One or more of the watch's own, in a row: it has no others.
    var haptics: [WKHapticType] {
        switch self {
        case .near, .soon, .changed: [.click]
        case .enough: [.success]
        case .over: [.failure, .failure]
        case .failed: [.failure]
        case .next: [.directionUp]
        case .back: [.directionDown]
        case .lost: [.directionDown, .directionDown]
        case .clockStarts, .started: [.start]
        case .done, .stopped: [.stop]
        case .windowOpens, .rang: [.notification]
        case .timeIsUp: [.retry]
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
