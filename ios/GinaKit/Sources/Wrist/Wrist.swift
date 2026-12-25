import Foundation

/// What the phone and the watch tell each other. The timers and their alarms
/// are the phone's; the watch shows them and asks. Built into both.
public struct WristTimer: Codable, Equatable, Identifiable, Sendable {
    public let id: UUID
    public let title: String
    public let startedAt: Date
    public let endsAt: Date
    /// Whether the kitchen's speakers ring for it too; nil: that can't be
    /// changed now.
    public var rings: Bool?

    public init(id: UUID, title: String, startedAt: Date, endsAt: Date, rings: Bool? = nil) {
        self.id = id
        self.title = title
        self.startedAt = startedAt
        self.endsAt = endsAt
        self.rings = rings
    }

    public func isDone(at now: Date) -> Bool { endsAt <= now }
}

/// One that runs on the kitchen display alone.
public struct WristKitchenTimer: Codable, Hashable, Identifiable, Sendable {
    public let title: String
    public let startedAt: Date
    public let endsAt: Date
    public let isMuted: Bool
    public var id: String { "\(Int(endsAt.timeIntervalSince1970)) \(title)" }

    public init(title: String, startedAt: Date, endsAt: Date, isMuted: Bool) {
        self.title = title
        self.startedAt = startedAt
        self.endsAt = endsAt
        self.isMuted = isMuted
    }

    public func isDone(at now: Date) -> Bool { endsAt <= now }
}

/// SOURDOUGH: its steps, and the folds of the bake under way.
public struct WristBake: Codable, Equatable, Sendable {
    public struct Step: Codable, Hashable, Identifiable, Sendable {
        public let id: Int
        public let name: String
        public let minutes: Int // 0: it ends the bake

        public init(id: Int, name: String, minutes: Int) {
            self.id = id
            self.name = name
            self.minutes = minutes
        }
    }

    public let steps: [Step]
    public let folds: Int
    public let isUnderWay: Bool

    public init(steps: [Step] = [], folds: Int = 0, isUnderWay: Bool = false) {
        self.steps = steps
        self.folds = folds
        self.isUnderWay = isUnderWay
    }

    /// Whether a timer is one of its steps: "COIL FOLD 2" is a coil fold.
    public func has(_ timer: WristTimer) -> Bool { steps.contains { timer.title.hasPrefix($0.name) } }
}

public struct WristRecent: Codable, Hashable, Identifiable, Sendable {
    public let title: String
    public let minutes: Int
    public var id: Self { self }

    public init(title: String, minutes: Int) {
        self.title = title
        self.minutes = minutes
    }
}

public struct WristState: Codable, Equatable, Sendable {
    public var timers: [WristTimer] // soonest first
    public var recents: [WristRecent] // newest first
    public var kitchen: [WristKitchenTimer]
    public var bake: WristBake
    /// Why the last thing asked for wasn't done; nil when all is well.
    public var trouble: String?
    /// Only in the answer to `brew`.
    public var brew: WristBrew?

    public init(timers: [WristTimer] = [], recents: [WristRecent] = [], kitchen: [WristKitchenTimer] = [],
                bake: WristBake = WristBake(), trouble: String? = nil) {
        self.timers = timers
        self.recents = recents
        self.kitchen = kitchen
        self.bake = bake
        self.trouble = trouble
    }
}

extension WristState {
    /// "PIZZA has 12 minutes left. RICE is done."
    public func spoken(at now: Date) -> String {
        if timers.isEmpty { return "No timers are running." }
        return timers.map { timer in
            if timer.isDone(at: now) { return "\(timer.title) is done." }
            let minutes = Int((timer.endsAt.timeIntervalSince(now) / 60).rounded(.up))
            let left = minutes == 1 ? "a minute" : minutes < 60 ? "\(minutes) minutes" : WristTime.length(minutes)
            return "\(timer.title) has \(left) left."
        }.joined(separator: " ")
    }
}

public enum WristAsk: Codable, Equatable, Sendable {
    case look
    case start(title: String, minutes: Int)
    case remove(UUID)
    /// The kitchen's speakers for one of the phone's timers.
    case rings(UUID, Bool)
    /// A timer of the kitchen's: silent there or not, and rung by the phone too.
    case mute(WristKitchenTimer, Bool)
    case ringToo(WristKitchenTimer)
    /// A step of the bake.
    case step(Int)
    case brew
}

/// Both travel as one value in WatchConnectivity's dictionaries.
public enum WristMail {
    public static let key = "gina"

    public static func pack<T: Encodable>(_ value: T) -> [String: Any] {
        (try? JSONEncoder().encode(value)).map { [key: $0] } ?? [:]
    }

    public static func open<T: Decodable>(_ type: T.Type, _ mail: [String: Any]) -> T? {
        (mail[key] as? Data).flatMap { try? JSONDecoder().decode(type, from: $0) }
    }
}

public enum WristTime {
    /// The crown's stops: each minute up to 10, 5 up to an hour, 15 up to 4 h.
    public static let choices = Array(1...10) + stride(from: 15, through: 60, by: 5) + stride(from: 75, through: 240, by: 15)

    public static func clamp(_ i: Int) -> Int { min(max(i, 0), choices.count - 1) }

    /// The stop nearest to a length.
    public static func stop(_ minutes: Int) -> Int {
        choices.indices.min { abs(choices[$0] - minutes) < abs(choices[$1] - minutes) } ?? 0
    }

    /// What is left as the console writes it: 1:05:00, 12:30, 0:09.
    public static func left(_ seconds: Double) -> String {
        let s = max(0, Int(seconds.rounded(.up)))
        return s >= 3600 ? String(format: "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60)
            : String(format: "%d:%02d", s / 60, s % 60)
    }

    public static func length(_ minutes: Int) -> String {
        let (h, m) = (minutes / 60, minutes % 60)
        return h == 0 ? "\(m) min" : m == 0 ? "\(h) h" : "\(h) h \(m) min"
    }
}
