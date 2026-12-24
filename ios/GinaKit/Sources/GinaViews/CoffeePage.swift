import GinaKit
import SwiftUI

/// A brew on the Gina: the coffee weighed, then the water against its target,
/// with the console's yellow, green and red.
public struct CoffeePage: View {
    @ObservedObject var coffee: Coffee

    public init(coffee: Coffee) { self.coffee = coffee }

    private var look: CoffeeLook { coffee.look }

    public var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if let note = coffee.note {
                Text(note)
                    .font(.subheadline.weight(.medium))
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding()
                    .foregroundStyle(.white)
                    .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
            }
            switch coffee.link {
            case .idle:
                if look.phase == .brewing || look.phase == .done { reading }
                WideButton(title: "CONNECT TO THE GINA", strong: true) { coffee.connect() }
            case .searching:
                if look.phase == .brewing { reading }
                HStack(spacing: 12) {
                    ProgressView().tint(Look.coffee)
                    Text("Looking for the Gina").foregroundStyle(.white)
                }
                .padding()
                WideButton(title: "CANCEL") { coffee.letGo() }
            case .connected:
                reading
                buttons
            }
            if look.phase != .brewing { sizes }
            if coffee.link == .connected {
                WideButton(title: "LET GO OF THE GINA", detail: look.battery.map { "battery \($0) %" } ?? "") {
                    coffee.letGo()
                }
            }
        }
        .padding()
    }

    private var isWatering: Bool { look.phase == .brewing || look.phase == .done || look.phase == .ready }

    private var reading: some View {
        VStack(spacing: 6) {
            Text(headline).font(.headline).foregroundStyle(Look.dim).multilineTextAlignment(.center)
            Text(grams(isWatering ? look.waterG : look.netG))
                .font(.system(size: 88, weight: .bold, design: .rounded).monospacedDigit())
                .foregroundStyle(colour)
                .lineLimit(1)
                .minimumScaleFactor(0.5)
            if isWatering {
                ProgressView(value: min(max(look.waterG / look.targetG, 0), 1)).tint(colour)
                HStack(alignment: .firstTextBaseline) {
                    Text("of \(Int(look.targetG)) g water").foregroundStyle(Look.dim)
                    Spacer()
                    Text(clock(look.elapsedS))
                        .font(.system(size: 44, weight: .bold, design: .rounded).monospacedDigit())
                        .foregroundStyle(.white)
                }
                Text(details).font(.subheadline).foregroundStyle(Look.dim)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
        }
        .frame(maxWidth: .infinity)
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    @ViewBuilder private var buttons: some View {
        switch look.phase {
        case .noReading:
            EmptyView()
        case .weighingCoffee:
            WideButton(title: "THE COFFEE'S IN", detail: "then pour", strong: true) { coffee.coffeeIsIn() }
            WideButton(title: "TARE") { coffee.tare() }
        case .ready:
            WideButton(title: "START OVER", detail: "tares") { coffee.tare() }
        case .brewing:
            WideButton(title: "STOP", strong: true) { coffee.stop() }
        case .done:
            WideButton(title: "NEW BREW", detail: "tares", strong: true) { coffee.tare() }
        }
    }

    private var sizes: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("WATER").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
            HStack(spacing: 6) {
                ForEach(Coffee.sizes) { size in
                    let isChosen = size.id == coffee.size
                    Button { coffee.size = size.id } label: {
                        Text(size.name)
                            .font(.subheadline.weight(.semibold))
                            .lineLimit(1)
                            .minimumScaleFactor(0.7)
                            .frame(maxWidth: .infinity, minHeight: 48)
                            .background(isChosen ? Look.coffee : Look.card, in: RoundedRectangle(cornerRadius: 12))
                            .foregroundStyle(isChosen ? .black : .white)
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(isChosen ? .isSelected : [])
                }
            }
        }
    }

    private var headline: String {
        switch look.phase {
        case .noReading: "Waiting for a reading"
        case .weighingCoffee:
            coffee.size == Coffee.sizes.count - 1
                ? "Put the coffee in"
                : "Put \(number(look.doseRange.lowerBound))–\(number(look.doseRange.upperBound)) g of coffee in"
        case .ready: "Pour: the clock starts with the water"
        case .brewing: "Brewing"
        case .done: look.isAbandoned ? "Ended: nobody came back" : "Done"
        }
    }

    private var details: String {
        let dose = look.doseG.map { "\(grams($0)) coffee" } ?? "coffee not weighed"
        return dose + (look.pouredS.map { " · all water in at \(clock($0))" } ?? "")
    }

    private var colour: Color {
        guard look.phase == .brewing || look.phase == .done else { return .white }
        return switch look.zone {
        case .under: Look.under
        case .on: Look.on
        case .over: Look.done
        }
    }

    private func grams(_ g: Double) -> String {
        let text = String(format: "%.1f", g)
        return (text == "-0.0" ? "0.0" : text) + " g"
    }

    private func number(_ g: Double) -> String { g == g.rounded() ? "\(Int(g))" : String(format: "%.1f", g) }

    private func clock(_ s: Double) -> String { String(format: "%d:%02d", Int(s) / 60, Int(s) % 60) }
}
