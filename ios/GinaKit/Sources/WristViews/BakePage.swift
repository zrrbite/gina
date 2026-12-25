import SwiftUI
import Wrist

/// SOURDOUGH with dough on the hands: a tap starts the next step's timer.
public struct BakePage: View {
    let state: WristState
    let now: Date
    let trouble: String?
    let start: (WristBake.Step) -> Void
    let closeTrouble: () -> Void

    public init(state: WristState, now: Date, trouble: String? = nil, start: @escaping (WristBake.Step) -> Void = { _ in },
                closeTrouble: @escaping () -> Void = {}) {
        self.state = state
        self.now = now
        self.trouble = trouble
        self.start = start
        self.closeTrouble = closeTrouble
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            if let trouble { WristTrouble(text: trouble, close: closeTrouble) }
            ForEach(state.timers.filter(state.bake.has)) { timer in
                HStack {
                    Text(timer.title).words(13, .semibold).minimumScaleFactor(0.7)
                    Spacer(minLength: 2)
                    Text(timer.isDone(at: now) ? "DONE" : WristTime.left(timer.endsAt.timeIntervalSince(now)))
                        .words(17, .bold).foregroundStyle(timer.isDone(at: now) ? WristLook.over : WristLook.coffee)
                }
                .lineLimit(1)
                .padding(.horizontal, 4)
            }
            Text(state.bake.folds == 0 ? "START A STEP" : "FOLDS SO FAR: \(state.bake.folds)")
                .words(11, .semibold).foregroundStyle(WristLook.dim).padding(.leading, 4)
            ForEach(state.bake.steps) { step in
                WristButton(title: step.name.capitalized, detail: step.minutes > 0 ? WristTime.length(step.minutes) : "ends it") {
                    start(step)
                }
            }
            if state.bake.steps.isEmpty {
                Text("The steps come from the phone. Open Gina there once.").words(13).foregroundStyle(WristLook.dim)
            }
        }
        .padding(.bottom, 10)
    }
}
