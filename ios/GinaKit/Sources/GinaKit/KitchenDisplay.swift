import Foundation

/// A timer on the kitchen display, as its page tells it.
public struct DisplayTimer: Decodable, Equatable, Identifiable, Sendable {
    public let step: String
    public let muted: Bool
    public let lengthS: Int
    public let endsAt: Int
    public var id: String { "\(endsAt) \(step)" }
    public var ends: Date { Date(timeIntervalSince1970: Double(endsAt)) }
}

/// What the phone asks of it: a timer started, taken away, or kept silent.
public struct DisplayRequest: Codable, Equatable, Sendable {
    public enum Kind: String, Codable, Sendable { case start, stop, mute, unmute }
    public let kind: Kind
    public let title: String
    public let lengthS: Int
    public let endsAt: Int

    init(_ kind: Kind, _ timer: DisplayTimer) {
        self.kind = kind
        title = timer.step
        lengthS = timer.lengthS
        endsAt = timer.endsAt
    }

    init(_ kind: Kind, _ timer: KitchenTimer) {
        self.kind = kind
        title = timer.kitchenTitle
        lengthS = timer.minutes * 60
        endsAt = Int(timer.endsAt.timeIntervalSince1970.rounded())
    }

    func isOver(at now: Date) -> Bool { Double(endsAt) <= now.timeIntervalSince1970 }
}

extension KitchenTimer {
    /// Its name on the display. A step of a bake goes by another than here:
    /// the display counts its own bake by timers of the steps' names, and
    /// would take the phone's for one of those. At most 16 letters, as there.
    var kitchenTitle: String { GinaKit.kitchenTitle(title) }
}

func kitchenTitle(_ title: String) -> String {
    for (step, name) in [("PREFERMENT", "BREAD PREFERMENT"), ("FIRST STRETCH", "BREAD STRETCH")] where title == step {
        return name
    }
    let fold = "COIL FOLD "
    return title.hasPrefix(fold) ? "BREAD FOLD " + title.dropFirst(fold.count) : title
}

/// What the display's page tells of its timers.
public struct DisplayPage: Decodable, Sendable {
    public let timers: [DisplayTimer]
    /// The ones that are over, of the last two days; none from an older page.
    public let past: [TimerRun]

    init(timers: [DisplayTimer], past: [TimerRun] = []) {
        self.timers = timers
        self.past = past
    }

    private enum Key: String, CodingKey { case timers, log }
    private struct Over: Decodable {
        let step: String
        let startedAt: Double
        let endedAt: Double
    }

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: Key.self)
        timers = try c.decode([DisplayTimer].self, forKey: .timers)
        past = try (c.decodeIfPresent([Over].self, forKey: .log) ?? []).map {
            TimerRun(title: $0.step, from: Date(timeIntervalSince1970: $0.startedAt),
                     to: Date(timeIntervalSince1970: $0.endedAt))
        }
    }
}

public enum DisplayAnswer: Sendable {
    case taken
    case full // three are running there
    case refused // and always will be: it isn't tried again
}

/// The way to the kitchen display; a stand-in in the tests. Throws when it
/// can't be reached.
@MainActor public protocol DisplayLink: AnyObject {
    func page() async throws -> DisplayPage
    func ask(_ request: DisplayRequest) async throws -> DisplayAnswer
    /// Its log of brews, a brews.csv.
    func brews() async throws -> String
    /// The brew under way there; nil when it doesn't have the Gina.
    func brew() async throws -> KitchenBrew?
}

/// The kitchen display and what is shared with it. The phone's own alarm is
/// never in doubt: it is set first, and the display only gets a copy, now or
/// when it is next in reach.
@MainActor public final class KitchenDisplay: ObservableObject {
    /// Nothing is looked for on the network until this is on.
    @Published public var isOn: Bool {
        didSet {
            store.set(isOn, forKey: "display.on")
            if !isOn { (isFound, timers, past, brew) = (false, [], [], nil) }
        }
    }
    /// Whether the phone's next timers ring there as well, on the Sonos. On
    /// from the start: whoever connects the display wants to hear them there.
    @Published public var ringsThere: Bool { didSet { store.set(ringsThere, forKey: "display.rings") } }
    @Published public private(set) var isFound = false
    @Published public private(set) var timers: [DisplayTimer] = []
    /// Its timers that are over; kept while it is out of reach.
    @Published public private(set) var past: [TimerRun] = []
    /// The brew there, while it is followed.
    @Published public private(set) var brew: KitchenBrew?

    /// Not delivered yet, oldest first.
    private(set) var waiting: [DisplayRequest] { didSet { keep(waiting, "display.waiting") } }
    /// The starts it has taken, so a stop can follow.
    private var shared: [DisplayRequest] { didSet { keep(shared, "display.shared") } }
    private var sending: DisplayRequest?
    private var isBusy = false
    private var brewsAt: Date?
    private(set) var brewSeen: Date?
    /// A brew not heard of for this long is no longer shown: a short gap in
    /// the Wi-Fi doesn't blank the page, and an old weight isn't taken for now's.
    static let brewKeptS = 3.0

    /// The display's log of brews, now and then.
    public var onBrews: ((String) -> Void)?

    private let link: DisplayLink
    private let store: UserDefaults

    public init(link: DisplayLink, store: UserDefaults = .standard) {
        self.link = link
        self.store = store
        isOn = store.bool(forKey: "display.on")
        ringsThere = store.object(forKey: "display.rings") as? Bool ?? true
        func kept(_ key: String) -> [DisplayRequest] {
            store.data(forKey: key).flatMap { try? JSONDecoder().decode([DisplayRequest].self, from: $0) } ?? []
        }
        waiting = kept("display.waiting")
        shared = kept("display.shared")
    }

    /// Whether a timer of the phone's is on the display as well.
    public func has(_ timer: KitchenTimer) -> Bool { copy(of: timer) != nil }

    public func copy(of timer: KitchenTimer) -> DisplayTimer? { timers.first { isSame($0, timer) } }

    /// The display's timers that the phone doesn't have.
    public func others(than own: [KitchenTimer]) -> [DisplayTimer] {
        timers.filter { theirs in !own.contains { isSame(theirs, $0) } }
    }

    public func started(_ timer: KitchenTimer) {
        if ringsThere { share(timer) }
    }

    /// Sends one there, also one already running.
    public func share(_ timer: KitchenTimer) {
        let start = DisplayRequest(.start, timer)
        guard isOn, !has(timer), !waiting.contains(start) else { return }
        waiting.append(start)
    }

    /// Whether the kitchen's speakers will ring for one of the phone's; nil
    /// when that can't be changed now. One that isn't there is as silent as
    /// one that is muted.
    public func rings(_ timer: KitchenTimer) -> Bool? {
        if let copy = copy(of: timer) { return !copy.muted }
        return canShare(timer) ? false : nil
    }

    public func setRings(_ timer: KitchenTimer, _ rings: Bool) {
        if let copy = copy(of: timer) {
            mute(copy, !rings)
        } else if rings {
            share(timer)
        }
    }

    /// Whether it could be sent: in reach, and not there yet.
    public func canShare(_ timer: KitchenTimer) -> Bool { isFound && !has(timer) }

    public func removed(_ timer: KitchenTimer) {
        let start = DisplayRequest(.start, timer)
        // One on its way now may arrive, so it is stopped like one that has.
        if let i = waiting.firstIndex(of: start), sending != start {
            waiting.remove(at: i)
        } else if sending == start || shared.contains(start) {
            waiting.append(DisplayRequest(.stop, timer))
        }
    }

    /// Keeps the kitchen's speakers silent for one of its timers, or not. The
    /// phone's own alarm, if it has one, still rings.
    public func mute(_ timer: DisplayTimer, _ muted: Bool) {
        // Only the last word counts.
        waiting.removeAll { $0.title == timer.step && $0.endsAt == timer.endsAt && [.mute, .unmute].contains($0.kind) }
        waiting.append(DisplayRequest(muted ? .mute : .unmute, timer))
    }

    /// Delivers now, and looks again once the display has had time to act:
    /// it reads its requests once a second.
    public func deliver() async {
        await refresh()
        try? await Task.sleep(for: .seconds(1.5))
        await refresh()
    }

    /// Delivers what waits and asks what is running there.
    public func refresh(now: @autoclosure () -> Date = .now) async {
        guard isOn, !isBusy else { return }
        isBusy = true
        defer { isBusy = false }
        waiting.removeAll { $0.isOver(at: now()) }
        shared.removeAll { $0.isOver(at: now()) }
        do {
            var isFull = false
            for request in waiting where !(isFull && request.kind == .start) {
                // Taken back while another was being sent.
                guard waiting.contains(request) else { continue }
                sending = request
                defer { sending = nil }
                switch try await link.ask(request) {
                case .taken:
                    waiting.removeAll { $0 == request }
                    if request.kind == .start { shared.append(request) }
                case .full:
                    isFull = true
                case .refused:
                    waiting.removeAll { $0 == request }
                }
            }
            let theirs = try await link.page()
            guard isOn else { return }
            timers = theirs.timers
            if past != theirs.past { past = theirs.past }
            isFound = true
            if brewsAt.map({ now().timeIntervalSince($0) > 60 }) ?? true, let csv = try? await link.brews() {
                brewsAt = now()
                onBrews?(csv)
            }
        } catch {
            (isFound, timers) = (false, [])
        }
    }

    /// Asks for the brew there again and again, until the task is cancelled:
    /// often while there is one, more so while it is poured by, and now and
    /// then while there is none.
    public func followBrew() async {
        while !Task.isCancelled {
            await refreshBrew()
            try? await Task.sleep(for: .seconds(brew.map { $0.isUnderWay ? 0.25 : 0.5 } ?? 3))
        }
        brew = nil
    }

    /// The brew there for one look, as the watch asks for it. The phone's own
    /// pages show nothing of it, so there is nothing for them to forget.
    func lookAtBrew() async throws -> KitchenBrew? { try await link.brew() }

    func refreshBrew(now: @autoclosure () -> Date = .now) async {
        guard isOn else { return }
        do {
            let theirs = try await link.brew()
            guard isOn else { return }
            brewSeen = now()
            if brew != theirs { brew = theirs }
        } catch {
            if brew != nil, brewSeen.map({ now().timeIntervalSince($0) > Self.brewKeptS }) ?? true { brew = nil }
        }
    }

    private func isSame(_ theirs: DisplayTimer, _ own: KitchenTimer) -> Bool {
        // By its own name too: one of the kitchen's that rings here as well.
        [own.title, own.kitchenTitle].contains(theirs.step) && abs(Double(theirs.endsAt) - own.endsAt.timeIntervalSince1970) < 1.5
    }

    private func keep(_ requests: [DisplayRequest], _ key: String) {
        store.set(try? JSONEncoder().encode(requests), forKey: key)
    }
}
