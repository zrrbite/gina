import SwiftUI
import Wrist

/// The brew and the soonest timer, then what can be started, so that it is
/// never far down, and then the rest. `now` comes from outside, so a picture
/// of it can be taken at any time.
public struct HomePage: View {
    public enum Tap: Hashable {
        case brew, newTimer, bake
        case timer(UUID)
        case kitchen(WristKitchenTimer)
    }

    let state: WristState
    let brew: WristBrew?
    let trouble: String?
    let now: Date
    let open: (Tap) -> Void
    let ask: (WristAsk) -> Void
    let closeTrouble: () -> Void

    public init(state: WristState, brew: WristBrew?, trouble: String?, now: Date, open: @escaping (Tap) -> Void = { _ in },
                ask: @escaping (WristAsk) -> Void = { _ in }, closeTrouble: @escaping () -> Void = {}) {
        self.state = state
        self.brew = brew
        self.trouble = trouble
        self.now = now
        self.open = open
        self.ask = ask
        self.closeTrouble = closeTrouble
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            if let trouble { WristTrouble(text: trouble, close: closeTrouble) }
            if let brew, brew.isOn, !brew.isOld(at: now) {
                Button { open(.brew) } label: { BrewCard(brew: brew, now: now) }.buttonStyle(.plain)
            }
            ForEach(state.timers.prefix(1)) { own($0) }
            ForEach(state.kitchen.filter { $0.isDone(at: now) }) { theirs($0) }
            HStack(alignment: .top, spacing: 4) {
                tile("Timer", "plus") { open(.newTimer) }
                tile("Coffee", "cup.and.saucer.fill") { open(.brew) }
                tile("Bread", "oven.fill") { open(.bake) }
            }
            .padding(.vertical, 2)
            ForEach(state.timers.dropFirst()) { own($0) }
            ForEach(state.kitchen.filter { !$0.isDone(at: now) }) { theirs($0) }
            if !state.recents.isEmpty {
                Text("RECENT").words(11, .semibold).foregroundStyle(WristLook.dim).padding(.leading, 4)
                ForEach(state.recents) { recent in
                    WristButton(title: recent.title, detail: WristTime.length(recent.minutes)) {
                        ask(.start(title: recent.title, minutes: recent.minutes))
                    }
                }
            }
        }
        .padding(.bottom, 10)
    }

    /// One that has rung is put away where it stands; one that runs opens.
    private func own(_ timer: WristTimer) -> some View {
        let isDone = timer.isDone(at: now)
        return Button { if isDone { ask(.remove(timer.id)) } else { open(.timer(timer.id)) } } label: {
            HStack(spacing: 8) {
                VStack(alignment: .leading, spacing: 0) {
                    Text(isDone ? "DONE" : WristTime.left(timer.endsAt.timeIntervalSince(now)))
                        .words(28, .bold).foregroundStyle(isDone ? WristLook.over : .white)
                    Text(timer.title).words(13).foregroundStyle(WristLook.dim)
                }
                .lineLimit(1)
                .minimumScaleFactor(0.6)
                Spacer(minLength: 2)
                if isDone {
                    Image(systemName: "checkmark").words(17, .bold).foregroundStyle(.black)
                        .frame(width: 38, height: 38).background(WristLook.coffee, in: Circle())
                } else {
                    Ring(part: gone(timer.startedAt, timer.endsAt, at: now), colour: WristLook.coffee, width: 5)
                        .frame(width: 34, height: 34)
                }
            }
            .card()
        }
        .buttonStyle(.plain)
        .accessibilityHint(isDone ? "Puts it away" : "Opens it")
    }

    /// Outlined: it rings there, not here.
    private func theirs(_ timer: WristKitchenTimer) -> some View {
        Button { open(.kitchen(timer)) } label: {
            HStack {
                VStack(alignment: .leading, spacing: 0) {
                    Text(timer.isDone(at: now) ? "DONE" : WristTime.left(timer.endsAt.timeIntervalSince(now)))
                        .words(20, .bold).foregroundStyle(timer.isDone(at: now) ? WristLook.over : .white)
                    Text("\(timer.title) · kitchen").words(12).foregroundStyle(WristLook.dim)
                }
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                Spacer(minLength: 2)
                if timer.isMuted { Image(systemName: "speaker.slash.fill").words(13).foregroundStyle(WristLook.dim) }
            }
            .padding(10)
            .contentShape(Rectangle())
            .overlay(RoundedRectangle(cornerRadius: 16).strokeBorder(WristLook.card, lineWidth: 2))
        }
        .buttonStyle(.plain)
    }

    private func tile(_ name: String, _ symbol: String, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            VStack(spacing: 3) {
                Image(systemName: symbol).words(18, .semibold).foregroundStyle(WristLook.coffee)
                    .frame(width: 44, height: 44).background(WristLook.card, in: Circle())
                Text(name).words(12).foregroundStyle(.white).lineLimit(1).minimumScaleFactor(0.8)
            }
            .frame(maxWidth: .infinity)
        }
        .buttonStyle(.plain)
    }
}

/// The brew in small: its rings, and what is left of the water and the time.
struct BrewCard: View {
    let brew: WristBrew
    let now: Date

    var body: some View {
        let chase = brew.chase(at: now)
        HStack(spacing: 10) {
            ZStack {
                Ring(part: brew.pouredPart, colour: brew.colour, width: 5)
                if let chase {
                    Ring(part: chase.gone, colour: chase.colour, zone: chase.windowStart, width: 5).padding(7)
                }
            }
            .frame(width: 42, height: 42)
            VStack(alignment: .leading, spacing: 0) {
                Text(brew.headline).words(22, .bold).foregroundStyle(brew.colour)
                Text(chase.map(\.text) ?? brewClock(brew.elapsed(at: now))).words(13)
                    .foregroundStyle(chase?.colour ?? WristLook.dim)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
        }
        .card()
    }
}
