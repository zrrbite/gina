import Foundation
import Wrist

/// Does what the watch asks, with the phone's own timers, and shows it the
/// brew: the phone's own, or the kitchen display's.
@MainActor public final class WristDesk {
    private let book: TimerBook
    private let coffee: Coffee?
    private let display: KitchenDisplay?

    public init(book: TimerBook, coffee: Coffee? = nil, display: KitchenDisplay? = nil) {
        self.book = book
        self.coffee = coffee
        self.display = display
    }

    public var state: WristState {
        WristState(
            timers: book.timers.map {
                WristTimer(id: $0.id, title: $0.title,
                           startedAt: $0.endsAt.addingTimeInterval(Double($0.minutes) * -60), endsAt: $0.endsAt,
                           rings: display?.rings($0))
            },
            recents: book.recents.map { WristRecent(title: $0.title, minutes: $0.minutes) },
            kitchen: (display?.others(than: book.timers) ?? []).map {
                WristKitchenTimer(title: $0.step, startedAt: $0.ends.addingTimeInterval(-Double($0.lengthS)),
                                  endsAt: $0.ends, isMuted: $0.muted)
            },
            bake: WristBake(steps: Bake.steps.map { .init(id: $0.id, name: $0.name, minutes: $0.minutes) },
                            folds: book.bake.folds, isUnderWay: book.bake.isUnderWay))
    }

    private func own(_ id: UUID) -> KitchenTimer? { book.timers.first { $0.id == id } }

    private func theirs(_ timer: WristKitchenTimer) -> DisplayTimer? {
        display?.timers.first { $0.step == timer.title && $0.ends == timer.endsAt }
    }

    public func answer(_ ask: WristAsk, now: Date = .now) async -> WristState {
        var trouble: String?
        var brew: WristBrew?
        switch ask {
        case .look:
            break
        case .start(let title, let minutes):
            if !(1...24 * 60).contains(minutes) {
                trouble = "Not started: a timer is 1 minute to 24 hours."
            } else if await !book.start(title: title, minutes: minutes, now: now) {
                trouble = book.trouble
            }
        case .remove(let id):
            // One already gone is what was asked for.
            if let timer = own(id) { book.remove(timer, now: now) }
        case .rings(let id, let rings):
            if let timer = own(id), let display {
                display.setRings(timer, rings)
                await display.deliver()
            }
        case .mute(let timer, let muted):
            if let timer = theirs(timer), let display {
                display.mute(timer, muted)
                await display.deliver()
            } else {
                trouble = Self.gone
            }
        case .ringToo(let timer):
            if let timer = theirs(timer) {
                let before = book.timers.count
                await book.ringToo(timer)
                if book.timers.count == before { trouble = book.trouble }
            } else {
                trouble = Self.gone
            }
        case .step(let id):
            if let step = Bake.steps.first(where: { $0.id == id }) {
                let before = book.timers.count
                await book.startStep(step, now: now)
                if step.minutes > 0, book.timers.count == before { trouble = book.trouble }
            }
        case .brew:
            (brew, trouble) = await look()
        }
        var after = state
        after.trouble = trouble
        after.brew = brew
        return after
    }

    private static let gone = "The kitchen display has no such timer now, or is out of reach."

    /// The brew, or why there is none to see; neither: none is on.
    private func look() async -> (WristBrew?, String?) {
        if let coffee, coffee.link != .idle || coffee.look.phase == .brewing {
            var brew = WristBrew(coffee.look)
            if let profile = coffee.profile {
                let step = coffee.look.step
                func words(_ i: Int) -> String? { profile.steps.indices.contains(i) ? profile.steps[i] : nil }
                brew?.follow(profile.name, step: step, of: profile.steps.count, now: words(step), then: words(step + 1))
            }
            return (brew, nil)
        }
        guard let display, display.isOn else {
            return (nil, "Connect the kitchen display first: on the phone, at the bottom of TIMERS.")
        }
        do {
            guard let theirs = try await display.lookAtBrew() else { return (nil, nil) }
            var brew = WristBrew(theirs.look)
            if let profile = theirs.profile {
                brew?.follow(profile, step: theirs.look.step, of: theirs.steps, now: theirs.now, then: theirs.then)
            }
            return (brew, nil)
        } catch {
            return (nil, "Looking for the kitchen display on the home Wi-Fi.")
        }
    }
}

extension WristBrew {
    /// Nil without a reading.
    init?(_ look: CoffeeLook, readAt: Date = .now) {
        let phase: Phase
        switch look.phase {
        case .noReading: return nil
        case .weighingCoffee: phase = .coffee
        case .ready: phase = .ready
        case .brewing: phase = .brewing
        case .done: phase = .done
        }
        let zone: Zone = switch look.zone {
        case .under: .under
        case .on: .on
        case .over: .over
        }
        self.init(phase: phase, zone: zone, grams: phase == .coffee ? look.netG : look.waterG, targetG: look.targetG,
                  doseMinG: look.doseRange.lowerBound, doseMaxG: look.doseRange.upperBound, elapsedS: look.elapsedS,
                  readAt: readAt, pouredS: look.pouredS, pourWindow: look.pourWindow, doseG: look.doseG,
                  battery: look.batteryIsOld ? nil : look.battery, isAbandoned: look.isAbandoned)
    }

    mutating func follow(_ profile: String, step: Int, of steps: Int, now: String?, then: String?) {
        self.profile = profile
        self.step = step
        self.steps = steps
        self.now = now
        self.then = then
    }
}
