import SwiftUI
import Wrist
#if os(watchOS)
import WatchKit
#endif

/// A new timer: the crown, or - and +, picks the time.
public struct NewTimerPage: View {
    @Binding var minutes: Int
    @Binding var name: String
    let start: () -> Void
    @State private var crown: Double

    public init(minutes: Binding<Int>, name: Binding<String>, start: @escaping () -> Void = {}) {
        _minutes = minutes
        _name = name
        self.start = start
        _crown = State(initialValue: Double(WristTime.stop(minutes.wrappedValue)))
    }

    public var body: some View {
        VStack(spacing: 8) {
            Spacer(minLength: 0)
            HStack(spacing: 4) {
                press("minus", "Less", -1)
                VStack(spacing: -2) {
                    Text(number).words(32, .bold).foregroundStyle(.white)
                    Text(minutes < 60 ? "min" : "hours").words(13).foregroundStyle(WristLook.dim)
                }
                .lineLimit(1)
                .minimumScaleFactor(0.6)
                .frame(maxWidth: .infinity)
                .accessibilityElement()
                .accessibilityLabel(WristTime.length(minutes))
                press("plus", "More", 1)
            }
            Spacer(minLength: 0)
            naming
            WristButton(title: "START", detail: WristTime.length(minutes), strong: true, action: start)
        }
        .crown($crown, through: WristTime.choices.count - 1)
        .onChange(of: crown) { _, now in minutes = WristTime.choices[WristTime.clamp(Int(now.rounded()))] }
    }

    private var number: String { minutes < 60 ? "\(minutes)" : String(format: "%d:%02d", minutes / 60, minutes % 60) }

    @ViewBuilder private var naming: some View {
        let label = Text(name.isEmpty ? "Name it" : name.uppercased()).words(14, .semibold)
            .foregroundStyle(name.isEmpty ? WristLook.dim : .white).lineLimit(1)
        #if os(watchOS)
        TextFieldLink(prompt: Text("Name")) { label } onSubmit: { name = $0 }
            .buttonStyle(.plain)
            .frame(maxWidth: .infinity, minHeight: 28)
        #else
        label.frame(maxWidth: .infinity, minHeight: 28)
        #endif
    }

    private func press(_ symbol: String, _ label: String, _ by: Int) -> some View {
        Button {
            crown = Double(WristTime.clamp(Int(crown.rounded()) + by))
            #if os(watchOS)
            WKInterfaceDevice.current().play(.click) // as a stop of the crown
            #endif
        } label: {
            Image(systemName: symbol).words(16, .bold).foregroundStyle(WristLook.coffee)
                .frame(width: 38, height: 38)
                .background(WristLook.card, in: Circle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(label)
    }
}

private extension View {
    @ViewBuilder func crown(_ value: Binding<Double>, through last: Int) -> some View {
        #if os(watchOS)
        focusable().digitalCrownRotation(value, from: 0, through: Double(last), by: 1, sensitivity: .medium,
                                         isContinuous: false, isHapticFeedbackEnabled: true)
        #else
        self
        #endif
    }
}
