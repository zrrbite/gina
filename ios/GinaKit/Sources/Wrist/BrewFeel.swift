import Foundation

/// Follows a brew reading by reading, and says what to feel. The readings
/// come about twice a second and are a little old, so between them the weight
/// is taken to go on as it went: at 6 g a second, half a second is 3 g.
///
/// It knows only the brew, not the scale it is weighed on, nor whether it is
/// the phone or the watch that is felt.
public struct BrewFeel: Sendable {
    /// The numbers to change once it has been felt on a wrist.
    enum Design {
        /// The ticks begin this far from the target, or at the last 30 % of a
        /// small one.
        static let coffeeNearG = 3.0
        static let waterNearG = 30.0
        /// Their slowest and quickest: the watch needs a pause between two.
        static let slowS = 1.0
        static let quickS = 0.3
        /// The water is told to stop this early: some is still in the air.
        static let stopEarlyG = 2.0
        /// The flow is taken over this long, longer than the noise.
        static let flowOverS = 1.5
        /// No pour is quicker: something was lifted, or put down.
        static let jumpGPerS = 40.0
    }

    private let lagS: Double
    private var last: WristBrew?
    private var heardAt = Date.distantPast
    private var past: [WristBrew] = []
    /// Told already, until there is clearly less again: a weight that sways
    /// about the target isn't there again and again.
    private var isEnough = false
    private var isOver = false
    /// The most there has been since then: far less is a carafe lifted, not a
    /// pour that stopped short.
    private var mostG = 0.0
    private var feltAt = Date.distantPast
    /// How close the last tick was, from 0 to 1 at the target.
    public private(set) var nearness = 0.0

    /// `lagS`: how old a weight is when it gets here, about. On the watch it
    /// has come from the display, which writes it four times a second, and by
    /// the phone. Not measured yet.
    public init(lagS: Double = 0.5) { self.lagS = lagS }

    /// A reading, or none any more; the one thing about it most worth feeling.
    public mutating func hear(_ new: WristBrew?, at now: Date) -> Buzz? {
        let silentS = now.timeIntervalSince(heardAt)
        guard let new else {
            // Long after, nobody is pouring by it.
            let wasUnderWay = last?.isUnderWay == true && silentS < 30
            self = BrewFeel(lagS: lagS)
            return wasUnderWay ? .lost : nil
        }
        // What happened while nobody looked is no news.
        let old = silentS > WristBrew.keptS ? nil : last
        remember(new, after: old, at: now)
        guard let old else {
            isEnough = new.isThere
            isOver = new.zone == .over
            mostG = new.grams
            return nil
        }
        let buzz = news(new, since: old)
        if buzz != nil { feltAt = now }
        return buzz
    }

    /// Between the readings: a tick when one is due, and the word to stop.
    public mutating func tick(at now: Date) -> Buzz? {
        let sinceS = now.timeIntervalSince(heardAt)
        guard let last, !isEnough, isFlowing, let goal = last.goalG, sinceS < Design.flowOverS else { return nil }
        let isCoffee = last.phase == .coffee
        let reach = min(goal * 0.3, isCoffee ? Design.coffeeNearG : Design.waterNearG)
        let left = goal - last.grams - flowGPerS * (sinceS + lagS)
        guard left <= reach else { return nil }
        if !isCoffee, left <= Design.stopEarlyG {
            isEnough = true
            feltAt = now
            return .enough
        }
        let near = 1 - max(left, 0) / reach
        guard now.timeIntervalSince(feltAt) >= Design.slowS - (Design.slowS - Design.quickS) * near else { return nil }
        nearness = near
        feltAt = now
        return .near
    }

    private var flowGPerS: Double {
        guard let first = past.first, let last = past.last else { return 0 }
        let over = last.readAt.timeIntervalSince(first.readAt)
        return over >= 0.3 ? (last.grams - first.grams) / over : 0
    }

    /// Slower is noise, or a hand on the way.
    private var isFlowing: Bool { ((last?.phase == .coffee ? 0.3 : 1)...Design.jumpGPerS).contains(flowGPerS) }

    private mutating func remember(_ new: WristBrew, after old: WristBrew?, at now: Date) {
        // The coffee's grams and the water's are not one weight.
        if old == nil || (old?.phase == .coffee) != (new.phase == .coffee) { past = [] }
        past = past.filter { new.readAt.timeIntervalSince($0.readAt) <= Design.flowOverS } + [new]
        last = new
        heardAt = now
    }

    private mutating func news(_ new: WristBrew, since old: WristBrew) -> Buzz? {
        // Another goal, to be reached anew; or a pour that stopped short of it.
        if new.goalG != old.goalG || (new.isWellShort && !isFlowing && new.grams > mostG - 5) {
            (isEnough, isOver) = (false, false)
        }
        mostG = isEnough ? max(mostG, new.grams) : new.grams

        if new.phase != old.phase {
            switch new.phase {
            case .coffee: return old.phase == .brewing ? .back : nil
            case .ready: return old.phase == .coffee ? .next : old.phase == .brewing ? .back : nil
            case .brewing: return .clockStarts
            case .done: return new.isAbandoned == true ? nil : .done
            }
        }
        // A thing put down weighs more for a moment: wait until it's still.
        let isJumping = abs(flowGPerS) > Design.jumpGPerS
        if new.isOn, new.zone == .over, !isOver, !isJumping {
            (isEnough, isOver) = (true, true)
            return .over
        }
        if new.isThere, !isEnough, !isJumping {
            isEnough = true
            return .enough
        }
        guard new.phase == .brewing else { return nil }
        if let step = new.step, let before = old.step, step > before { return .next }
        guard let window = new.pourWindow, new.pouredS == nil, new.zone == .under else { return nil }
        func passed(_ s: Double) -> Bool { old.elapsedS < s && new.elapsedS >= s }
        return passed(window.upperBound) ? .timeIsUp : passed(window.lowerBound) ? .windowOpens : nil
    }
}

private extension WristBrew {
    /// What there should be in the end, of what goes in now.
    var goalG: Double? {
        let goal = phase == .coffee ? doseMinG : targetG
        return phase == .done || goal <= 0 ? nil : goal
    }

    /// Too much coffee is still enough: a wet filter weighs too, and an extra
    /// gram or two may be meant. Twice as much is no coffee.
    var isThere: Bool {
        phase == .coffee ? doseMinG > 0 && (doseMinG...doseMaxG * 2).contains(grams) : isOn && zone != .under
    }

    var isWellShort: Bool { goalG.map { grams < $0 - (phase == .coffee ? 1 : 5) } ?? false }
}
