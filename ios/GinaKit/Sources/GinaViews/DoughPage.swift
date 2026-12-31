import GinaKit
import ProofingKit
import SwiftUI

/// A dough's three places, as a task has: in hand, waiting, done.
enum DoughStage: String, CaseIterable {
    case now = "Now", waiting = "Waiting", bakes = "Bakes"
}

/// The doughs, by where they are: NOW has the one in hand, WAITING those in the
/// fridge and what is planned, BAKES the ones that are over. A dough moves from
/// one to the next as its own buttons are pressed. + begins anything new. At the
/// top of NOW is the way to the proofing box's own page. The box is asked while
/// any of them is up, and once more when a bake is over (BoxForBakes): until
/// then nothing is looked for on the network.
struct DoughPage: View {
    @ObservedObject var book: TimerBook
    @ObservedObject var bakes: BakeLog
    @ObservedObject var display: KitchenDisplay
    @ObservedObject var box: ProofingBox
    @ObservedObject var plans: PlanBook
    let backup: BakeBackup
    /// What + was last asked for, until it is begun: "bread", "pizza" or nothing.
    @AppStorage("dough.sets") private var sets = ""
    @State private var stage = DoughStage.now
    @State private var showsBox = false
    @State private var setsStarter = false
    @State private var plan: PlanKind?
    @Environment(\.scenePhase) private var phase

    var body: some View {
        if showsBox {
            VStack(alignment: .leading, spacing: 0) {
                Button { showsBox = false } label: {
                    Label("Dough", systemImage: "chevron.left")
                        .font(.headline).foregroundStyle(Look.coffee)
                        .padding(.horizontal, 16)
                        .frame(minHeight: 44)
                        .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                ProofingPage(box: box, book: book, bakes: bakes, display: display, backup: backup)
            }
            .background(Look.paper)
        } else {
            // The tabs stay where they are while the page under them scrolls.
            VStack(spacing: 0) {
                HStack(spacing: 10) {
                    StageSwitch(stage: $stage, waiting: waiting)
                    new
                }
                .padding([.horizontal, .top])
                .padding(.bottom, 8)
                ScrollView {
                    TimelineView(.periodic(from: .now, by: 1)) { page(now: $0.date) }
                }
                .scrollDismissesKeyboard(.interactively)
            }
            .background(Look.paper)
            // Taken out of the fridge, it is in hand again.
            .onChange(of: book.pause == nil) { _, isOut in if isOut { stage = .now } }
            .sheet(isPresented: Binding { plan != nil } set: { if !$0 { plan = nil } }) {
                if let plan {
                    TimelineView(.periodic(from: .now, by: 10)) { PlanPage(kind: plan, plans: plans, book: book, now: $0.date) }
                }
            }
            .task(id: phase) {
                while phase == .active, !Task.isCancelled {
                    await box.refresh()
                    try? await Task.sleep(for: .seconds(10))
                }
            }
        }
    }

    /// How many wait: in the fridge, paused there, or planned.
    private var waiting: Int {
        bakes.afterBulk().filter { $0.stage == .fridge }.count + (book.pause == nil ? 0 : 1)
            + PlanKind.allCases.filter { plans.plans[$0]?.isOn == true }.count
    }

    /// Anything new begins here. One bread at a time: the book has one.
    private var new: some View {
        let line = book.line(at: .now)
        let hasBread = line.isBaking
        return Menu {
            Button(hasBread ? (book.pause == nil ? "Bread: one is under way" : "Bread: one is paused in the fridge") : "Bread",
                   systemImage: "oven") {
                // The one that went into the fridge is in WAITING, and stays there.
                if line.isOver { book.newBake() }
                (sets, stage) = ("bread", .now)
            }
            .disabled(hasBread)
            Button("Pizza", systemImage: "circle.dotted") { (sets, stage) = ("pizza", .now) }
            Button("Levain", systemImage: "timer") { (setsStarter, stage) = (true, .now) }
                .disabled(book.timer(of: .starter) != nil)
            Divider()
            Button("Plan a bread", systemImage: "calendar") { open(.bread) }
            Button("Plan a pizza", systemImage: "calendar") { open(.pizza) }
        } label: {
            Image(systemName: "plus")
                .font(.title3.weight(.bold))
                .foregroundStyle(Look.coffee)
                .frame(width: 46, height: 46)
                .background(Look.card, in: Circle())
        }
        .accessibilityLabel("Start something new")
    }

    private func open(_ kind: PlanKind) {
        plans.open(kind, book: book)
        plan = kind
    }

    @ViewBuilder private func page(now: Date) -> some View {
        let readings = readings, celsius = readings == nil ? nil : box.reading?.main.celsius
        switch stage {
        case .now:
            inHand(now: now, readings: readings, celsius: celsius)
        case .waiting:
            WaitingPage(book: book, bakes: bakes, plans: plans, now: now, box: readings, celsius: celsius,
                        onNow: { stage = .now }, onPlan: open)
        case .bakes:
            VStack(alignment: .leading, spacing: 12) {
                // Just baked: its stars, and the way back if it wasn't.
                ForEach(bakes.afterBulk(now: now).filter { $0.stage == .baked }) { FridgeCard(log: bakes, bake: $0, now: now) }
                BakesPage(log: bakes, backup: backup, isSheet: false)
            }
            .padding()
        }
    }

    @ViewBuilder private func inHand(now: Date, readings: BoxReadings?, celsius: Double?) -> some View {
        let marks = proofingMarks(book: book, display: display)
        let line = book.line(at: now)
        let isBread = book.pause == nil && (line.isBaking || (sets == "bread" && !line.isUnderWay))
        let rise = book.timer(of: .pizza)
        if !isBread, rise != nil || sets == "pizza" {
            PizzaPage(book: book, now: now, box: readings, celsius: celsius, marks: marks) { showsBox = true }
            // What is in hand beside it.
            VStack(alignment: .leading, spacing: 14) {
                ForEach(bakes.afterBulk(now: now).filter { $0.stage == .out || $0.stage == .oven }) {
                    FridgeCard(log: bakes, bake: $0, now: now)
                }
                LooseCard(.starter, book: book, now: now, box: readings, isOpen: $setsStarter)
                if rise == nil {
                    Button { sets = "" } label: {
                        Text("Not now").font(.subheadline.weight(.semibold)).foregroundStyle(Look.dim)
                            .frame(maxWidth: .infinity, minHeight: 44, alignment: .trailing)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                }
            }
            .padding([.horizontal, .bottom])
        } else {
            SourdoughPage(book: book, bakes: bakes, now: now, box: readings, celsius: celsius, marks: marks,
                          onGraph: { showsBox = true }, asked: nil, isSetting: sets == "bread", starter: $setsStarter,
                          onClose: { sets = "" })
            if rise != nil {
                LooseCard(.pizza, book: book, now: now, box: readings, isOpen: .constant(false))
                    .padding([.horizontal, .bottom])
            }
        }
    }

    /// None from a box that is silent now, or out of reach.
    private var readings: BoxReadings? {
        guard box.isFound, let reading = box.reading, reading.main.celsius != nil else { return nil }
        return BoxForBakes.readings(reading, in: DateInterval(start: .distantPast, end: .distantFuture))
    }
}

/// Now, waiting or bakes: with how many wait, so that none is forgotten there.
struct StageSwitch: View {
    @Binding var stage: DoughStage
    let waiting: Int

    var body: some View {
        HStack(spacing: 0) {
            ForEach(DoughStage.allCases, id: \.self) { choice($0) }
        }
        .padding(3)
        .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
    }

    private func choice(_ it: DoughStage) -> some View {
        let isOn = stage == it
        return Button { stage = it } label: {
            HStack(spacing: 5) {
                Text(it.rawValue)
                if it == .waiting, waiting > 0 {
                    Text("\(waiting)")
                        .font(.caption.weight(.bold).monospacedDigit())
                        .foregroundStyle(isOn ? Look.coffee : .black)
                        .padding(.horizontal, 6)
                        .frame(minWidth: 20, minHeight: 20)
                        .background(isOn ? .black : Look.coffee, in: Capsule())
                }
            }
            .font(.subheadline.weight(.semibold))
            .lineLimit(1)
            .minimumScaleFactor(0.8)
            .frame(maxWidth: .infinity, minHeight: 40)
            .foregroundStyle(isOn ? .black : Look.dim)
            .background(isOn ? Look.coffee : .clear, in: RoundedRectangle(cornerRadius: 11))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(it == .waiting && waiting > 0 ? "Waiting, \(waiting)" : it.rawValue)
        .accessibilityAddTraits(isOn ? .isSelected : [])
    }
}

/// What can be taken up again: a bread paused in the fridge, the doughs that are
/// there until they are baked, and what is planned.
struct WaitingPage: View {
    @ObservedObject var book: TimerBook
    @ObservedObject var bakes: BakeLog
    @ObservedObject var plans: PlanBook
    let now: Date
    let box: BoxReadings?
    let celsius: Double?
    /// Taken out: it is in hand.
    let onNow: () -> Void
    let onPlan: (PlanKind) -> Void

    var body: some View {
        let line = book.line(at: now)
        let cold = bakes.afterBulk(now: now).filter { $0.stage == .fridge }
        let planned = PlanKind.allCases.filter { plans.plans[$0]?.isOn == true }
        VStack(alignment: .leading, spacing: 14) {
            if book.pause != nil {
                heading("PAUSED IN THE FRIDGE")
                BakeSteps(book: book, line: line, now: now, box: box)
                if let ferment = book.fermentation(at: now) {
                    FermentNote(ferment: ferment, now: now).padding(.horizontal, 4)
                }
                if !book.track.isEmpty { DoughCard(book: book, box: box, celsius: celsius, now: now) }
            }
            if !cold.isEmpty { heading("IN THE FRIDGE") }
            ForEach(cold) { bake in
                FridgeCard(log: bakes, bake: bake, now: now, onOut: onNow)
                // It went in as done, and wasn't: its folds go on later.
                if line.isOver, bake.id == book.kept, !bake.laps.isEmpty {
                    Button { if book.reopen(bake) { bakes.remove(bake) } } label: {
                        Text("Only a pause: go on with its folds later")
                            .font(.subheadline.weight(.semibold)).foregroundStyle(Look.coffee)
                            .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
                            .padding(.horizontal, 4)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .padding(.top, -8)
                }
            }
            if !planned.isEmpty { heading("PLANNED") }
            ForEach(planned, id: \.self) { kind in
                if let plan = plans.plans[kind] { planLine(kind, plan) }
            }
            if book.pause == nil, cold.isEmpty, planned.isEmpty {
                VStack(alignment: .leading, spacing: 4) {
                    Text("Nothing waits").font(.headline).foregroundStyle(.white)
                    Text("A dough comes here when it goes into the fridge, and a plan when it is set.")
                        .font(.subheadline).foregroundStyle(Look.dim)
                        .fixedSize(horizontal: false, vertical: true)
                }
                .padding(.horizontal, 4)
            }
        }
        .padding()
    }

    private func heading(_ text: String) -> some View {
        Text(text).font(.caption.weight(.semibold)).foregroundStyle(Look.dim).padding(.horizontal, 4)
            .accessibilityAddTraits(.isHeader)
    }

    private func planLine(_ kind: PlanKind, _ plan: Plan) -> some View {
        let next = plan.entries(at: now).first { !$0.isBehind }
        return Button { onPlan(kind) } label: {
            HStack {
                VStack(alignment: .leading, spacing: 3) {
                    Text("\(kind == .bread ? "Bread" : "Pizza") for \(PlanPage.time(plan.ready(at: now), from: now))")
                        .font(.headline).foregroundStyle(.white)
                    if let next {
                        Text("\(next.step.name) \(PlanPage.time(next.at, from: now))").font(.subheadline).foregroundStyle(Look.dim)
                    }
                }
                Spacer()
                Image(systemName: "chevron.right").fontWeight(.semibold).foregroundStyle(Look.coffee)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            .padding(16)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityHint("Opens the plan")
    }
}

/// What goes on the box's graph: the steps of the bake with a pizza's rises,
/// which are doughs too, and the starter beside them.
@MainActor private func proofingMarks(book: TimerBook, display: KitchenDisplay) -> [ProofingMark] {
    (bakeRuns(book: book, display: display) + book.runs(of: .pizza, at: .now)).map {
        ProofingMark(name: $0.title, from: $0.from, to: $0.to)
    } + book.runs(of: .starter, at: .now).map {
        ProofingMark(name: StepWords.shown($0.title), from: $0.from, to: $0.to, isBeside: true)
    }
}

private struct ProofingPage: View {
    let box: ProofingBox
    @ObservedObject var book: TimerBook
    @ObservedObject var bakes: BakeLog
    @ObservedObject var display: KitchenDisplay
    let backup: BakeBackup
    @State private var showsBakes = false
    @Environment(\.scenePhase) private var phase

    var body: some View {
        ProofingScreen(box: box, marks: proofingMarks(book: book, display: display)) {
            if !bakes.bakes.isEmpty {
                WideButton(title: "BAKES", detail: "\(bakes.bakes.count)") { showsBakes = true }
                    .padding([.horizontal, .bottom], 20)
            }
        }
        .sheet(isPresented: $showsBakes) { BakesPage(log: bakes, backup: backup) }
        .task(id: phase) { if phase == .active { await box.follow() } }
    }
}
