import GinaKit
import ProofingKit
import SwiftUI

/// The running timers, a new one, and the recent ones. `now` comes from
/// outside, so a picture of it can be taken at any time.
public struct TimersPage: View {
    @ObservedObject var book: TimerBook
    @ObservedObject var display: KitchenDisplay
    let now: Date
    @State private var minutes = 25
    @State private var name = ""

    public init(book: TimerBook, display: KitchenDisplay, now: Date) {
        self.book = book
        self.display = display
        self.now = now
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            TroubleNote(book: book)
            ForEach(book.timers) { timer in running(timer) }
            ForEach(display.others(than: book.timers)) { timer in inTheKitchen(timer) }

            VStack(spacing: 10) {
                SetRow(name: "NEW TIMER", value: Kitchen.length(minutes: minutes)) {
                    minutes = Kitchen.adjust(minutes: minutes, by: $0)
                }
                TextField("", text: $name, prompt: Text("Name").foregroundStyle(Look.dim))
                    .textFieldStyle(.plain)
                    .padding(12)
                    .foregroundStyle(.white)
                    .background(Look.paper, in: RoundedRectangle(cornerRadius: 10))
                    .accessibilityLabel("Name of the new timer")
                WideButton(title: "START", strong: true) {
                    let (title, length) = (name, minutes)
                    Task {
                        if await book.start(title: title, minutes: length) { name = "" }
                    }
                }
            }
            .padding()
            .overlay(RoundedRectangle(cornerRadius: 18).stroke(Look.card, lineWidth: 2))

            if !book.recents.isEmpty {
                Text("RECENT").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
                ForEach(book.recents) { recent in
                    WideButton(title: recent.title, detail: Kitchen.length(minutes: recent.minutes)) {
                        Task { await book.start(title: recent.title, minutes: recent.minutes) }
                    }
                }
            }

            kitchen
        }
        .padding()
    }

    @ViewBuilder private var kitchen: some View {
        Text("KITCHEN DISPLAY").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
        if display.isOn {
            VStack(alignment: .leading, spacing: 12) {
                Toggle(isOn: $display.ringsThere) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text("Ring in the kitchen too").foregroundStyle(.white)
                        Text("The next timers you start here also show there and ring on its speakers.")
                            .font(.footnote).foregroundStyle(Look.dim)
                    }
                }
                .tint(Look.coffee)
                HStack {
                    Text(display.isFound ? "In reach" : "Not in reach").font(.footnote).foregroundStyle(Look.dim)
                    Spacer()
                    Button("Disconnect") { display.isOn = false }
                        .buttonStyle(.plain).font(.footnote.weight(.semibold)).foregroundStyle(Look.coffee)
                }
            }
            .padding()
            .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
        } else {
            WideButton(title: "SHOW ITS TIMERS HERE") {
                display.isOn = true
                Task { await display.refresh() }
            }
        }
    }

    /// The kitchen's speakers for one timer: they ring, or stay silent.
    private func speaker(_ title: String, rings: Bool, change: @escaping () -> Void) -> some View {
        Button {
            change()
            Task { await display.deliver() }
        } label: {
            Image(systemName: rings ? "speaker.wave.2.fill" : "speaker.slash.fill")
                .font(.title3)
                .frame(width: 48, height: 48)
                .foregroundStyle(rings ? Look.coffee : Look.dim)
        }
        .buttonStyle(.plain)
        .accessibilityLabel(rings ? "Mute \(title) in the kitchen" : "Ring \(title) in the kitchen")
    }

    private func inTheKitchen(_ timer: DisplayTimer) -> some View {
        let isDone = timer.ends <= now
        return HStack {
            VStack(alignment: .leading, spacing: 0) {
                Text(isDone ? "DONE" : Kitchen.left(timer.ends.timeIntervalSince(now)))
                    .font(.system(size: 40, weight: .bold, design: .rounded).monospacedDigit())
                    .foregroundStyle(isDone ? Look.done : .white)
                    .minimumScaleFactor(0.6)
                    .lineLimit(1)
                Text("\(timer.step) · in the kitchen\(timer.muted ? ", muted" : "")").foregroundStyle(Look.dim)
            }
            Spacer()
            if !isDone {
                speaker(timer.step, rings: !timer.muted) { display.mute(timer, !timer.muted) }
                Button("RING HERE TOO") { Task { await book.ringToo(timer) } }
                    .buttonStyle(.plain)
                    .font(.subheadline.weight(.semibold))
                    .foregroundStyle(Look.coffee)
                    .frame(minHeight: 48)
            }
        }
        .padding()
        .overlay(RoundedRectangle(cornerRadius: 18).stroke(Look.card, lineWidth: 2))
    }

    private func running(_ timer: KitchenTimer) -> some View {
        let isDone = timer.isDone(at: now)
        return HStack {
            VStack(alignment: .leading, spacing: 0) {
                Text(isDone ? "DONE" : Kitchen.left(timer.endsAt.timeIntervalSince(now)))
                    .font(.system(size: 58, weight: .bold, design: .rounded).monospacedDigit())
                    .foregroundStyle(isDone ? Look.done : .white)
                    .minimumScaleFactor(0.6)
                    .lineLimit(1)
                Text("\(timer.title) · \(Kitchen.length(minutes: timer.minutes))"
                    + (display.has(timer) ? " · also in the kitchen" : ""))
                    .foregroundStyle(Look.dim)
            }
            Spacer()
            if !isDone, let rings = display.rings(timer) {
                speaker(timer.title, rings: rings) { display.setRings(timer, !rings) }
            }
            Button { book.remove(timer) } label: {
                Image(systemName: isDone ? "checkmark" : "xmark")
                    .font(.title2.weight(.bold))
                    .frame(width: 56, height: 56)
                    .foregroundStyle(isDone ? .black : Look.dim)
                    .background(isDone ? Look.coffee : Look.paper, in: Circle())
            }
            .buttonStyle(.plain)
            .accessibilityLabel(isDone ? "Put \(timer.title) away" : "Stop \(timer.title)")
        }
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }
}

/// The recipe until the first step starts, then the way to the fridge.
public struct SourdoughPage: View {
    @ObservedObject var book: TimerBook
    @ObservedObject var bakes: BakeLog
    let now: Date
    private let box: BoxReadings?
    private let celsius: Double?
    private let marks: [ProofingMark]
    private let onGraph: () -> Void
    private let plans: PlanBook?
    private let backup: BakeBackup?
    private let asked: Int?
    private let setsStarter: Bool
    @State private var showsBakes = false

    @State private var showsRecipe = false

    /// `box`: the proofing box's temperatures, when they are known, and the one
    /// it has now; `marks` what is on its graph, and `onGraph` opens that.
    public init(book: TimerBook, bakes: BakeLog, now: Date, box: BoxReadings? = nil, celsius: Double? = nil,
                marks: [ProofingMark] = [], plans: PlanBook? = nil, backup: BakeBackup? = nil,
                onGraph: @escaping () -> Void = {}) {
        self.init(book: book, bakes: bakes, now: now, box: box, celsius: celsius, marks: marks, plans: plans,
                  backup: backup, onGraph: onGraph, asked: nil)
    }

    /// With a step tapped out of turn, or the starter about to be set, for a
    /// picture of it.
    init(book: TimerBook, bakes: BakeLog, now: Date, box: BoxReadings? = nil, celsius: Double? = nil,
         marks: [ProofingMark] = [], plans: PlanBook? = nil, backup: BakeBackup? = nil,
                onGraph: @escaping () -> Void = {}, asked: Int?,
         setsStarter: Bool = false) {
        self.backup = backup
        self.plans = plans
        self.marks = marks
        self.onGraph = onGraph
        self.celsius = celsius
        self.box = box
        self.setsStarter = setsStarter
        self.book = book
        self.bakes = bakes
        self.now = now
        self.asked = asked
    }

    public var body: some View {
        let line = book.line(at: now)
        // Alone, the starter has the top of the page, as a bake would.
        let starter = line.isBaking ? nil : book.timer(of: .starter)
        VStack(alignment: .leading, spacing: 14) {
            TroubleNote(book: book)
            if line.isBaking {
                BoxGlance(box: box, celsius: celsius, name: "Bulk so far", since: book.bulkFrom, now: now,
                          from: book.steps.first?.from, marks: marks, onGraph: onGraph)
            } else {
                if let starter {
                    BoxGlance(box: box, celsius: celsius, name: "Since feeding", since: starter.startedAt, now: now,
                              from: starter.startedAt, marks: marks, onGraph: onGraph)
                    LooseCard(.starter, book: book, now: now, box: box, isLarge: true)
                }
                SmallRecipe(parts: book.bake.parts, isWeighed: line.isUnderWay)
            }
            if !line.isUnderWay {
                SetRow(name: "FLOUR", value: "\(book.bake.flourG) g") { book.bake.adjustFlour($0) }
                SetRow(name: "WATER", value: "\(book.bake.waterPct) %") { book.bake.adjustWater($0) }
            }
            BakeSteps(book: book, line: line, now: now, box: box, asked: asked)
            if line.isBaking { recipe }
            if starter == nil { LooseCard(.starter, book: book, now: now, box: box, isOpen: setsStarter) }
            if let plans { PlanButton(kind: .bread, plans: plans, book: book, now: now) }
            if line.rows.last?.place == .over, let bake = bakes.bakes.first(where: { $0.id == book.kept }) {
                VStack(alignment: .leading, spacing: 14) {
                    Text("THIS BAKE").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
                    // Not drawn anew each second, with the page.
                    BakeSummary(bake: bake).equatable()
                }
                .padding()
                .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
            }
            if let trouble = bakes.trouble { Text(trouble).font(.subheadline).foregroundStyle(Look.done) }
            if !bakes.bakes.isEmpty {
                WideButton(title: "BAKES", detail: "\(bakes.bakes.count)") { showsBakes = true }
            }
        }
        .padding()
        .sheet(isPresented: $showsBakes) { BakesPage(log: bakes, backup: backup) }
    }

    /// Folded away once the flour is in: a tap brings it back.
    private var recipe: some View {
        Button { showsRecipe.toggle() } label: {
            if showsRecipe {
                SmallRecipe(parts: book.bake.parts, isWeighed: true)
            } else {
                HStack {
                    Text("\(book.bake.flourG) g flour, \(book.bake.waterPct) % water").foregroundStyle(Look.dim)
                    Spacer()
                    Text("Recipe").fontWeight(.semibold).foregroundStyle(Look.coffee)
                }
                .font(.subheadline)
                .padding(.horizontal, 4)
                .frame(minHeight: 44)
                .contentShape(Rectangle())
            }
        }
        .buttonStyle(.plain)
    }
}

/// How warm the proofing box is now, and how long the dough or the starter has
/// fermented.
private struct BoxGlance: View {
    let box: BoxReadings?
    let celsius: Double?
    /// What is counted, and since when; nil: the dough's first step is yet to come.
    let name: String
    let since: Date?
    let now: Date
    /// Where the graph begins: with the bake, or the starter.
    let from: Date?
    let marks: [ProofingMark]
    let onGraph: () -> Void

    var body: some View {
        if celsius != nil || since != nil {
            VStack(spacing: 10) {
                HStack(spacing: 12) {
                    if let celsius { temperature(celsius) }
                    if let since {
                        fact(name) {
                            Text(Kitchen.length(minutes: max(0, Int(now.timeIntervalSince(since) / 60)))).foregroundStyle(.white)
                        }
                    }
                }
                if let box, let last = box.minutes.last?.at {
                    // All of it, or an hour while there is less of it.
                    let shown = min(from ?? last, last.addingTimeInterval(-3600))
                    Button(action: onGraph) {
                        // Not drawn anew each second, with the page.
                        MiniGraph(box: BoxReadings(low: box.low, high: box.high, minutes: box.minutes.filter { $0.at >= shown }),
                                  marks: marks).equatable()
                            .frame(height: 64)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityLabel("The proofing box's graph")
                }
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 12)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
        }
    }

    /// Blue, green or red, as it is on the box's own page.
    private func temperature(_ celsius: Double) -> some View {
        // To a tenth, as the box's own page judges it.
        let shown = (celsius * 10).rounded() / 10
        let isCold = box.map { shown < $0.low } ?? false
        let isWarm = box.map { shown > $0.high } ?? false
        return fact(isCold ? "Box, too cold" : isWarm ? "Box, too warm" : "Box") {
            HStack(spacing: 10) {
                Text(String(format: "%.1f°", shown))
                    .foregroundStyle(isCold ? Look.time : isWarm ? Look.done : box == nil ? .white : Look.on)
                if box != nil { Lamp(isLit: !isCold && !isWarm) }
            }
        }
    }

    private func fact(_ name: String, @ViewBuilder _ value: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(name).font(.footnote).foregroundStyle(Look.dim)
            value().font(.system(size: 28, weight: .bold, design: .rounded).monospacedDigit())
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .frame(maxWidth: .infinity, alignment: .leading)
        .accessibilityElement(children: .combine)
    }
}

private struct MiniGraph: View, Equatable {
    let box: BoxReadings
    let marks: [ProofingMark]

    var body: some View {
        ProofingGlance(minutes: box.minutes.map { ($0.at, $0.celsius) }, range: box.low...max(box.low, box.high), marks: marks)
    }
}

/// What goes on the box's graph: the steps of the bake with a pizza's rises,
/// which are doughs too, and the starter beside them.
@MainActor private func proofingMarks(book: TimerBook, display: KitchenDisplay) -> [ProofingMark] {
    (bakeRuns(book: book, display: display) + book.runs(of: .pizza, at: .now)).map {
        ProofingMark(name: $0.title, from: $0.from, to: $0.to)
    } + book.runs(of: .starter, at: .now).map {
        ProofingMark(name: $0.title, from: $0.from, to: $0.to, isBeside: true)
    }
}

public struct PizzaPage: View {
    @ObservedObject var book: TimerBook
    let now: Date
    private let box: BoxReadings?
    private let plans: PlanBook?

    /// `box`: the proofing box's temperatures, when they are known.
    public init(book: TimerBook, now: Date, box: BoxReadings? = nil, plans: PlanBook? = nil) {
        self.plans = plans
        self.book = book
        self.now = now
        self.box = box
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            TroubleNote(book: book)
            Recipe(parts: book.pizza.parts)
            ForEach(book.pizza.lines) { line in
                SetRow(name: line.name, value: line.value) { book.pizza.adjust(line, $0) }
            }
            LooseCard(.pizza, book: book, now: now, box: box)
            if let plans { PlanButton(kind: .pizza, plans: plans, book: book, now: now) }
        }
        .padding()
    }
}

/// A page that asks the proofing box how warm it is while something of its own
/// rises, to say so and to tell when that needs longer.
private struct RisingTab<Page: View>: View {
    let box: ProofingBox
    let isRising: Bool
    @ViewBuilder let page: (Date, BoxReadings?, Double?) -> Page
    @Environment(\.scenePhase) private var phase

    var body: some View {
        TimelineView(.periodic(from: .now, by: 1)) { page($0.date, readings, readings == nil ? nil : box.reading?.main.celsius) }
            .task(id: phase == .active && isRising) {
                while phase == .active, isRising, !Task.isCancelled {
                    await box.refresh()
                    try? await Task.sleep(for: .seconds(10))
                }
            }
    }

    /// None from a box that is silent now, or out of reach.
    private var readings: BoxReadings? {
        guard box.isFound, let reading = box.reading, reading.main.celsius != nil else { return nil }
        return BoxForBakes.readings(reading, in: DateInterval(start: .distantPast, end: .distantFuture))
    }
}

/// The proofing box, asked for while its page is up, by SOURDOUGH and
/// PIZZA while something of theirs rises, and once more when a bake is over (BoxForBakes): until
/// then nothing is looked for on the network.
/// The steps of the bake are marked on its graph with a pizza's rises, which are
/// doughs too, and the starter beside them.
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

/// The kitchen's brew is followed and felt whichever page is up, with nothing
/// to press: brewing there, the phone is what is felt as the Sonos is what is
/// heard.
private struct Companion: View {
    @ObservedObject var display: KitchenDisplay
    let feel: PourFeel

    var body: some View {
        Color.clear
            .task { await feel.follow() }
            .task(id: display.isOn) { if display.isOn { await display.followBrew() } }
    }
}

/// The whole app: a tab for each page.
public struct RootView: View {
    @ObservedObject var book: TimerBook
    let coffee: Coffee
    let log: BrewLog
    let bakes: BakeLog
    let display: KitchenDisplay
    let feel: PourFeel
    let proofing: ProofingBox
    let plans: PlanBook
    let backup: BakeBackup
    @State private var tab = Tab.coffee

    private enum Tab { case coffee, timers, sourdough, proofing, pizza }

    public init(book: TimerBook, coffee: Coffee, log: BrewLog, bakes: BakeLog, display: KitchenDisplay,
                feel: PourFeel, proofing: ProofingBox, plans: PlanBook, backup: BakeBackup) {
        self.backup = backup
        self.plans = plans
        self.bakes = bakes
        self.proofing = proofing
        self.feel = feel
        self.log = log
        self.book = book
        self.coffee = coffee
        self.display = display
    }

    public var body: some View {
        TabView(selection: $tab) {
            page { CoffeePage(coffee: coffee, log: log, display: display, feel: feel) }
                .tabItem { Label("Coffee", systemImage: "cup.and.saucer") }
                .tag(Tab.coffee)
            page { TimelineView(.periodic(from: .now, by: 1)) { TimersPage(book: book, display: display, now: $0.date) } }
                .tabItem { Label("Timers", systemImage: "timer") }
                .tag(Tab.timers)
            page {
                RisingTab(box: proofing, isRising: book.timer(of: .starter) != nil || !book.steps.isEmpty) {
                    SourdoughPage(book: book, bakes: bakes, now: $0, box: $1, celsius: $2,
                                  marks: proofingMarks(book: book, display: display), plans: plans, backup: backup) { tab = .proofing }
                }
            }
                .tabItem { Label { Text("Sourdough") } icon: { Loaf.image } }
                .tag(Tab.sourdough)
            ProofingPage(box: proofing, book: book, bakes: bakes, display: display, backup: backup)
                .tabItem { Label("Proofing", systemImage: "thermometer.medium") }
                .tag(Tab.proofing)
            page {
                RisingTab(box: proofing, isRising: book.timer(of: .pizza) != nil) { now, box, _ in
                    PizzaPage(book: book, now: now, box: box, plans: plans)
                }
            }
                .tabItem { Label("Pizza", systemImage: "circle.grid.2x2") }
                .tag(Tab.pizza)
        }
        .tint(Look.coffee)
        .preferredColorScheme(.dark)
        .background { Companion(display: display, feel: feel) }
        .background { BoxForBakes(log: bakes, box: proofing) }
        .background { BakesToKitchen(backup: backup, log: bakes, display: display) }
    }

    private func page(@ViewBuilder _ content: () -> some View) -> some View {
        ScrollView { content() }
            .scrollDismissesKeyboard(.interactively)
            .background(Look.paper)
    }
}
