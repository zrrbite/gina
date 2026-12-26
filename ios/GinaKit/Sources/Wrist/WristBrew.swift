import Foundation

/// The brew as the phone has it: its own, or the kitchen display's. Only
/// looked at from the watch.
public struct WristBrew: Codable, Equatable, Sendable {
    public enum Phase: String, Codable, Sendable { case coffee, ready, brewing, done }
    public enum Zone: String, Codable, Sendable { case under, on, over }

    public var phase: Phase
    public var zone: Zone
    /// Of coffee while that goes in, then of water.
    public var grams: Double
    public var targetG: Double
    public var doseMinG: Double
    public var doseMaxG: Double
    public var elapsedS: Double
    /// When the phone read it: the clock goes on from there.
    public var readAt: Date
    public var pouredS: Double?
    public var pourWindow: ClosedRange<Double>?
    /// The recipe's step at hand; nil for a free brew.
    public var step: Int?
    public var now: String?
    /// What comes after.
    public var then: String?
    public var steps: Int?
    /// The recipe; nil for a free brew.
    public var profile: String?
    public var doseG: Double?
    public var battery: Int?
    /// Done because nobody came back to it; nil from a phone that doesn't say.
    public var isAbandoned: Bool?

    public init(phase: Phase, zone: Zone, grams: Double, targetG: Double, doseMinG: Double, doseMaxG: Double,
                elapsedS: Double, readAt: Date, pouredS: Double? = nil, pourWindow: ClosedRange<Double>? = nil,
                step: Int? = nil, now: String? = nil, then: String? = nil, steps: Int? = nil, profile: String? = nil,
                doseG: Double? = nil, battery: Int? = nil, isAbandoned: Bool? = nil) {
        self.phase = phase
        self.zone = zone
        self.grams = grams
        self.targetG = targetG
        self.doseMinG = doseMinG
        self.doseMaxG = doseMaxG
        self.elapsedS = elapsedS
        self.readAt = readAt
        self.pouredS = pouredS
        self.pourWindow = pourWindow
        self.step = step
        self.now = now
        self.then = then
        self.steps = steps
        self.profile = profile
        self.doseG = doseG
        self.battery = battery
        self.isAbandoned = isAbandoned
    }
}

extension WristBrew {
    /// After this long without news, a weight isn't taken for now's.
    public static let keptS = 5.0

    public func isOld(at now: Date) -> Bool { now.timeIntervalSince(readAt) > Self.keptS }

    /// The water is going in, or about to.
    public var isOn: Bool { phase == .ready || phase == .brewing }

    /// Something is being weighed out: worth following closely.
    public var isUnderWay: Bool { isOn || (phase == .coffee && grams >= 1) }

    /// Counts on between readings, and stops with them.
    public func elapsed(at now: Date) -> Double {
        guard phase == .brewing else { return elapsedS }
        return elapsedS + min(max(now.timeIntervalSince(readAt), 0), Self.keptS)
    }

    public var leftG: Int { Int(max(targetG - grams, 0).rounded()) }
    public var pouredPart: Double { targetG > 0 ? min(max(grams / targetG, 0), 1) : 0 }

    public func chase(at now: Date) -> Chase? {
        guard phase != .coffee, let pourWindow else { return nil }
        return Chase(window: pourWindow, elapsedS: elapsed(at: now), pouredS: pouredS, isDone: phase == .done)
    }
}
