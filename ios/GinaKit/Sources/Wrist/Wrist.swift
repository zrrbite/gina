import Foundation

/// What the phone and the watch tell each other. The timers and their alarms
/// are the phone's; the watch shows them and asks. Built into both.
public struct WristTimer: Codable, Equatable, Identifiable, Sendable {
    public let id: UUID
    public let title: String
    public let startedAt: Date
    public let endsAt: Date

    public init(id: UUID, title: String, startedAt: Date, endsAt: Date) {
        self.id = id
        self.title = title
        self.startedAt = startedAt
        self.endsAt = endsAt
    }

    public func isDone(at now: Date) -> Bool { endsAt <= now }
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
    /// Why the last thing asked for wasn't done; nil when all is well.
    public var trouble: String?
    /// Only in the answer to `brew`.
    public var brew: WristBrew?

    public init(timers: [WristTimer] = [], recents: [WristRecent] = [], trouble: String? = nil) {
        self.timers = timers
        self.recents = recents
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

    public static func length(_ minutes: Int) -> String {
        let (h, m) = (minutes / 60, minutes % 60)
        return h == 0 ? "\(m) min" : m == 0 ? "\(h) h" : "\(h) h \(m) min"
    }
}
