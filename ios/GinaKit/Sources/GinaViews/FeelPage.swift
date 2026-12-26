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
        (.near, "Tick", "Getting close. They come faster and harder."),
        (.enough, "Stop", "Enough: the coffee is in, or the water."),
        (.next, "Go on", "Pour now, or the recipe's next step."),
        (.clockStarts, "Clock", "The water was noticed: the clock runs."),
        (.windowOpens, "Hurry", "1:45: the water should soon be in."),
        (.timeIsUp, "Late", "2:00: it should be in now."),
        (.done, "Done", "The brew is finished."),
        (.over, "Too much", "Past the target."),
        (.back, "Back", "That was no pour: the clock is off again."),
        (.lost, "Lost", "No weight any more: look at the screen."),
    ]

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                HStack {
                    Text("WHAT YOU FEEL").font(.title.weight(.bold)).foregroundStyle(.white)
                    Spacer()
                    Button("Close") { dismiss() }.frame(minHeight: 44).foregroundStyle(Look.coffee)
                }
                .buttonStyle(.plain)
                Text("Brew on the kitchen display or here, and hold the phone in the hand without the kettle. "
                     + "It is felt while this app is on the screen, not behind another or locked.")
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
