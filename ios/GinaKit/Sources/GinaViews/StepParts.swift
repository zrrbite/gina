import GinaKit
import SwiftUI

/// A step's place on the line: its number, or a tick once it is behind.
struct StepMark: View {
    /// nil: an empty ring, or a full one for the step it has come to.
    let number: Int?
    let place: BakeLine.Place

    var body: some View {
        Group {
            switch place {
            case .done, .over: Image(systemName: "checkmark")
            case .skipped: Image(systemName: "minus")
            case .paused: Image(systemName: "pause.fill")
            default: Text(number.map(String.init) ?? "")
            }
        }
        .font(.callout.weight(.bold))
        .foregroundStyle(isNow ? .black : isBehind ? Look.coffee : Look.dim)
        .frame(width: 34, height: 34)
        .background(isNow ? Look.coffee : Look.paper, in: Circle())
        .overlay(Circle().strokeBorder(isNow || isBehind ? Look.coffee : Look.ring, lineWidth: 2))
    }

    private var isBehind: Bool { place == .done || place == .skipped }
    private var isNow: Bool {
        switch place {
        case .running, .paused, .ready, .over: true
        default: false
        }
    }
}

/// How much of a step's time has gone.
struct StepBar: View {
    let gone: Double

    var body: some View {
        GeometryReader { box in
            ZStack(alignment: .leading) {
                Capsule().fill(Look.paper)
                Rectangle().fill(Look.coffee).frame(width: box.size.width * min(1, max(0, gone)))
            }
            .clipShape(Capsule())
        }
        .frame(height: 8)
        .accessibilityHidden(true)
    }
}

/// The folds: a dot each, and an empty one for the fold under way.
struct FoldDots: View {
    let done: Int
    let isFolding: Bool

    var body: some View {
        if done > 0 {
            HStack(spacing: 7) {
                // More than a bake has; a miscount shouldn't push the words away.
                ForEach(0..<min(done, 8), id: \.self) { _ in Circle().fill(Look.coffee).frame(width: 12, height: 12) }
                if isFolding { Circle().strokeBorder(Look.coffee, lineWidth: 2).frame(width: 12, height: 12) }
                Text(Self.words(done)).font(.footnote).foregroundStyle(Look.dim)
            }
            .accessibilityElement(children: .combine)
        }
    }

    static func words(_ folds: Int) -> String { folds == 1 ? "1 fold done" : "\(folds) folds done" }
}

struct StepButton: View {
    let title: String
    let strong: Bool
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text(title)
                .font(.headline)
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                .padding(.horizontal, 6)
                .frame(maxWidth: .infinity, minHeight: 52)
                .foregroundStyle(strong ? .black : .white)
                .background(strong ? Look.coffee : Look.raised, in: RoundedRectangle(cornerRadius: 14))
        }
        .buttonStyle(.plain)
    }
}
