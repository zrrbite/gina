import GinaKit
import SwiftUI

/// The app's colours and its few shared pieces: dark, large and few, to be
/// read across a kitchen and pressed with floury fingers.
enum Look {
    static let paper = Color(red: 0.07, green: 0.06, blue: 0.05)
    static let card = Color(red: 0.15, green: 0.13, blue: 0.11)
    static let coffee = Color(red: 0.86, green: 0.62, blue: 0.35)
    static let done = Color(red: 0.95, green: 0.36, blue: 0.30)
    static let under = Color(red: 0.97, green: 0.80, blue: 0.30)
    static let on = Color(red: 0.42, green: 0.82, blue: 0.45)
    static let dim = Color(white: 0.62)
}

/// A name, a value, and - and + to change it.
struct SetRow: View {
    let name: String
    let value: String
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
                .background(Look.card, in: RoundedRectangle(cornerRadius: 12))
                .foregroundStyle(Look.coffee)
        }
        .buttonStyle(.plain)
        .buttonRepeatBehavior(.enabled)
        .accessibilityLabel(label)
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
