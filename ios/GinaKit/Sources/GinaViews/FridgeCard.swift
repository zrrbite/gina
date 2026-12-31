import GinaKit
import SwiftUI

/// A dough after its bulk: in the fridge, out of it, in the oven, baked. The
/// one button says what was just done, and when is kept in the bake's record.
/// Nothing is timed here, and it is no part of the bake under way: another can
/// begin while this one waits, and two can wait: a name tells them apart.
struct FridgeCard: View {
    @ObservedObject var log: BakeLog
    let bake: BakeRecord
    let now: Date
    /// It came out of the fridge: it is in hand again.
    var onOut: (() -> Void)?

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(alignment: .firstTextBaseline) {
                Text(title).font(.title3.weight(.bold))
                Spacer()
                Text(since).foregroundStyle(Look.dim)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            DoughName(log: log, bake: bake)
            Text(facts).font(.subheadline.monospacedDigit()).foregroundStyle(Look.dim)
                .fixedSize(horizontal: false, vertical: true)
            if let ferment = bake.fermentation(at: now) { FermentNote(ferment: ferment, now: now) }
            if bake.stage == .baked {
                Stars(stars: bake.stars) { log.rate(bake, $0) }.padding(.leading, -8)
            }
            HStack(spacing: 10) {
                if let done {
                    StepButton(title: done, strong: true) {
                        let wasCold = bake.stage == .fridge
                        log.moveOn(bake)
                        if wasCold { onOut?() }
                    }
                } else {
                    small("Put away") { log.put(bake, away: true) }
                    Spacer()
                }
                if bake.stage == .fridge {
                    small("Put away") { log.put(bake, away: true) }
                        .padding(.leading, 6) // not under a thumb that meant the button
                        .accessibilityHint("It stays in BAKES, as it is")
                } else {
                    small("Undo") { log.moveBack(bake) }.accessibilityLabel("Undo \(title.lowercased())")
                }
            }
        }
        .padding(16)
        .frame(maxWidth: .infinity, alignment: .leading)
        .foregroundStyle(.white)
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    private var title: String {
        switch bake.stage {
        case .fridge: "IN THE FRIDGE"
        case .out: "OUT OF THE FRIDGE"
        case .oven: "IN THE OVEN"
        case .baked: "BAKED"
        }
    }

    /// What was just done, when it is pressed; nil: all is.
    private var done: String? {
        switch bake.stage {
        case .fridge: "OUT OF THE FRIDGE"
        case .out: "INTO THE OVEN"
        case .oven: "OUT OF THE OVEN"
        case .baked: nil
        }
    }

    private var since: String {
        let at = PlanPage.time(bake.stageAt, from: now)
        if bake.stage == .baked { return at }
        return "\(Kitchen.length(minutes: max(0, Int(now.timeIntervalSince(bake.stageAt) / 60)))), since \(at)"
    }

    /// Which dough it is, and what is behind it.
    private var facts: String {
        let folds = bake.folds == 1 ? "1 fold" : "\(bake.folds) folds"
        let bulk = bake.bulkS.map { ", \(BakeSummary.length($0)) bulk" } ?? ""
        let dough = "\(bake.flourG) g flour, \(bake.waterPct) % water, \(folds)\(bulk)"
        return Self.lengths(bake).map { "\(dough)\n\($0)" } ?? dough
    }

    /// "14 h 5 min in the fridge, 40 min out, 35 min in the oven", as far as it has come.
    static func lengths(_ bake: BakeRecord) -> String? {
        let parts = [bake.coldS.map { "\(BakeSummary.length($0)) in the fridge" },
                     bake.outS.map { "\(BakeSummary.length($0)) out" },
                     bake.ovenS.map { "\(BakeSummary.length($0)) in the oven" }].compactMap { $0 }
        return parts.isEmpty ? nil : parts.joined(separator: ", ")
    }

    private func small(_ title: String, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title).font(.subheadline.weight(.semibold)).foregroundStyle(Look.dim)
                .padding(.horizontal, 8)
                .frame(minHeight: done == nil ? 44 : 52)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }
}

/// Where a dough's name is typed: on its card while it waits, and on its own
/// row in BAKES once it is baked, so that it is never two things on one page.
struct DoughName: View {
    @ObservedObject var log: BakeLog
    let bake: BakeRecord

    var body: some View {
        TextField("", text: Binding { bake.name ?? "" } set: { log.name(bake, $0) },
                  prompt: Text("Name it: rolls, focaccia").foregroundStyle(Look.dim))
            .textFieldStyle(.plain)
            .font(.headline)
            .foregroundStyle(.white)
            // A name is as it is typed: nothing changes it on the way out of the field.
            .autocorrectionDisabled()
            .padding(.horizontal, 12)
            .frame(minHeight: 44)
            .background(Look.paper, in: RoundedRectangle(cornerRadius: 12))
            .accessibilityLabel("Name of this dough")
            .submitLabel(.done)
    }
}

/// How long the dough has fermented in all, and how much of that in the cold,
/// where it is slowed and not stopped.
struct FermentNote: View {
    let ferment: Fermentation
    let now: Date

    var body: some View {
        let lines = Self.lines(ferment, now: now)
        VStack(alignment: .leading, spacing: 2) {
            ForEach(lines.indices, id: \.self) { i in
                // The cold's lines in the fridge's own colour: a retard, and no stop.
                Text(lines[i]).fontWeight(i == 0 ? .semibold : .regular).foregroundStyle(i == 0 ? .white : Look.time)
            }
        }
        .font(.subheadline.monospacedDigit())
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .frame(maxWidth: .infinity, alignment: .leading)
        .accessibilityElement(children: .combine)
    }

    /// "Fermenting 19 h 40, since 22.26", and with a fridge on the way what was
    /// warm, what was cold, and what the cold was worth.
    static func lines(_ ferment: Fermentation, now: Date) -> [String] {
        let whole = BakeSummary.length(ferment.wholeS), from = PlanPage.time(ferment.from, from: now)
        var lines = [ferment.isOver ? "Fermented \(whole), from \(from) to the oven" : "Fermenting \(whole), since \(from)"]
        guard ferment.coldS >= 60 else { return lines }
        lines.append("\(BakeSummary.length(ferment.warmS)) warm, \(BakeSummary.length(ferment.coldS)) cold retard")
        lines.append("Slowed in the cold: worth about \(Kitchen.length(minutes: ferment.coldWorth)) warm")
        return lines
    }
}
