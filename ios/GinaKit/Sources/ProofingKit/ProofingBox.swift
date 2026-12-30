import Foundation

/// The temperatures, as ../server/proofing_box.py tells them.
public struct ProofingReading: Decodable, Equatable, Sendable {
    /// The one in the box, or not. Which Shimmer that is can change.
    public enum Place: String, Sendable { case box, other }
    public enum State: Sendable { case cold, right, warm }

    public struct Point: Equatable, Identifiable, Sendable {
        public let at: Date
        public let celsius: Double
        /// Counts the gaps before it: a line isn't drawn over one.
        public let run: Int
        public var id: Date { at }
    }

    public struct Sensor: Equatable, Identifiable, Sendable {
        public let id: Place
        public let name: String
        /// nil when it hasn't been heard for a while.
        public let celsius: Double?
        /// It says what can't be: a wire is off, or it is broken.
        public let isFaulty: Bool
        /// When it last said a temperature; nil: never.
        public let readAt: Date?
        /// When it last said anything, a fault too; nil: never.
        public let seenAt: Date?
        /// A mean a minute, oldest first, up to half a day of them.
        public let points: [Point]
    }

    /// A sensor's line in the graph.
    struct Line: Identifiable {
        let id: Place
        let name: String
        let points: [Point]
    }

    /// Where the main one should be.
    public let range: ClosedRange<Double>
    /// The one that should be in the range.
    public let main: Sensor
    public let others: [Sensor]

    public var sensors: [Sensor] { [main] + others }

    public var state: State? {
        main.celsius.map(Self.shown).map { $0 < range.lowerBound ? .cold : $0 > range.upperBound ? .warm : .right }
    }

    /// To a tenth, as it is read and so as it is judged: "25.0°" isn't too cold.
    static func shown(_ celsius: Double) -> Double { (celsius * 10).rounded() / 10 }

    /// Each one's last so many hours, up to the newest of any.
    func lines(hours: Int) -> [Line] {
        guard let last = sensors.compactMap(\.points.last?.at).max() else { return [] }
        return sensors.map { sensor in
            Line(id: sensor.id, name: sensor.name,
                 points: sensor.points.filter { last.timeIntervalSince($0.at) < Double(hours) * 3600 })
        }
    }

    /// How many minutes the main one was in its range in the last so many
    /// hours, and how many there are readings of: a gap counts as neither.
    func minutesRight(hours: Int) -> (right: Int, of: Int) {
        let points = lines(hours: hours).first?.points ?? []
        return (points.filter { range.contains(Self.shown($0.celsius)) }.count, points.count)
    }

    /// What the graph goes from and to, in whole degrees. Below there is room
    /// under the lines and the range. The top is the range's own, so that the
    /// range fills the graph: it goes higher only where a line does.
    func scale(_ lines: [Line]) -> ClosedRange<Double> {
        let all = lines.flatMap(\.points).map(\.celsius)
        let low = ((all + [range.lowerBound - 1]).min() ?? 0) - 0.5
        return low.rounded(.down)...Self.top(all, over: range.upperBound)
    }

    /// The top of a graph of these: the range's, or with room over the
    /// warmest where that shows as over the range.
    public static func top(_ celsius: [Double], over high: Double) -> Double {
        guard let warmest = celsius.max(), shown(warmest) > high else { return high }
        return (warmest + 0.5).rounded(.up)
    }

    /// Minutes, oldest first, as a line with its gaps.
    private static func points(_ minutes: [(at: Date, celsius: Double)]) -> [Point] {
        var points: [Point] = []
        for minute in minutes {
            let run = points.last.map { minute.at.timeIntervalSince($0.at) > 180 ? $0.run + 1 : $0.run } ?? 0
            points.append(Point(at: minute.at, celsius: minute.celsius, run: run))
        }
        return points
    }

    /// The box's minutes in a while that is over.
    init(past minutes: [(at: Date, celsius: Double)], range: ClosedRange<Double>) {
        self.range = range
        main = Sensor(id: .box, name: "Box", celsius: nil, isFaulty: false, readAt: minutes.last?.at,
                      seenAt: minutes.last?.at, points: Self.points(minutes))
        others = []
    }

    private enum Key: String, CodingKey { case now, low, high, sensors }

    private struct Told: Decodable {
        let id: String
        let name: String
        let celsius: Double?
        let fault: Bool?
        let readAt: Double?
        let seenAt: Double?
        let minutes: [[Double]]
    }

    /// The other machine's clock may be off from the phone's, so its times
    /// are taken by their age.
    static let clock = CodingUserInfoKey(rawValue: "now")!

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: Key.self)
        let here = decoder.userInfo[Self.clock] as? Date ?? .now
        let there = try c.decode(Double.self, forKey: .now)
        func date(_ s: Double) -> Date { here.addingTimeInterval(s - there) }
        let low = try c.decode(Double.self, forKey: .low)
        range = try low...max(low, c.decode(Double.self, forKey: .high))
        let all = try c.decode([Told].self, forKey: .sensors).compactMap { told in
            Place(rawValue: told.id).map { place in
                let points = Self.points(told.minutes.filter { $0.count == 2 }.map { (at: date($0[0]), celsius: $0[1]) })
                return Sensor(id: place, name: told.name, celsius: told.celsius, isFaulty: told.fault ?? false,
                              readAt: told.readAt.map(date), seenAt: (told.seenAt ?? told.readAt).map(date),
                              points: points)
            }
        }
        guard let first = all.first else {
            throw DecodingError.dataCorruptedError(forKey: .sensors, in: c, debugDescription: "no sensor known here")
        }
        main = first
        others = Array(all.dropFirst())
    }
}

/// The way to it; a stand-in in the tests. Throws when it can't be reached.
@MainActor public protocol ProofingLink: AnyObject {
    func reading() async throws -> ProofingReading
}

/// Found on the home network, on the Mac or the Pi: whichever has the dock.
@MainActor public final class NetworkProofing: ProofingLink {
    private let page = NetworkPage(type: "_proofing-box._tcp.", key: "page")

    public init() {}

    public func reading() async throws -> ProofingReading {
        try await JSONDecoder().decode(ProofingReading.self, from: page.get("temperature.json"))
    }
}

@MainActor public final class ProofingBox: ObservableObject {
    /// The newest; kept while the box is out of reach, for its graph.
    @Published public private(set) var reading: ProofingReading?
    @Published public private(set) var isFound = false

    private var seen: Date?
    /// Out of reach for less than this is a gap in the Wi-Fi.
    static let keptS = 15.0

    private let link: ProofingLink

    public init(link: ProofingLink) { self.link = link }

    /// Asks again and again, until the task is cancelled.
    public func follow() async {
        while !Task.isCancelled {
            await refresh()
            try? await Task.sleep(for: .seconds(isFound ? 5 : 2))
        }
    }

    public func refresh(now: @autoclosure () -> Date = .now) async {
        do {
            reading = try await link.reading()
            isFound = true
            seen = now()
        } catch {
            if seen.map({ now().timeIntervalSince($0) > Self.keptS }) ?? true { isFound = false }
        }
    }
}
