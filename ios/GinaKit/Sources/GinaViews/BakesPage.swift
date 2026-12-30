import GinaKit
import ProofingKit
import SwiftUI

/// A bake that is over: its folds and its bulk fermentation large, then the
/// box's temperature with every step on its graph.
struct BakeSummary: View, Equatable {
    let bake: BakeRecord

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            HStack(alignment: .top) {
                number("\(bake.folds)", bake.folds == 1 ? "coil fold" : "coil folds")
                if let bulkS = bake.bulkS { number(Self.length(bulkS), "bulk fermentation") }
            }
            VStack(alignment: .leading, spacing: 2) {
                if let bulk = bake.bulk {
                    Text("\(clock(bulk.start)) to \(clock(bulk.end)), then the fridge")
                }
                if bake.pausedS > 0 { Text("Paused in the fridge for \(Self.length(bake.pausedS))") }
                if let rise = bake.rise { Text("Rose as much as in about \(Kitchen.length(minutes: rise.total)) of warmth") }
                if let jar = bake.jars?.last { Text("Jar at \(clock(jar.at)): \(jar.risen) % risen") }
                Text("\(bake.flourG) g flour, \(bake.waterPct) % water")
            }
            .font(.subheadline.monospacedDigit())
            .foregroundStyle(Look.dim)
            if let box = bake.readings, box.minutes.count > 1 {
                PastProofing(minutes: box.minutes.map { ($0.at, $0.celsius) }, range: box.low...max(box.low, box.high),
                             marks: bake.laps.map { ProofingMark(name: $0.run.title, from: $0.run.from, to: $0.run.to) })
            } else {
                steps
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .fixedSize(horizontal: false, vertical: true)
    }

    /// Without the box there is no graph to have them on.
    private var steps: some View {
        VStack(alignment: .leading, spacing: 6) {
            ForEach(Array(bake.laps.enumerated()), id: \.offset) { _, lap in
                HStack {
                    Text(lap.run.title).foregroundStyle(.white)
                    Spacer()
                    Text("\(clock(lap.run.from)) to \(clock(lap.run.to))").foregroundStyle(Look.dim)
                }
                .accessibilityElement(children: .combine)
            }
            Text("No temperatures from the proofing box.").foregroundStyle(Look.dim)
        }
        .font(.subheadline.monospacedDigit())
        .lineLimit(1)
        .minimumScaleFactor(0.8)
    }

    private func number(_ value: String, _ name: String) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(value).font(.system(size: 30, weight: .bold, design: .rounded).monospacedDigit()).foregroundStyle(.white)
            Text(name).font(.caption).foregroundStyle(Look.dim)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .frame(maxWidth: .infinity, alignment: .leading)
        .accessibilityElement(children: .combine)
    }

    static func length(_ seconds: TimeInterval) -> String {
        Kitchen.length(minutes: Int((seconds / 60).rounded()))
    }

    private func clock(_ at: Date) -> String { at.formatted(date: .omitted, time: .shortened) }
}

/// The earlier bakes, newest first: a tap opens one.
struct BakesPage: View {
    @ObservedObject var log: BakeLog
    private let backup: BakeBackup?
    @State private var open: UUID?
    @State private var asked: BakeRecord? // to be removed, if they are sure
    @State private var compares = false
    @Environment(\.dismiss) private var dismiss

    init(log: BakeLog, backup: BakeBackup? = nil, compares: Bool = false) {
        self.backup = backup
        self.log = log
        _compares = State(initialValue: compares)
        _open = State(initialValue: log.bakes.first?.id)
    }

    var body: some View {
        ScrollView { list.padding() }
            .background(Look.paper)
            .confirmationDialog("Remove this bake for good?", isPresented: isAsking,
                                titleVisibility: .visible, presenting: asked) { bake in
                Button("Remove", role: .destructive) {
                    log.remove(bake)
                    asked = nil
                }
                Button("Keep it", role: .cancel) { asked = nil }
            }
    }

    var list: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text("BAKES").font(.title.weight(.bold)).foregroundStyle(.white)
                Spacer()
                Button("Close") { dismiss() }.frame(minHeight: 44)
            }
            .foregroundStyle(Look.coffee)
            .buttonStyle(.plain)
            if let trouble = log.trouble { Text(trouble).foregroundStyle(Look.done) }
            if log.bakes.isEmpty {
                Text("None yet. A bake is kept here when it goes into the fridge.").foregroundStyle(Look.dim)
            }
            if log.bakes.count > 1 {
                WideButton(title: compares ? "ALL BAKES" : "COMPARE TWO") { compares.toggle() }
            }
            if compares, log.bakes.count > 1 {
                BakeCompare(bakes: log.bakes)
            } else {
                ForEach(log.bakes) { row($0) }
            }
            if let backup, !log.bakes.isEmpty { BackupNote(backup: backup, log: log) }
        }
    }

    private var isAsking: Binding<Bool> { Binding { asked != nil } set: { if !$0 { asked = nil } } }

    private func row(_ bake: BakeRecord) -> some View {
        let isOpen = open == bake.id
        return VStack(alignment: .leading, spacing: 14) {
            Button { open = isOpen ? nil : bake.id } label: {
                HStack {
                    VStack(alignment: .leading, spacing: 3) {
                        Text(bake.fridgeAt.formatted(.dateTime.weekday(.wide).day().month(.wide).year()))
                            .font(.headline).foregroundStyle(.white)
                        if !isOpen { Text(short(bake)).font(.subheadline.monospacedDigit()).foregroundStyle(Look.dim) }
                    }
                    Spacer()
                    Image(systemName: isOpen ? "chevron.up" : "chevron.down").foregroundStyle(Look.dim)
                }
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                .frame(minHeight: 44)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityValue(isOpen ? "Open" : "Closed")
            if isOpen {
                Stars(stars: bake.stars) { log.rate(bake, $0) }.padding(.leading, -8)
                BakeSummary(bake: bake)
                Button("Remove") { asked = bake }
                    .buttonStyle(.plain).font(.footnote.weight(.semibold)).foregroundStyle(Look.dim)
                    .frame(minHeight: 44)
                    .accessibilityLabel("Remove this bake")
            }
        }
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    private func short(_ bake: BakeRecord) -> String {
        let folds = bake.folds == 1 ? "1 fold" : "\(bake.folds) folds"
        let stars = bake.stars.map { ", \($0) ★" } ?? ""
        return (bake.bulkS.map { "\(folds), \(BakeSummary.length($0)) bulk" } ?? folds) + stars
    }
}

/// Whether the bakes are on the kitchen display as well.
private struct BackupNote: View {
    @ObservedObject var backup: BakeBackup
    @ObservedObject var log: BakeLog

    var body: some View {
        Label(backup.isSaved ? "Backed up in the kitchen" : "Not backed up yet",
              systemImage: backup.isSaved ? "checkmark" : "clock")
            .font(.footnote).foregroundStyle(Look.dim)
    }
}

/// Copies the bakes to the kitchen display, whichever page is up, while
/// something of them isn't there.
struct BakesToKitchen: View {
    @ObservedObject var backup: BakeBackup
    @ObservedObject var log: BakeLog
    @ObservedObject var display: KitchenDisplay
    @Environment(\.scenePhase) private var phase

    var body: some View {
        Color.clear.task(id: phase == .active && display.isOn && !backup.isSaved) {
            while phase == .active, display.isOn, !backup.isSaved, !Task.isCancelled {
                await backup.sync()
                if !backup.isSaved { try? await Task.sleep(for: .seconds(15)) }
            }
        }
    }
}

/// Asks the proofing box for a bake's temperatures, once it is in the fridge:
/// the box keeps them for half a day only. Later, if it can't be reached now. And
/// for those before a pause, or a night's pause would lose them.
struct BoxForBakes: View {
    @ObservedObject var log: BakeLog
    @ObservedObject var book: TimerBook
    let box: ProofingBox
    @Environment(\.scenePhase) private var phase

    private struct Ask: Equatable {
        let bake: UUID?
        let paused: DateInterval?
        let isActive: Bool
    }

    var body: some View {
        Color.clear.task(id: Ask(bake: log.waiting()?.id, paused: book.boxWanted, isActive: phase == .active)) {
            while phase == .active, !Task.isCancelled, let bake = log.waiting(), let bulk = bake.bulk {
                await box.refresh()
                if box.isFound, let reading = box.reading {
                    log.keep(Self.readings(reading, in: bulk, without: bake.pauses ?? []), for: bake)
                } else {
                    try? await Task.sleep(for: .seconds(10))
                }
            }
            while phase == .active, !Task.isCancelled, let time = book.boxWanted {
                await box.refresh()
                if box.isFound, let reading = box.reading {
                    book.keep(Self.readings(reading, in: time, without: book.timesInFridge), for: time)
                } else {
                    try? await Task.sleep(for: .seconds(10))
                }
            }
        }
    }

    static func readings(_ reading: ProofingReading, in time: DateInterval, without pauses: [DateInterval] = []) -> BoxReadings {
        BoxReadings(low: reading.range.lowerBound, high: reading.range.upperBound,
                    minutes: reading.main.points.filter { minute in time.contains(minute.at) && !pauses.contains { $0.contains(minute.at) } }
                        .map { .init(at: $0.at, celsius: $0.celsius) })
    }
}
