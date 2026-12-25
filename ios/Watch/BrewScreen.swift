import SwiftUI
import Wrist

private let under = Color(red: 0.97, green: 0.80, blue: 0.30)
private let on = Color(red: 0.42, green: 0.82, blue: 0.45)
private let over = Color(red: 0.95, green: 0.36, blue: 0.30)
private let time = Color(red: 0.53, green: 0.69, blue: 0.87)

/// The brew under way, to look at and to feel.
struct BrewScreen: View {
    @ObservedObject var phone: Phone

    var body: some View {
        Group {
            if let brew = phone.brew {
                TimelineView(.periodic(from: .now, by: 0.5)) { BrewDial(brew: brew, now: $0.date) }
            } else {
                Text(phone.brewNote ?? "No brew now. Put the coffee on the Gina, and it shows here.")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
                    .multilineTextAlignment(.center)
                    .padding()
            }
        }
        .navigationTitle("Coffee")
        .task { await phone.followBrew() }
    }
}

/// Two rings that race: the water outside, the time inside. Both fill, so the
/// shorter one is behind. The time's last stretch, green, is when the water
/// should be in.
struct BrewDial: View {
    let brew: WristBrew
    let now: Date

    var body: some View {
        VStack(spacing: 2) {
            if brew.phase == .coffee {
                words(size: 40)
            } else {
                // The words are sized by the rings, which a step's line makes smaller.
                GeometryReader { box in
                    let across = min(box.size.width, box.size.height)
                    let room = max(across - 44, 0) * 0.8
                    ZStack {
                        Ring(part: brew.pouredPart, colour: colour)
                        if let chase { Ring(part: chase.gone, colour: pace, zone: chase.windowStart).padding(13) }
                        // "144 g" just fits, so the size stays as the grams run out.
                        words(size: min(room / 2.8, 40)).frame(width: room)
                    }
                    .frame(width: across, height: across)
                    .position(x: box.size.width / 2, y: box.size.height / 2)
                }
                .padding(3)
            }
            if let step = brew.now, brew.isOn {
                Text(step).font(.footnote.weight(.semibold)).multilineTextAlignment(.center)
                    .lineLimit(2).minimumScaleFactor(0.8)
                    .padding(.bottom, 5)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .opacity(brew.isOld(at: now) ? 0.4 : 1)
    }

    @ViewBuilder private func words(size: Double) -> some View {
        VStack(spacing: 0) {
            if brew.phase == .coffee {
                big(String(format: "%.1f g", brew.grams), .white, size)
                Text("\(number(brew.doseMinG))–\(number(brew.doseMaxG)) g of coffee")
                    .font(.footnote).foregroundStyle(.secondary)
            } else {
                switch brew.zone {
                case .under: big("\(brew.leftG) g", under, size)
                case .on: big("OK", on, size)
                case .over: big("+\(Int((brew.grams - brew.targetG).rounded())) g", over, size)
                }
                Text(brewClock(brew.elapsed(at: now)))
                    .font(.system(.title3, design: .rounded, weight: .bold).monospacedDigit())
                if let chase, !chase.text.isEmpty {
                    Text(chase.text).font(.footnote.monospacedDigit()).foregroundStyle(pace)
                }
            }
        }
        .lineLimit(1)
        .minimumScaleFactor(0.5)
    }

    private func big(_ text: String, _ colour: Color, _ size: Double) -> some View {
        Text(text).font(.system(size: size, weight: .bold, design: .rounded).monospacedDigit()).foregroundStyle(colour)
    }

    private var chase: Chase? { brew.chase(at: now) }

    private var colour: Color {
        switch brew.zone {
        case .under: under
        case .on: on
        case .over: over
        }
    }

    private var pace: Color {
        switch chase?.pace {
        case .late: over
        case .onTime: on
        case .early: chase?.isOver == true ? under : time
        case nil: time
        }
    }

    private func number(_ g: Double) -> String { g == g.rounded() ? "\(Int(g))" : String(format: "%.1f", g) }
}

/// Fills from the top. From `zone` on, its track is green.
private struct Ring: View {
    let part: Double
    let colour: Color
    var zone: Double?
    private let width = 9.0

    var body: some View {
        ZStack {
            arc(0, 1, Color.white.opacity(0.15))
            if let zone { arc(zone, 1, on.opacity(0.4)) }
            arc(0, part, colour)
        }
        .rotationEffect(.degrees(-90))
    }

    private func arc(_ from: Double, _ to: Double, _ colour: Color) -> some View {
        Circle().inset(by: width / 2).trim(from: from, to: to).stroke(colour, lineWidth: width)
    }
}
