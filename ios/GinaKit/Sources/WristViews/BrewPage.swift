import SwiftUI
import Wrist

extension WristBrew {
    var colour: Color {
        switch zone {
        case .under: WristLook.under
        case .on: WristLook.on
        case .over: WristLook.over
        }
    }

    /// What is left to pour, or that it is there.
    var headline: String {
        switch zone {
        case .under: "\(leftG) g"
        case .on: "OK"
        case .over: "+\(Int((grams - targetG).rounded())) g"
        }
    }
}

private extension String {
    /// "by 1:15" stays on one line.
    var unbroken: String { replacingOccurrences(of: " by ", with: " by\u{00a0}") }
}

extension Chase {
    var colour: Color {
        switch pace {
        case .late: WristLook.over
        case .onTime: WristLook.on
        case .early: isOver ? WristLook.under : WristLook.time
        }
    }
}

/// The brew under way, a screen high: two rings that race, the water outside,
/// the time inside. Both fill, so the shorter one is behind. The time's last
/// stretch, green, is when the water should be in.
public struct BrewPage: View {
    let brew: WristBrew
    let now: Date

    public init(brew: WristBrew, now: Date) {
        self.brew = brew
        self.now = now
    }

    public var body: some View {
        Group {
            switch brew.phase {
            case .coffee: coffee
            case .ready, .brewing: dial
            case .done: done
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .opacity(brew.isOld(at: now) ? 0.4 : 1)
    }

    private var coffee: some View {
        let isIn = brew.grams >= brew.doseMinG && brew.grams <= brew.doseMaxG
        let isOver = brew.grams > brew.doseMaxG
        return VStack(spacing: 0) {
            Text(isIn ? "COFFEE ADDED" : "ADD THE COFFEE").words(12, .semibold).foregroundStyle(WristLook.dim)
            Text(String(format: "%.1f g", brew.grams)).words(40, .bold)
                .foregroundStyle(isIn ? WristLook.on : isOver ? WristLook.over : .white)
            Text("\(number(brew.doseMinG))–\(number(brew.doseMaxG)) g").words(16).foregroundStyle(WristLook.dim)
            Text("for \(Int(brew.targetG)) g of water").words(12).foregroundStyle(WristLook.dim)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.6)
    }

    private var dial: some View {
        let chase = brew.chase(at: now)
        return VStack(spacing: 2) {
            // The words are sized by the rings, which a step's line makes smaller.
            GeometryReader { box in
                let across = min(box.size.width, box.size.height)
                let room = max(across - 44, 0) * 0.8
                let isTight = room < 60 // a small watch, and a step of two lines
                ZStack {
                    Ring(part: brew.pouredPart, colour: brew.colour)
                    if let chase { Ring(part: chase.gone, colour: chase.colour, zone: chase.windowStart).padding(13) }
                    VStack(spacing: 0) {
                        // "144 g" just fits, so the size stays as the grams run out.
                        Text(brew.headline)
                            .font(.system(size: min(room / (isTight ? 3.2 : 2.8), 40), weight: .bold, design: .rounded).monospacedDigit())
                            .foregroundStyle(brew.colour)
                        Text(brewClock(brew.elapsed(at: now))).words(isTight ? 15 : 18, .bold).foregroundStyle(.white)
                        // Without room for it, the ring alone tells the time left.
                        if let chase, !chase.text.isEmpty, !isTight {
                            Text(chase.text).words(12).foregroundStyle(chase.colour)
                        }
                    }
                    .lineLimit(1)
                    .minimumScaleFactor(0.5)
                    .frame(width: room)
                }
                .frame(width: across, height: across)
                .position(x: box.size.width / 2, y: box.size.height / 2)
            }
            .padding(3)
            if let step = brew.now {
                Text(step.unbroken).words(13, .semibold).foregroundStyle(.white).multilineTextAlignment(.center)
                    .lineLimit(2).minimumScaleFactor(0.8)
                    .padding(.bottom, 5)
            }
        }
    }

    /// How it went, in the order it matters.
    private var done: some View {
        let chase = brew.chase(at: now)
        return VStack(spacing: 4) {
            Image(systemName: "cup.and.saucer.fill").words(22).foregroundStyle(WristLook.coffee)
            Text("\(Int(brew.grams.rounded())) g").words(32, .bold).foregroundStyle(brew.colour)
            if let poured = brew.pouredS {
                Text("all in at \(brewClock(poured))").words(14).foregroundStyle(.white)
                if let chase, !chase.text.isEmpty {
                    Text(chase.text.uppercased()).words(14, .bold).foregroundStyle(chase.colour)
                }
            }
            Text("done in \(brewClock(brew.elapsedS))").words(13).foregroundStyle(WristLook.dim)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
    }

    private func number(_ g: Double) -> String { g == g.rounded() ? "\(Int(g))" : String(format: "%.1f", g) }
}

/// Below the rings, with a turn of the crown: the recipe and the rest.
public struct BrewDetails: View {
    let brew: WristBrew

    public init(brew: WristBrew) { self.brew = brew }

    public var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            if let now = brew.now, let step = brew.step, brew.isOn {
                VStack(alignment: .leading, spacing: 2) {
                    Text("STEP \(step + 1)" + (brew.steps.map { " OF \($0)" } ?? ""))
                        .words(11, .semibold).foregroundStyle(WristLook.dim)
                    Text(now.unbroken).words(16, .bold).foregroundStyle(.white)
                    if let then = brew.then { Text("Then: \(then.unbroken)").words(13).foregroundStyle(WristLook.dim) }
                }
                .card()
            }
            row("Recipe", brew.profile ?? "Free brew")
            row("Water", "\(Int(brew.grams.rounded())) of \(Int(brew.targetG)) g", if: brew.phase != .coffee)
            row("Coffee", brew.doseG.map { String(format: "%.1f g", $0) } ?? "not weighed", if: brew.phase != .coffee)
            row("Gina's battery", brew.battery.map { "\($0) %" } ?? "", if: brew.battery != nil)
        }
        .padding(.bottom, 12)
    }

    @ViewBuilder private func row(_ name: String, _ value: String, if shows: Bool = true) -> some View {
        if shows {
            HStack(spacing: 6) {
                Text(name).words(13).foregroundStyle(WristLook.dim)
                Spacer(minLength: 2)
                Text(value).words(14, .semibold).foregroundStyle(.white)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            .padding(.horizontal, 4)
        }
    }
}

/// Why there is no brew to see.
public struct NoBrewPage: View {
    let note: String?

    public init(note: String?) { self.note = note }

    public var body: some View {
        VStack(spacing: 8) {
            Image(systemName: "cup.and.saucer").words(30).foregroundStyle(WristLook.dim)
            Text(note ?? "No brew in progress. It appears here when you add coffee to the Gina.")
                .words(13).foregroundStyle(WristLook.dim).multilineTextAlignment(.center)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}
