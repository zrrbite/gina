import SwiftUI
import Wrist

/// The watch's colours and few shared pieces: the phone's, on black, as a
/// watch's screens are.
enum WristLook {
    static let card = Color(red: 0.17, green: 0.15, blue: 0.13)
    static let coffee = Color(red: 0.86, green: 0.62, blue: 0.35)
    static let under = Color(red: 0.97, green: 0.80, blue: 0.30)
    static let on = Color(red: 0.42, green: 0.82, blue: 0.45)
    static let over = Color(red: 0.95, green: 0.36, blue: 0.30)
    static let time = Color(red: 0.53, green: 0.69, blue: 0.87)
    static let dim = Color(white: 0.65)
}

/// A size of its own, that still follows the text size set on the watch.
private struct Words: ViewModifier {
    @ScaledMetric private var size: Double
    let weight: Font.Weight

    init(size: Double, weight: Font.Weight) {
        _size = ScaledMetric(wrappedValue: size)
        self.weight = weight
    }

    func body(content: Content) -> some View {
        content.font(.system(size: size, weight: weight, design: .rounded).monospacedDigit())
    }
}

extension View {
    func words(_ size: Double, _ weight: Font.Weight = .medium) -> some View {
        modifier(Words(size: size, weight: weight))
    }

    func card() -> some View {
        padding(10)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(WristLook.card, in: RoundedRectangle(cornerRadius: 16))
    }
}

/// Fills from the top. From `zone` on, its track is green.
struct Ring: View {
    let part: Double
    let colour: Color
    var zone: Double?
    var width = 9.0

    var body: some View {
        ZStack {
            arc(0, 1, Color.white.opacity(0.15))
            if let zone { arc(zone, 1, WristLook.on.opacity(0.4)) }
            arc(0, part, colour)
        }
        .rotationEffect(.degrees(-90))
    }

    private func arc(_ from: Double, _ to: Double, _ colour: Color) -> some View {
        Circle().inset(by: width / 2).trim(from: from, to: to).stroke(colour, lineWidth: width)
    }
}

/// A name and a detail, the width of the screen.
struct WristButton: View {
    let title: String
    var detail = ""
    var strong = false
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 4) {
                Text(title).words(15, .semibold).minimumScaleFactor(0.7)
                Spacer(minLength: 2)
                Text(detail).words(12).opacity(0.75).fixedSize()
            }
            .lineLimit(1)
            .padding(.horizontal, 12)
            .frame(maxWidth: .infinity, minHeight: 42)
            .background(strong ? WristLook.coffee : WristLook.card, in: RoundedRectangle(cornerRadius: 14))
            .foregroundStyle(strong ? .black : .white)
        }
        .buttonStyle(.plain)
    }
}

/// What went wrong, until it is tapped away.
struct WristTrouble: View {
    let text: String
    let close: () -> Void

    var body: some View {
        Button(action: close) {
            Text(text).words(13).foregroundStyle(.white).multilineTextAlignment(.leading)
                .padding(10)
                .frame(maxWidth: .infinity, alignment: .leading)
                .background(WristLook.over.opacity(0.75), in: RoundedRectangle(cornerRadius: 14))
        }
        .buttonStyle(.plain)
        .accessibilityHint("Closes")
    }
}

/// How much of a timer has gone.
func gone(_ startedAt: Date, _ endsAt: Date, at now: Date) -> Double {
    let whole = endsAt.timeIntervalSince(startedAt)
    return whole > 0 ? min(max(now.timeIntervalSince(startedAt) / whole, 0), 1) : 1
}
