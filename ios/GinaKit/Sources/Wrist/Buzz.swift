import Foundation

/// Everything that is felt on the wrist. What each one feels like is the
/// watch's to say; no two that can come in the same moment are alike.
public enum Buzz: CaseIterable, Equatable, Sendable {
    // The brew, with the eyes on the kettle.
    case near // the target is close: a tick, quicker and quicker
    case enough // the coffee is in, or the water: stop
    case over
    case next // pour now, or the recipe's next step
    case clockStarts
    case back // that was no pour: the clock is off again
    case windowOpens // the water should soon be in
    case timeIsUp // and it isn't
    case done
    case lost // no weight any more: don't wait for a buzz

    // The timers, while the app is open.
    case soon // each of the last three seconds
    case rang

    // What was asked for.
    case started, stopped, changed, failed
}

extension WristAsk {
    /// Felt once the phone has done it; nil: nothing was asked to be done.
    public var buzz: Buzz? {
        switch self {
        case .look, .brew: nil
        case .start, .step, .ringToo: .started
        case .remove: .stopped
        case .rings, .mute: .changed
        }
    }
}

extension WristState {
    private var ends: [Date] { timers.map(\.endsAt) + kitchen.map(\.endsAt) }

    /// What the timers have to say of the time from one look to the next.
    public func buzz(after then: Date, through now: Date) -> Buzz? {
        func passed(_ secondsBefore: Double) -> Bool {
            ends.contains { end in
                let at = end.addingTimeInterval(-secondsBefore)
                return at > then && at <= now
            }
        }
        if passed(0) { return .rang }
        return passed(1) || passed(2) || passed(3) ? .soon : nil
    }

    /// A timer is about to end, so it is time to look often.
    public func isNearAnEnd(at now: Date) -> Bool {
        ends.contains { (0...5).contains($0.timeIntervalSince(now)) }
    }
}
