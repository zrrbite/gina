import GinaKit
import ProofingKit
import SwiftUI

/// A bake that is over: its folds and its bulk fermentation large, how far that
/// had come, the box's temperature on a graph, and all that happened in it, one
/// thing after another.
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
                // With the parts it came in, if it could be counted.
                if bake.progress == nil, let rise = bake.rise {
                    Text("Rose as much as in about \(Kitchen.length(minutes: rise.total)) of warmth")
                }
                Text("\(bake.flourG) g flour, \(bake.waterPct) % water")
                if let after = FridgeCard.lengths(bake) { Text(after) }
                // Once it is over: one that waits has it on its card, as it grows.
                if let ferment = bake.fermentation(at: bake.stageAt), ferment.isOver {
                    ForEach(FermentNote.lines(ferment, now: ferment.to), id: \.self) { Text($0) }
                }
            }
            .font(.subheadline.monospacedDigit())
            .foregroundStyle(Look.dim)
            if let bulk = bake.progress { BulkDone(bulk: bulk) }
            if let dough = bake.dough, !dough.isEmpty, let whole = bake.whole {
                DoughGraph(bake, dough, whole).equatable().frame(height: 190).padding(.top, bake.jars == nil ? 0 : 10)
                DoughGraph.Key(of: bake)
                if let box = bake.boxInBulk {
                    Text("Box \(String(format: "%.1f°", box.celsius)) on average, \(box.right) % in the green")
                        .font(.subheadline.monospacedDigit()).foregroundStyle(.white)
                } else {
                    noBox
                }
                timeline(bake.events)
            } else if let box = bake.readings, box.minutes.count > 1 {
                PastProofing(minutes: box.minutes.map { ($0.at, $0.celsius) }, range: box.low...max(box.low, box.high),
                             marks: bake.laps.map { ProofingMark(name: $0.run.title, from: $0.run.from, to: $0.run.to) })
                // It has the steps already.
                let rest = (bake.jars ?? []).map { BakeRecord.Event(at: $0.at, what: .jar($0.risen), minutes: nil) }
                    + (bake.stage == .fridge ? [] : bake.afterBulk)
                if !rest.isEmpty { timeline(rest) }
            } else {
                timeline(bake.events)
                noBox
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .fixedSize(horizontal: false, vertical: true)
    }

    private var noBox: some View {
        Text("No temperatures from the proofing box.").font(.subheadline).foregroundStyle(Look.dim)
    }

    /// One thing that happened after another.
    private func timeline(_ events: [BakeRecord.Event]) -> some View {
        Grid(alignment: .leading, horizontalSpacing: 12, verticalSpacing: 8) {
            ForEach(events) { event in
                let (name, value, isPause) = words(event)
                GridRow {
                    Text(clock(event.at)).foregroundStyle(Look.dim)
                    Text(name).fontWeight(.semibold).foregroundStyle(isPause ? Look.time : .white)
                        .frame(maxWidth: .infinity, alignment: .leading)
                    Text(value).foregroundStyle(isPause ? Look.time : .white).gridColumnAlignment(.trailing)
                }
                .accessibilityElement(children: .combine)
            }
        }
        .font(.subheadline.monospacedDigit())
        .lineLimit(1)
        .minimumScaleFactor(0.8)
    }

    private func words(_ event: BakeRecord.Event) -> (String, String, Bool) {
        let length = event.minutes.map { Kitchen.length(minutes: $0) } ?? ""
        return switch event.what {
        case .step(let title): (title, length, false)
        case .notDone(let title): (title, "\(length), not done", false)
        case .pause: ("FRIDGE PAUSE", length, true)
        case .jar(let risen): ("Jar", "\(risen) % risen", false)
        case .dough(let celsius): ("Dough, measured", String(format: "%.1f°", celsius), false)
        case .over: ("INTO THE FRIDGE", length, true)
        case .out: ("OUT OF THE FRIDGE", length, false)
        case .oven: ("INTO THE OVEN", length, false)
        case .baked: ("BAKED", "", false)
        }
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
    /// Over the page it was asked for on, with a way back; else it is a page's own.
    private let isSheet: Bool
    @State private var open: UUID?
    @State private var asked: BakeRecord? // to be removed, if they are sure
    @State private var compares = false
    @Environment(\.dismiss) private var dismiss

    init(log: BakeLog, backup: BakeBackup? = nil, compares: Bool = false, isSheet: Bool = true) {
        self.isSheet = isSheet
        self.backup = backup
        self.log = log
        _compares = State(initialValue: compares)
        // The one just baked, or else the newest.
        _open = State(initialValue: (log.afterBulk().last { $0.stage == .baked } ?? log.bakes.first)?.id)
    }

    var body: some View {
        Group {
            if isSheet { ScrollView { list.padding() }.background(Look.paper) } else { list }
        }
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
            if isSheet {
                HStack {
                    Text("BAKES").font(.title.weight(.bold)).foregroundStyle(.white)
                    Spacer()
                    Button("Close") { dismiss() }.frame(minHeight: 44)
                }
                .foregroundStyle(Look.coffee)
                .buttonStyle(.plain)
            }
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
                        let day = bake.fridgeAt.formatted(.dateTime.weekday(.wide).day().month(.wide).year())
                        Text(bake.name ?? day).font(.headline).foregroundStyle(.white)
                        if bake.name != nil { Text(day).font(.subheadline).foregroundStyle(Look.dim) }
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
                DoughName(log: log, bake: bake)
                Stars(stars: bake.stars) { log.rate(bake, $0) }.padding(.leading, -8)
                BakeSummary(bake: bake)
                HStack {
                    Button("Remove") { asked = bake }
                        .foregroundStyle(Look.dim)
                        .accessibilityLabel("Remove this bake")
                    Spacer()
                    // Just baked: the way back, if it wasn't.
                    if bake.stage == .baked, log.afterBulk().contains(where: { $0.id == bake.id }) {
                        Button("Not baked yet") { log.moveBack(bake) }
                            .foregroundStyle(Look.coffee)
                    }
                    // One that was put away, or is too old to be asked after.
                    if bake.stage != .baked, !log.afterBulk().contains(where: { $0.id == bake.id }) {
                        Button("Not baked yet: show it") { log.put(bake, away: false) }
                            .foregroundStyle(Look.coffee)
                    }
                }
                .buttonStyle(.plain).font(.footnote.weight(.semibold))
                .frame(minHeight: 44)
            }
        }
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    private func short(_ bake: BakeRecord) -> String {
        let folds = bake.folds == 1 ? "1 fold" : "\(bake.folds) folds"
        let stars = bake.stars.map { ", \($0) ★" } ?? ""
        let pauses = bake.pauses.map { $0.count == 1 ? ", 1 pause" : ", \($0.count) pauses" } ?? ""
        let baked = bake.stage == .baked ? ", baked" : ""
        return (bake.bulkS.map { "\(folds), \(BakeSummary.length($0)) bulk" } ?? folds) + pauses + baked + stars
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
            while phase == .active, !Task.isCancelled, let bake = log.waiting(), let whole = bake.whole {
                await box.refresh()
                if box.isFound, let reading = box.reading {
                    log.keep(Self.readings(reading, in: whole, without: bake.pauses ?? []), for: bake)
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
