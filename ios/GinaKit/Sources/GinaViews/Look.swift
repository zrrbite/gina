import GinaKit
import SwiftUI
import Wrist

/// The app's colours and its few shared pieces: dark, large and few, to be
/// read across a kitchen and pressed with floury fingers.
enum Look {
    static let paper = Color(red: 0.07, green: 0.06, blue: 0.05)
    static let card = Color(red: 0.15, green: 0.13, blue: 0.11)
    static let coffee = Color(red: 0.86, green: 0.62, blue: 0.35)
    static let done = Color(red: 0.95, green: 0.36, blue: 0.30)
    static let under = Color(red: 0.97, green: 0.80, blue: 0.30)
    static let on = Color(red: 0.42, green: 0.82, blue: 0.45)
    static let time = Color(red: 0.53, green: 0.69, blue: 0.87)
    static let dim = Color(white: 0.62)
    /// A button on a card, and the line and rings of the steps ahead.
    static let raised = Color(red: 0.23, green: 0.20, blue: 0.17)
    static let thread = Color(red: 0.29, green: 0.26, blue: 0.23)
    static let ring = Color(red: 0.42, green: 0.38, blue: 0.35)
}

/// A name, a value, and - and + to change it.
struct SetRow: View {
    let name: String
    let value: String
    /// Behind - and +: on a card, Look.raised.
    var fill = Look.card
    let change: (Int) -> Void

    var body: some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 2) {
                Text(name).font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
                Text(value).font(.title2.weight(.semibold).monospacedDigit()).foregroundStyle(.white)
            }
            Spacer()
            press("minus", "Less \(name.lowercased())", -1)
            press("plus", "More \(name.lowercased())", 1)
        }
        .padding(.vertical, 6)
    }

    private func press(_ symbol: String, _ label: String, _ direction: Int) -> some View {
        Button { change(direction) } label: {
            Image(systemName: symbol)
                .font(.title2.weight(.bold))
                .frame(width: 56, height: 48)
                .background(fill, in: RoundedRectangle(cornerRadius: 12))
                .foregroundStyle(Look.coffee)
        }
        .buttonStyle(.plain)
        .buttonRepeatBehavior(.enabled)
        .accessibilityLabel(label)
    }
}

/// The time to have the water in, going by under the water's own bar, which
/// has the same length: whichever is behind is seen at a glance. Its last
/// part, green, is when the pour should end.
struct ChaseBar: View {
    let chase: Chase

    var body: some View {
        GeometryReader { box in
            let w = box.size.width
            ZStack(alignment: .leading) {
                Capsule().fill(Look.paper)
                Rectangle().fill(Look.on.opacity(0.35))
                    .frame(width: w * (1 - chase.windowStart))
                    .offset(x: w * chase.windowStart)
                Rectangle().fill(colour).frame(width: w * chase.gone)
            }
            .clipShape(Capsule())
        }
        .frame(height: 6)
        .accessibilityElement()
        .accessibilityLabel("Time to pour")
        .accessibilityValue(chase.text)
    }

    var colour: Color {
        switch chase.pace {
        case .late: Look.done
        case .onTime: Look.on
        case .early: chase.isOver ? Look.under : Look.time
        }
    }
}

/// The recipe: the grams large, an ingredient a line.
struct Recipe: View {
    let parts: [Part]

    var body: some View {
        Grid(alignment: .leadingFirstTextBaseline, horizontalSpacing: 12, verticalSpacing: 4) {
            ForEach(parts) { part in
                GridRow {
                    Text("\(part.grams) g")
                        .font(.system(size: 40, weight: .bold, design: .rounded).monospacedDigit())
                        .foregroundStyle(.white)
                        .gridColumnAlignment(.trailing)
                    Text(part.name).font(.title3).foregroundStyle(Look.dim)
                }
            }
        }
        .frame(maxWidth: .infinity)
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }
}

/// The recipe in two columns, or all in one row once it has been weighed.
struct SmallRecipe: View {
    let parts: [Part]
    let isWeighed: Bool

    var body: some View {
        LazyVGrid(columns: Array(repeating: GridItem(.flexible(), alignment: .leading), count: isWeighed ? 4 : 2),
                  alignment: .leading, spacing: 8) {
            ForEach(parts) { part in
                VStack(alignment: .leading, spacing: 0) {
                    Text("\(part.grams) g")
                        .font(.system(size: isWeighed ? 20 : 34, weight: .bold, design: .rounded).monospacedDigit())
                        .foregroundStyle(.white)
                    Text(part.name).font(isWeighed ? .caption : .subheadline).foregroundStyle(Look.dim)
                }
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                .accessibilityElement(children: .combine)
            }
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 12)
        .background(Look.card, in: RoundedRectangle(cornerRadius: isWeighed ? 14 : 18))
    }
}

struct WideButton: View {
    let title: String
    var detail = ""
    var strong = false
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack {
                Text(title).font(.headline)
                Spacer()
                Text(detail).font(.subheadline).opacity(0.75)
            }
            .padding(.horizontal, 16)
            .frame(minHeight: 52)
            .background(strong ? Look.coffee : Look.card, in: RoundedRectangle(cornerRadius: 14))
            .foregroundStyle(strong ? .black : .white)
        }
        .buttonStyle(.plain)
    }
}

/// One of a few buttons side by side.
struct Tile: View {
    let title: String
    let detail: String
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            VStack(spacing: 2) {
                Text(title).font(.subheadline.weight(.bold)).foregroundStyle(.white)
                Text(detail).font(.footnote).foregroundStyle(Look.dim)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            .padding(.horizontal, 8)
            .frame(maxWidth: .infinity, minHeight: 56)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
        }
        .buttonStyle(.plain)
        .accessibilityElement(children: .combine)
    }
}

/// What went wrong, until it is read.
struct TroubleNote: View {
    @ObservedObject var book: TimerBook

    var body: some View {
        if let trouble = book.trouble {
            HStack(alignment: .top) {
                Text(trouble).font(.subheadline.weight(.medium))
                Spacer()
                Button { book.trouble = nil } label: { Image(systemName: "xmark") }
                    .buttonStyle(.plain)
                    .accessibilityLabel("Close")
            }
            .padding()
            .foregroundStyle(.white)
            .background(Look.done.opacity(0.8), in: RoundedRectangle(cornerRadius: 14))
        }
    }
}
