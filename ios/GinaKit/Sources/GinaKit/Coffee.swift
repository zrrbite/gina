import CBrew
import Foundation

/// What the link to the Gina has to say. The bytes are hers, undecoded.
public enum ScaleEvent {
    case connected
    case lost
    case unavailable(String) // why there is no Bluetooth
    case weight(Data)
    case calibration(Data)
    case battery(Int, isRead: Bool)
}

/// The Gina, over Bluetooth; a stand-in in the tests. Once asked to connect
/// it keeps looking for her, also after losing her, until told to stop.
@MainActor public protocol ScaleLink: AnyObject {
    var onEvent: ((ScaleEvent) -> Void)? { get set }
    func connect()
    func disconnect()
}

public struct CoffeeLook: Equatable {
    public enum Phase { case noReading, weighingCoffee, ready, brewing, done }
    public enum Zone { case under, on, over }

    public var phase = Phase.noReading
    public var netG = 0.0
    public var doseG: Double?
    public var waterG = 0.0
    public var targetG = 0.0
    public var doseRange = 0.0...0.0
    public var elapsedS = 0.0
    public var pouredS: Double?
    /// The window to have all the water in; nil: nothing to race.
    public var pourWindow: ClosedRange<Double>?
    public var zone = Zone.under
    public var battery: Int?
    public var batteryIsLow = false
    /// It is from an earlier connection: she has drained since.
    public var batteryIsOld = false
    public var step = 0
    public var waitsForTap = false
    public var isAbandoned = false
    var quietS = 0.0

    /// "battery 27 %, charge soon"; nil before the first reading.
    public var batteryText: String? {
        guard let battery else { return nil }
        return "battery \(battery) %" + (batteryIsOld ? " at last reading" : "") + (batteryIsLow ? ", charge soon" : "")
    }
}

/// A brew on the Gina, by the console's own rules. She takes one connection
/// at a time, so she is only asked for by hand, and let go when she is no
/// longer used: the kitchen display wants her too.
@MainActor public final class Coffee: ObservableObject {
    public enum Link { case idle, searching, connected }

    /// A recipe with steps, one of the console's.
    public struct Profile: Identifiable, Equatable {
        public let id: Int
        public let name: String
        public let steps: [String]
    }

    public struct Size: Identifiable {
        public let id: Int
        public let name: String
    }

    @Published public private(set) var link = Link.idle
    @Published public private(set) var look = CoffeeLook()
    /// What there is to say about the link; nil when all is well.
    @Published public private(set) var note: String?
    @Published public var size: Int {
        didSet {
            cb_choose(brew, Int32(size), clock())
            store.set(size, forKey: Self.sizeKey)
            refresh()
        }
    }

    /// Nil: a free brew, of the size chosen.
    @Published public var profile: Profile? {
        didSet {
            cb_choose_profile(brew, Int32(profile?.id ?? -1), clock())
            store.set(profile?.name, forKey: Self.profileKey)
            refresh()
        }
    }

    public static let profiles = (0..<Int(cb_profiles())).map { i in
        Profile(id: i, name: cText { cb_profile_name(Int32(i), $0, $1) },
                steps: (0..<Int(cb_steps(Int32(i)))).map { step in cText { cb_step(Int32(i), Int32(step), $0, $1) } })
    }
    public static let sizes = (0..<Int(cb_sizes())).map { i in
        let water = Int(cb_size_water(Int32(i)))
        return Size(id: i, name: water > 0 ? "\(water) g" : "RATIO")
    }
    public static let letGoAfterS = 300.0
    public static let hintAfterS = 10.0
    private static let sizeKey = "coffee.size"
    private static let profileKey = "coffee.profile"

    /// A brew has finished: its line for the log.
    public var onFinish: ((String) -> Void)?
    var wallClock: () -> Date = { .now }

    /// Seconds on a clock that goes on while the phone sleeps.
    var clock: () -> Double = { Double(clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW)) / 1e9 }

    private let scale: ScaleLink
    private let store: UserDefaults
    // Freed in deinit, which no other thread can be in the way of.
    private nonisolated(unsafe) var brew: OpaquePointer
    private var searchingSince = 0.0
    private var isPaused = false

    public init(link scale: ScaleLink, store: UserDefaults = .standard) {
        self.scale = scale
        self.store = store
        let kept = store.integer(forKey: Self.sizeKey)
        let size = Self.sizes.indices.contains(kept) ? kept : 0
        self.size = size
        profile = Self.profiles.first { $0.name == store.string(forKey: Self.profileKey) }
        brew = cb_new(0)
        cb_choose(brew, Int32(size), 0)
        cb_choose_profile(brew, Int32(profile?.id ?? -1), 0)
        scale.onEvent = { [weak self] in self?.heard($0) }
        refresh()
    }

    deinit { cb_free(brew) }

    // MARK: The link

    /// Looks for the Gina. A brew under way goes on; otherwise a new one.
    public func connect() {
        if look.phase != .brewing { startAfresh() }
        isPaused = false
        search()
        scale.connect()
    }

    public func letGo() {
        isPaused = false
        drop()
        note = nil
    }

    /// The app is leaving the screen, where the phone hears nothing: the Gina
    /// is free for others until it comes back.
    public func pause() {
        guard link != .idle else { return }
        drop()
        isPaused = true
    }

    public func resume() {
        guard isPaused else { return }
        isPaused = false
        search()
        scale.connect()
    }

    // MARK: The brew

    public func tare() {
        cb_tare(brew, clock())
        refresh()
    }

    /// The dose as it stands; or, with the coffee already on when the scale
    /// was zeroed, a brew without one.
    public func coffeeIsIn() {
        cb_coffee_in(brew, clock())
        refresh()
    }

    /// The step at hand is done: the valve turned, the coffee stirred.
    public func confirmStep() {
        cb_confirm(brew, clock())
        refresh()
    }

    public func stop() {
        cb_stop(brew, clock())
        refresh()
    }

    /// Now and then, for what happens by itself.
    public func tick() {
        refresh()
        switch link {
        case .searching where clock() - searchingSince > Self.hintAfterS:
            note = "Can't find the Gina. Check that it is switched on and not connected to the kitchen display: "
                + "it takes one connection at a time."
        case .connected where look.phase != .brewing && look.quietS > Self.letGoAfterS:
            drop()
            note = "Disconnected from the Gina after 5 minutes without activity."
        default:
            break
        }
    }

    private func heard(_ event: ScaleEvent) {
        // What was still on its way when she was let go of.
        guard link != .idle else { return }
        switch event {
        case .connected:
            link = .connected
            note = nil
        case .lost:
            cb_lost(brew, clock())
            search()
        case .unavailable(let why):
            drop()
            note = why
        case .weight(let bytes):
            let now = clock()
            _ = bytes.withUnsafeBytes { cb_weight(brew, $0.bindMemory(to: UInt8.self).baseAddress, bytes.count, now) }
            refresh()
        case .calibration(let bytes):
            _ = bytes.withUnsafeBytes { cb_calibration(brew, $0.bindMemory(to: UInt8.self).baseAddress, bytes.count) }
        case .battery(let percent, let isRead):
            cb_battery(brew, Int32(percent), isRead, clock())
        }
    }

    private func search() {
        link = .searching
        searchingSince = clock()
        note = nil
    }

    private func drop() {
        link = .idle
        cb_lost(brew, clock())
        scale.disconnect()
    }

    private func startAfresh() {
        cb_free(brew)
        brew = cb_new(clock())
        cb_choose(brew, Int32(size), clock())
        cb_choose_profile(brew, Int32(profile?.id ?? -1), clock())
        refresh()
    }

    private func refresh() {
        let c = cb_see(brew, clock())
        var new = CoffeeLook()
        switch c.phase {
        case CB_WEIGHING_COFFEE: new.phase = .weighingCoffee
        case CB_READY: new.phase = .ready
        case CB_BREWING: new.phase = .brewing
        case CB_DONE: new.phase = .done
        default: new.phase = .noReading
        }
        new.netG = c.netG
        new.doseG = c.doseG < 0 ? nil : c.doseG
        new.waterG = c.waterG
        new.targetG = c.targetG
        new.doseRange = c.doseMinG...c.doseMaxG
        new.elapsedS = c.elapsedS
        new.pouredS = c.pouredS < 0 ? nil : c.pouredS
        new.pourWindow = CoffeeLook.window(c.pourFromS, c.pourToS)
        new.zone = c.zone < 0 ? .under : c.zone == 0 ? .on : .over
        new.battery = c.battery < 0 ? nil : Int(c.battery)
        new.batteryIsLow = c.batteryLow
        new.batteryIsOld = c.batteryOld
        new.step = Int(c.step)
        new.waitsForTap = c.waitsForTap
        new.isAbandoned = c.abandoned
        new.quietS = c.quietS
        look = new

        var isOne = false
        let line = cText { isOne = cb_take_record(brew, BrewLog.stamp(wallClock()), $0, $1) }
        if isOne { onFinish?(line) }
    }
}
