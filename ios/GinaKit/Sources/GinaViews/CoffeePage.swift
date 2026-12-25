import GinaKit
import SwiftUI
import Wrist

/// A brew on the Gina: the coffee weighed, then the water against its target,
/// with the console's yellow, green and red. While the kitchen display has
/// her, its brew is shown instead.
public struct CoffeePage: View {
    @ObservedObject var coffee: Coffee
    @ObservedObject var log: BrewLog
    @ObservedObject var display: KitchenDisplay
    @State private var showsLog = false

    public init(coffee: Coffee, log: BrewLog, display: KitchenDisplay) {
        self.coffee = coffee
        self.log = log
        self.display = display
    }

    /// The kitchen's brew, when the phone has none of its own on.
    private var kitchens: KitchenBrew? {
        coffee.link == .idle && coffee.look.phase != .brewing ? display.brew : nil
    }

    private var look: CoffeeLook { kitchens?.look ?? coffee.look }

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
            case .idle where kitchens != nil:
                reading
                if let brew = kitchens, look.phase == .ready || look.phase == .brewing { kitchenStep(brew) }
                Text("On the kitchen display: she takes one connection at a time, so brew there and watch here.")
                    .font(.footnote).foregroundStyle(Look.dim)
                if let battery = look.batteryText {
                    Text("Her " + battery).font(.footnote).foregroundStyle(look.batteryIsLow ? Look.done : Look.dim)
                }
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
                if display.brew != nil {
                    Text("The kitchen display has her now. Cancel to watch its brew here.")
                        .font(.subheadline).foregroundStyle(Look.dim)
                }
                WideButton(title: "CANCEL") { coffee.letGo() }
            case .connected:
                reading
                if look.phase == .ready || look.phase == .brewing { stepAtHand }
                buttons
            }
            if kitchens == nil, look.phase != .brewing {
                recipe
                if coffee.profile == nil { sizes }
            }
            if coffee.link == .connected {
                WideButton(title: "LET GO OF THE GINA", detail: look.batteryIsLow ? "" : look.batteryText ?? "") {
                    coffee.letGo()
                }
                if look.batteryIsLow, let battery = look.batteryText {
                    Text("Her " + battery).font(.subheadline).foregroundStyle(Look.done)
                }
            }
            if look.phase != .brewing {
                WideButton(title: "BREWS", detail: log.count.brews > 0 ? "\(log.count.brews)" : "none yet") {
                    showsLog = true
                }
            }
        }
        .padding()
        // Felt, not heard: the eyes are on the kettle.
        .sensoryFeedback(.impact(weight: .heavy), trigger: look.step) { _, new in new > 0 && look.phase == .brewing }
        .sensoryFeedback(.success, trigger: look.zone) { _, new in new == .on && look.phase == .brewing }
        .sheet(isPresented: $showsLog) { BrewLogPage(log: log) }
        // Only while this page is up: it asks twice a second.
        .task(id: display.isOn) { if display.isOn { await display.followBrew() } }
    }

    private var isWatering: Bool { look.phase == .brewing || look.phase == .done || look.phase == .ready }

    private var reading: some View {
        VStack(spacing: 6) {
            if let kitchens {
                Text(["IN THE KITCHEN", kitchens.profile].compactMap { $0 }.joined(separator: " · "))
                    .font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
            }
            Text(headline).font(.headline).foregroundStyle(Look.dim).multilineTextAlignment(.center)
            Text(grams(isWatering ? look.waterG : look.netG))
                .font(.system(size: 88, weight: .bold, design: .rounded).monospacedDigit())
                .foregroundStyle(colour)
                .lineLimit(1)
                .minimumScaleFactor(0.5)
            if isWatering {
                ProgressView(value: min(max(look.waterG / look.targetG, 0), 1)).tint(colour)
                if let chase = look.chase { ChaseBar(chase: chase) }
                HStack(alignment: .firstTextBaseline) {
                    Text("of \(Int(look.targetG)) g water").foregroundStyle(Look.dim)
                    Spacer()
                    Text(brewClock(look.elapsedS))
                        .font(.system(size: 44, weight: .bold, design: .rounded).monospacedDigit())
                        .foregroundStyle(.white)
                }
                HStack(alignment: .firstTextBaseline) {
                    Text(details).foregroundStyle(Look.dim)
                    Spacer()
                    if let chase = look.chase {
                        Text(chase.text).monospacedDigit().foregroundStyle(ChaseBar(chase: chase).colour)
                    }
                }
                .font(.subheadline)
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
            WideButton(title: "STOP", strong: coffee.profile == nil) { coffee.stop() }
        case .done:
            WideButton(title: "NEW BREW", detail: "tares", strong: true) { coffee.tare() }
        }
    }

    /// What to do now, large, and what comes after.
    @ViewBuilder private var stepAtHand: some View {
        if let profile = coffee.profile, look.step < profile.steps.count {
            stepCard(of: profile.steps.count, now: profile.steps[look.step],
                     then: look.step + 1 < profile.steps.count ? profile.steps[look.step + 1] : nil)
            if look.waitsForTap {
                WideButton(title: "DONE", detail: "next step", strong: true) { coffee.confirmStep() }
            }
        }
    }

    @ViewBuilder private func kitchenStep(_ brew: KitchenBrew) -> some View {
        if let now = brew.now { stepCard(of: brew.steps, now: now, then: brew.then) }
    }

    private func stepCard(of count: Int, now: String, then: String?) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text("STEP \(look.step + 1) OF \(count)").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
            Text(now).font(.title2.weight(.bold)).foregroundStyle(.white)
            if let then { Text("Then: \(then)").font(.subheadline).foregroundStyle(Look.dim) }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    private var recipe: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("RECIPE").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
            Menu {
                Button("Free brew") { coffee.profile = nil }
                ForEach(Coffee.profiles) { profile in
                    Button(profile.name) { coffee.profile = profile }
                }
            } label: {
                HStack {
                    Text(coffee.profile?.name ?? "Free brew").font(.headline)
                    Spacer()
                    Image(systemName: "chevron.up.chevron.down").foregroundStyle(Look.dim)
                }
                .padding()
                .frame(maxWidth: .infinity, minHeight: 48)
                .foregroundStyle(.white)
                .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
            }
            .buttonStyle(.plain)
            if let profile = coffee.profile, look.phase != .ready {
                ForEach(Array(profile.steps.enumerated()), id: \.offset) { i, step in
                    Text("\(i + 1). \(step)").font(.subheadline).foregroundStyle(Look.dim)
                }
            }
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
            kitchens == nil && coffee.profile == nil && coffee.size == Coffee.sizes.count - 1
                ? "Put the coffee in"
                : "Put \(number(look.doseRange.lowerBound))–\(number(look.doseRange.upperBound)) g of coffee in"
        case .ready: "Pour: the clock starts with the water"
        case .brewing: "Brewing"
        case .done: look.isAbandoned ? "Ended: nobody came back" : "Done"
        }
    }

    private var details: String {
        let dose = look.doseG.map { "\(grams($0)) coffee" } ?? "coffee not weighed"
        return dose + (look.pouredS.map { " · all water in at \(brewClock($0))" } ?? "")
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
}
