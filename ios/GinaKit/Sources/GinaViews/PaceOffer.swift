import GinaKit
import SwiftUI

/// When a step will be over in a box that is too cold or too warm, for the
/// alarm to be moved there or left where it is. It never moves by itself.
struct PaceOffer: View {
    let pace: BoxPace
    let timer: KitchenTimer
    let isBusy: Bool
    let move: (Int) -> Void
    /// What it was when the alarm was kept.
    @State private var kept: Int?

    var body: some View {
        if pace.isNews(after: kept) {
            VStack(alignment: .leading, spacing: 10) {
                (Text("At this temperature, ready at ") + Text(clock(pace.readyAt)).fontWeight(.bold).foregroundStyle(colour))
                    .lineLimit(1)
                    .minimumScaleFactor(0.7)
                HStack(spacing: 10) {
                    StepButton(title: "KEEP \(clock(timer.endsAt))", strong: false) { kept = pace.moreMinutes }
                    StepButton(title: "MOVE TO \(clock(pace.readyAt))", strong: true) { move(pace.moreMinutes) }
                        .disabled(isBusy)
                }
                .lineLimit(1)
                .minimumScaleFactor(0.7)
            }
        }
    }

    private var colour: Color {
        switch pace.box {
        case .cold: Look.time
        case .right: Look.on
        case .warm: Look.done
        }
    }

    private func clock(_ at: Date) -> String { at.formatted(date: .omitted, time: .shortened) }
}
