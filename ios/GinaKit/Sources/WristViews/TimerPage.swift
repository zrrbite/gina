import SwiftUI
import Wrist

/// One running timer, large: the phone's own, or one of the kitchen's.
public struct TimerPage: View {
    let title: String
    let startedAt: Date
    let endsAt: Date
    let now: Date
    let actions: [Action]

    struct Action: Identifiable {
        let name: String
        let symbol: String
        var colour = WristLook.coffee
        /// A switch that is on is filled.
        var isOn = false
        let run: () -> Void
        var id: String { name }
    }

    public init(timer: WristTimer, now: Date, ask: @escaping (WristAsk) -> Void = { _ in }) {
        title = timer.title
        startedAt = timer.startedAt
        endsAt = timer.endsAt
        self.now = now
        var actions = [Action(name: "Stop", symbol: "xmark", colour: WristLook.over) { ask(.remove(timer.id)) }]
        if let rings = timer.rings {
            actions.append(Self.speaker(rings) { ask(.rings(timer.id, !rings)) })
        }
        self.actions = actions
    }

    public init(kitchen timer: WristKitchenTimer, now: Date, ask: @escaping (WristAsk) -> Void = { _ in }) {
        title = timer.title
        startedAt = timer.startedAt
        endsAt = timer.endsAt
        self.now = now
        actions = [Action(name: "Phone too", symbol: "iphone.radiowaves.left.and.right") { ask(.ringToo(timer)) },
                   Self.speaker(!timer.isMuted) { ask(.mute(timer, !timer.isMuted)) }]
    }

    private static func speaker(_ rings: Bool, run: @escaping () -> Void) -> Action {
        Action(name: "Kitchen", symbol: rings ? "speaker.wave.2.fill" : "speaker.slash.fill",
               colour: rings ? .black : WristLook.dim, isOn: rings, run: run)
    }

    public var body: some View {
        VStack(spacing: 6) {
            GeometryReader { box in
                let across = min(box.size.width, box.size.height)
                ZStack {
                    Ring(part: gone(startedAt, endsAt, at: now), colour: WristLook.coffee, width: 7)
                    VStack(spacing: 0) {
                        Text(title).words(12, .semibold).foregroundStyle(WristLook.dim)
                        Text(endsAt <= now ? "DONE" : WristTime.left(endsAt.timeIntervalSince(now)))
                            .words(30, .bold).foregroundStyle(endsAt <= now ? WristLook.over : .white)
                        Text("ends \(endsAt.formatted(date: .omitted, time: .shortened))")
                            .words(12).foregroundStyle(WristLook.dim)
                    }
                    .lineLimit(1)
                    .minimumScaleFactor(0.5)
                    .frame(width: max(across - 14, 0) * 0.78)
                }
                .frame(width: across, height: across)
                .position(x: box.size.width / 2, y: box.size.height / 2)
            }
            HStack(spacing: 6) {
                ForEach(actions) { action in
                    Button(action: action.run) {
                        VStack(spacing: 1) {
                            Image(systemName: action.symbol).words(16, .bold).foregroundStyle(action.colour)
                                .frame(height: 20)
                            Text(action.name).words(11, .semibold).foregroundStyle(action.isOn ? .black : .white).lineLimit(1).minimumScaleFactor(0.8)
                        }
                        .frame(maxWidth: .infinity, minHeight: 42)
                        .background(action.isOn ? WristLook.coffee : WristLook.card, in: RoundedRectangle(cornerRadius: 14))
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(action.isOn ? .isSelected : [])
                }
            }
        }
    }
}
