import GinaKit
import SwiftUI
import Wrist

/// What the phone lets the hand feel while pouring, each to be tried.
struct FeelPage: View {
    @ObservedObject var feel: PourFeel
    @State private var pour: Task<Void, Never>?
    @Environment(\.dismiss) private var dismiss

    /// In the order they come in a brew, and then what can go wrong.
    static let all: [(buzz: Buzz, name: String, meaning: String)] = [
        (.near, "Tick", "Close to the target. The ticks get faster and stronger."),
        (.enough, "Stop", "Target reached, for coffee or water."),
        (.next, "Next", "Pour now, or do the recipe's next step."),
        (.clockStarts, "Clock", "Water detected: the timer has started."),
        (.windowOpens, "Hurry", "1:45: finish pouring soon."),
        (.timeIsUp, "Late", "2:00: all the water should be in."),
        (.done, "Done", "The brew is finished."),
        (.over, "Too much", "Past the target."),
        (.back, "Back", "No pour detected: the timer was reset."),
        (.lost, "Lost", "No weight reading: check the screen."),
    ]

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                HStack {
                    Text("VIBRATIONS").font(.title.weight(.bold)).foregroundStyle(.white)
                    Spacer()
                    Button("Close") { dismiss() }.frame(minHeight: 44).foregroundStyle(Look.coffee)
                }
                .buttonStyle(.plain)
                Text("Hold the phone in your free hand while brewing, here or at the kitchen display. "
                     + "Vibrations work only while this app is open and the phone is unlocked.")
                    .font(.subheadline).foregroundStyle(Look.dim)
                WideButton(title: feel.triedG == nil ? "TRY A POUR" : "POURING",
                           detail: "\(Int(feel.triedG ?? PourFeel.triedTargetG - 45)) of \(Int(PourFeel.triedTargetG)) g",
                           strong: true) {
                    pour = Task { await feel.tryAPour() }
                }
                .monospacedDigit()
                ForEach(Self.all, id: \.name) { one in
                    Button { feel.show(one.buzz) } label: {
                        VStack(alignment: .leading, spacing: 2) {
                            Text(one.name).font(.headline).foregroundStyle(.white)
                            Text(one.meaning).font(.subheadline).foregroundStyle(Look.dim)
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding()
                        .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
                    }
                    .buttonStyle(.plain)
                }
            }
            .padding()
        }
        .background(Look.paper)
        .onDisappear { pour?.cancel() }
    }
}
