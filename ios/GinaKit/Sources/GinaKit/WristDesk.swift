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
                           startedAt: $0.endsAt.addingTimeInterval(Double($0.minutes) * -60), endsAt: $0.endsAt)
            },
            recents: book.recents.map { WristRecent(title: $0.title, minutes: $0.minutes) })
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
            if let timer = book.timers.first(where: { $0.id == id }) { book.remove(timer, now: now) }
        case .brew:
            (brew, trouble) = await look()
        }
        var after = state
        after.trouble = trouble
        after.brew = brew
        return after
    }

    /// The brew, or why there is none to see; neither: none is on.
    private func look() async -> (WristBrew?, String?) {
        if let coffee, coffee.link != .idle || coffee.look.phase == .brewing {
            let step = coffee.look.step
            let steps = coffee.profile?.steps
            return (WristBrew(coffee.look, step: steps == nil ? nil : step,
                              now: steps.flatMap { $0.indices.contains(step) ? $0[step] : nil }), nil)
        }
        guard let display, display.isOn else {
            return (nil, "Connect the kitchen display first: on the phone, at the bottom of TIMERS.")
        }
        do {
            return (try await display.lookAtBrew().flatMap {
                WristBrew($0.look, step: $0.profile == nil ? nil : $0.look.step, now: $0.now)
            }, nil)
        } catch {
            return (nil, "Looking for the kitchen display on the home Wi-Fi.")
        }
    }
}

extension WristBrew {
    /// Nil without a reading.
    init?(_ look: CoffeeLook, step: Int?, now: String?, readAt: Date = .now) {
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
                  readAt: readAt, pouredS: look.pouredS, pourWindow: look.pourWindow, step: step, now: now)
    }
}
