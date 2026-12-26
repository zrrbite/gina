import Foundation
import Wrist

/// The brew in the hand that holds the phone, its own or the kitchen
/// display's, by the watch's rules. Only while the app is on the screen: iOS
/// lets none be felt behind another or with the phone locked.
@MainActor public final class PourFeel: ObservableObject {
    /// How old a weight is when it gets here, about. Not measured yet.
    enum Lag {
        static let kitchensS = 0.3 // written four times a second, asked for as often
        static let ownS = 0.15
    }
    /// The phone's own weight is there all the time; this often is enough.
    private static let ownEveryS = 0.25

    /// The water in the pour that is only tried; nil when none is.
    @Published public private(set) var triedG: Double?
    public static let triedTargetG = 100.0

    private let coffee: Coffee
    private let display: KitchenDisplay
    /// Plays one; with how close the target is, from 0 to 1, for a tick.
    private let play: (Buzz, Double) -> Void
    private var feel = BrewFeel()
    private var isOwn: Bool?
    private var hadOne = false
    private var readAt = Date.distantPast

    public init(coffee: Coffee, display: KitchenDisplay, play: @escaping (Buzz, Double) -> Void) {
        self.coffee = coffee
        self.display = display
        self.play = play
    }

    /// Until the task is cancelled.
    public func follow() async {
        isOwn = nil // what happened while nobody looked is no news
        while !Task.isCancelled {
            if triedG == nil { look(at: .now) }
            try? await Task.sleep(for: .seconds(0.05))
        }
    }

    /// Twenty times a second: a new reading when there is one, and the ticks
    /// that come between them.
    func look(at now: Date) {
        let owns = coffee.link != .idle || coffee.look.phase == .brewing
        if owns != isOwn {
            isOwn = owns
            hadOne = false
            readAt = .distantPast
            feel = BrewFeel(lagS: owns ? Lag.ownS : Lag.kitchensS)
        }
        let brew: WristBrew?
        if owns {
            guard now.timeIntervalSince(readAt) >= Self.ownEveryS else { return tick(at: now) }
            // Without her the weight stands still, and would pass for now's.
            brew = coffee.link == .connected ? WristBrew(coffee, readAt: now) : nil
            readAt = now
        } else {
            let seen = display.brewSeen ?? .distantPast
            guard seen != readAt || (display.brew != nil) != hadOne else { return tick(at: now) }
            brew = display.brew.flatMap { WristBrew($0, readAt: seen) }
            readAt = seen
        }
        hadOne = brew != nil
        if let buzz = feel.hear(brew, at: now) { play(buzz, 1) } else { tick(at: now) }
    }

    private func tick(at now: Date) {
        if let buzz = feel.tick(at: now) { play(buzz, feel.nearness) }
    }

    /// One of them, to learn it.
    public func show(_ buzz: Buzz) { play(buzz, 0.7) }

    /// The last 45 g of a pour that isn't there, at 6 g a second, by the same
    /// rules and with weights as old as the kitchen's.
    public func tryAPour() async {
        guard triedG == nil else { return }
        defer { triedG = nil }
        let start = Date.now
        var tried = BrewFeel(lagS: Lag.kitchensS)
        var heardS = -1.0
        while !Task.isCancelled {
            let s = Date.now.timeIntervalSince(start)
            guard s < 10 else { return }
            let grams = Self.tried(at: s)
            triedG = grams
            var buzz: Buzz?
            if s - heardS >= 0.3 {
                heardS = s
                let seen = Self.tried(at: s - Lag.kitchensS)
                buzz = tried.hear(WristBrew(phase: .brewing, zone: seen < Self.triedTargetG - 2 ? .under : .on,
                                            grams: seen, targetG: Self.triedTargetG, doseMinG: 0, doseMaxG: 0,
                                            elapsedS: s, readAt: .now), at: .now)
            }
            if let buzz = buzz ?? tried.tick(at: .now) { play(buzz, buzz == .near ? tried.nearness : 1) }
            try? await Task.sleep(for: .seconds(0.05))
        }
    }

    private static func tried(at s: Double) -> Double { min(triedTargetG - 45 + max(s, 0) * 6, triedTargetG) }
}
