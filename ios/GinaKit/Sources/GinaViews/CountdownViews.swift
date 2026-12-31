import GinaKit
import SwiftUI

/// A timer's words outside the app, where only the screens are at hand.
public enum CountdownWords {
    /// Over the countdown: a step of the bake says what is waited for.
    public static func wait(_ title: String) -> String { StepWords.wait(title) }
    /// Once it rang, for a step of the bake: "Time for coil fold 2". nil: any other timer.
    public static func due(_ title: String) -> String? { StepWords.isStep(title) || StepWords.isLeg(title) ? StepWords.due(title) : nil }
}

/// A running timer outside the app: on the lock screen, or small, on the watch.
public struct CountdownRow: View {
    let title: String
    let starts: Date
    let ends: Date
    let isSmall: Bool

    public init(title: String, starts: Date, ends: Date, isSmall: Bool = false) {
        self.title = title
        self.starts = starts
        self.ends = ends
        self.isSmall = isSmall
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: isSmall ? 2 : 8) {
            HStack(alignment: .firstTextBaseline) {
                Text(title).font(isSmall ? .caption.weight(.semibold) : .headline).lineLimit(1)
                Spacer()
                if !isSmall {
                    Text("ends \(ends, format: .dateTime.hour().minute())")
                        .font(.subheadline).foregroundStyle(Look.dim)
                }
            }
            CountdownClock(starts: starts, ends: ends)
                .font(.system(size: isSmall ? 30 : 44, weight: .bold, design: .rounded))
                .foregroundStyle(Look.coffee)
                .lineLimit(1)
                .minimumScaleFactor(0.6)
            if !isSmall {
                ProgressView(timerInterval: starts...max(starts, ends), countsDown: true) {
                    EmptyView()
                } currentValueLabel: {
                    EmptyView()
                }
                .tint(Look.coffee)
            }
        }
        .foregroundStyle(.white)
        .padding(isSmall ? 8 : 16)
    }
}

/// The time left, counted by the system: nothing of ours has to be awake.
public struct CountdownClock: View {
    let starts: Date
    let ends: Date

    public init(starts: Date, ends: Date) {
        self.starts = starts
        self.ends = ends
    }

    public var body: some View {
        Text(timerInterval: starts...max(starts, ends), countsDown: true).monospacedDigit()
    }
}
