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
                SetRow(name: "NEW TIMER", value: Kitchen.length(minutes: minutes), fill: Look.raised) {
                    minutes = Kitchen.adjust(minutes: minutes, by: $0)
                }
                HStack(spacing: 10) {
                    TextField("", text: $name, prompt: Text("Name").foregroundStyle(Look.dim))
                        .textFieldStyle(.plain)
                        .padding(.horizontal, 14)
                        .frame(minHeight: 52)
                        .foregroundStyle(.white)
                        .background(Look.paper, in: RoundedRectangle(cornerRadius: 14))
                        .accessibilityLabel("Name of the new timer")
                        .submitLabel(.done)
                    StepButton(title: "START", strong: true) {
                        let (title, length) = (name, minutes)
                        Keyboard.down()
                        Task {
                            if await book.start(title: title, minutes: length) { name = "" }
                        }
                    }
                    .frame(width: 128)
                }
            }
            .padding()
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))

            if !book.recents.isEmpty {
                Text("RECENT").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
                HStack(spacing: 10) {
                    ForEach(book.recents.prefix(3)) { recent in
                        Tile(title: recent.title, detail: Kitchen.length(minutes: recent.minutes)) {
                            Task { await book.start(title: recent.title, minutes: recent.minutes) }
                        }
                    }
                }
            }

            kitchen
        }
        .padding()
    }

    @ViewBuilder private var kitchen: some View {
        if display.isOn {
            Toggle(isOn: $display.ringsThere) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Alarm in the kitchen too").foregroundStyle(.white)
                    if !display.isFound { Text("Not connected").font(.footnote).foregroundStyle(Look.dim) }
                }
            }
            .tint(Look.coffee)
            .padding(.horizontal, 16)
            .frame(minHeight: 56)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
            .contextMenu { Button("Disconnect", role: .destructive) { display.isOn = false } }
        } else {
            WideButton(title: "SHOW KITCHEN TIMERS") {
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
        .accessibilityLabel(rings ? "Mute \(title) in the kitchen" : "Unmute \(title) in the kitchen")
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
                Button("ALARM HERE TOO") { Task { await book.ringToo(timer) } }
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
        return VStack(spacing: 10) {
            runningRow(timer, isDone: isDone)
            if !isDone { RetimeRow(book: book, timer: timer, now: now, fill: Look.raised) }
        }
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    private func runningRow(_ timer: KitchenTimer, isDone: Bool) -> some View {
        // A leg that rang has a stop to come: the round button would end all of it, and is no tick.
        let isOver = isDone && timer.then == nil
        return HStack {
            VStack(alignment: .leading, spacing: 0) {
                Text(isOver ? "DONE" : isDone ? "NOW" : Kitchen.left(timer.endsAt.timeIntervalSince(now)))
                    .font(.system(size: 58, weight: .bold, design: .rounded).monospacedDigit())
                    .foregroundStyle(isDone ? Look.done : .white)
                    .minimumScaleFactor(0.6)
                    .lineLimit(1)
                // What is due is done on the levain's own card, on DOUGH.
                Text(isDone && !isOver ? StepWords.due(timer.words)
                     : "\(StepWords.wait(timer.words)) · \(Kitchen.length(minutes: timer.minutes))")
                    .foregroundStyle(Look.dim)
            }
            Spacer()
            if !isDone, let rings = display.rings(timer) {
                speaker(timer.title, rings: rings) { display.setRings(timer, !rings) }
            }
            Button { book.remove(timer) } label: {
                Image(systemName: isOver ? "checkmark" : "xmark")
                    .font(.title2.weight(.bold))
                    .frame(width: 56, height: 56)
                    .foregroundStyle(isOver ? .black : Look.dim)
                    .background(isOver ? Look.coffee : Look.paper, in: Circle())
            }
            .buttonStyle(.plain)
            .accessibilityLabel(isOver ? "Put \(StepWords.shown(timer.title)) away" : "Stop \(StepWords.shown(timer.title))")
        }
    }
}

/// The recipe until the first step starts, then the way to the fridge. Over
/// it, the doughs that are in the fridge already, until they are baked.
public struct SourdoughPage: View {
    @ObservedObject var book: TimerBook
    @ObservedObject var bakes: BakeLog
    let now: Date
    private let box: BoxReadings?
    private let celsius: Double?
    private let marks: [ProofingMark]
    private let onGraph: () -> Void
    private let asked: Int?
    /// A new bread is being set: its recipe and its steps are up.
    private let isSetting: Bool
    /// Whether the starter's timer is being set, where the page above says so.
    private let starterOpen: Binding<Bool>?
    /// Not a new bread after all; nil: there is no way back to offer.
    private let onClose: (() -> Void)?
    @State private var setsStarter: Bool
    @State private var showsRecipe = false
    @State private var asksToStop = false

    /// `box`: the proofing box's temperatures, when they are known, and the one
    /// it has now; `marks` what is on its graph, and `onGraph` opens that.
    public init(book: TimerBook, bakes: BakeLog, now: Date, box: BoxReadings? = nil, celsius: Double? = nil,
                marks: [ProofingMark] = [], plans: PlanBook? = nil, backup: BakeBackup? = nil,
                onGraph: @escaping () -> Void = {}) {
        self.init(book: book, bakes: bakes, now: now, box: box, celsius: celsius, marks: marks, onGraph: onGraph, asked: nil)
    }

    /// With a step tapped out of turn, or the starter about to be set, for a
    /// picture of it. `plans` and `backup` are the page's above it now.
    init(book: TimerBook, bakes: BakeLog, now: Date, box: BoxReadings? = nil, celsius: Double? = nil,
         marks: [ProofingMark] = [], plans: PlanBook? = nil, backup: BakeBackup? = nil,
         onGraph: @escaping () -> Void = {}, asked: Int?,
         setsStarter: Bool = false, isSetting: Bool = true, starter: Binding<Bool>? = nil, onClose: (() -> Void)? = nil) {
        self.isSetting = isSetting
        self.starterOpen = starter
        self.onClose = onClose
        self.marks = marks
        self.onGraph = onGraph
        self.celsius = celsius
        self.box = box
        _setsStarter = State(initialValue: setsStarter)
        self.book = book
        self.bakes = bakes
        self.now = now
        self.asked = asked
    }

    /// NOW: the dough in hand, and nothing that only waits. One in the fridge
    /// is in WAITING, and one that is baked in BAKES.
    public var body: some View {
        let line = book.line(at: now)
        // In hand: begun, and neither done with its folds nor paused in the fridge.
        let isOn = line.isBaking && book.pause == nil
        let sets = isSetting && !line.isUnderWay && book.pause == nil
        // Alone, the starter has the top of the page, as a bake would.
        let starter = isOn || sets ? nil : book.timer(of: .starter)
        let bulk = isOn ? book.bulk(at: now, box: box) : nil
        // Out of the fridge, or in the oven: with a bake under way they are below
        // its step, whose buttons are to stay in reach.
        let counter = bakes.afterBulk(now: now).filter { $0.stage == .out || $0.stage == .oven }
        let isOpen = starterOpen ?? $setsStarter
        VStack(alignment: .leading, spacing: 14) {
            TroubleNote(book: book)
            if !isOn { ForEach(counter) { FridgeCard(log: bakes, bake: $0, now: now) } }
            if isOn, !book.track.isEmpty {
                DoughCard(book: book, box: box, celsius: celsius, now: now, onGraph: onGraph)
            } else if isOn {
                // Low, to leave room for how far the bulk is.
                BoxGlance(box: box, celsius: celsius, now: now, marks: marks, isLow: true, onGraph: onGraph)
            } else if let starter {
                BoxGlance(box: box, celsius: celsius, name: "Since feeding", since: book.fedAt ?? starter.startedAt, now: now,
                          marks: marks, onGraph: onGraph)
                LooseCard(.starter, book: book, now: now, box: box, isOpen: isOpen, isLarge: true)
            } else {
                BoxGlance(box: box, celsius: celsius, now: now, marks: marks, onGraph: onGraph)
            }
            if sets {
                HStack {
                    Text("NEW BREAD").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
                    Spacer()
                    if let onClose { small("Cancel", Look.dim, action: onClose) }
                }
                SmallRecipe(parts: book.bake.parts, isWeighed: false)
                SetRow(name: "FLOUR", value: "\(book.bake.flourG) g") { book.bake.adjustFlour($0) }
                SetRow(name: "WATER", value: "\(book.bake.waterPct) %") { book.bake.adjustWater($0) }
            }
            if isOn || sets {
                BakeSteps(book: book, line: line, now: now, box: box, bulk: bulk, asked: asked, showsRecipe: $showsRecipe)
            }
            // Under the step: its buttons are to be there without scrolling.
            if let bulk {
                BulkCard(book: book, bulk: bulk, box: box, now: now, offersJar: !line.rows.contains { $0.place == .ready && $0.id == BakeLine.fold })
            }
            if isOn, showsRecipe {
                Button { showsRecipe = false } label: { SmallRecipe(parts: book.bake.parts, isWeighed: true) }
                    .buttonStyle(.plain)
                    .accessibilityHint("Hides the recipe")
            }
            if isOn { ForEach(counter) { FridgeCard(log: bakes, bake: $0, now: now) } }
            // Steps were left out, and none begun: back to all of them.
            if sets, line.canStop {
                small("Stop bake", Look.done) { asksToStop = true }.frame(maxWidth: .infinity, alignment: .trailing)
            }
            if starter == nil { LooseCard(.starter, book: book, now: now, box: box, isOpen: isOpen) }
            if !isOn, !sets, starter == nil, counter.isEmpty, !isOpen.wrappedValue {
                VStack(alignment: .leading, spacing: 4) {
                    Text("No dough in progress").font(.headline).foregroundStyle(.white)
                    Text("Tap + to start a bread, a pizza or a levain.").font(.subheadline).foregroundStyle(Look.dim)
                }
                .padding(.horizontal, 4)
            }
            if let trouble = bakes.trouble { Text(trouble).font(.subheadline).foregroundStyle(Look.done) }
        }
        .padding()
        .confirmationDialog("Stop this bake?", isPresented: $asksToStop, titleVisibility: .visible) {
            Button("Stop the bake", role: .destructive) { book.stopBake() }
            Button("Keep going", role: .cancel) {}
        } message: {
            Text("The timer stops and the bake isn't saved.")
        }
    }

    private func small(_ title: String, _ colour: Color, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title).font(.subheadline.weight(.semibold)).foregroundStyle(colour)
                .frame(minHeight: 44)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }
}

/// How warm the proofing box is now, and how long the dough or the starter has
/// fermented.
struct BoxGlance: View {
    let box: BoxReadings?
    let celsius: Double?
    /// What is counted, and since when; nil: nothing is yet.
    var name = ""
    var since: Date?
    let now: Date
    let marks: [ProofingMark]
    /// All in one line, the graph too.
    var isLow = false
    let onGraph: () -> Void

    var body: some View {
        Button(action: onGraph) {
            VStack(spacing: 10) {
                HStack(spacing: 12) {
                    temperature
                    if isLow { graph(height: 40) }
                    if let since {
                        fact(name) {
                            Text(Kitchen.length(minutes: max(0, Int(now.timeIntervalSince(since) / 60)))).foregroundStyle(.white)
                        }
                    }
                    Image(systemName: "chevron.right").fontWeight(.semibold).foregroundStyle(Look.coffee)
                }
                if !isLow { graph(height: 64) }
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 12)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityHint("Opens the proofing box")
    }

    @ViewBuilder private func graph(height: CGFloat) -> some View {
        if let box, let last = box.minutes.last?.at {
            // Three hours, as the box's own page has at first: the same graph on every page.
            let shown = last.addingTimeInterval(-3 * 3600)
            // Not drawn anew each second, with the page.
            MiniGraph(box: BoxReadings(low: box.low, high: box.high, minutes: box.minutes.filter { $0.at >= shown }),
                      marks: marks).equatable()
                .frame(height: height)
        }
    }

    private var temperature: some View {
        let state = BoxState(celsius: celsius, box: box)
        return fact(state.name) {
            HStack(spacing: 10) {
                Text(state.number).foregroundStyle(state.colour)
                if celsius != nil, box != nil { Lamp(isLit: state.isRight) }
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

/// The box's temperature in words and colours: blue, green or red, as on its
/// own page, which judges it to a tenth too.
struct BoxState {
    let number: String
    let name: String
    let colour: Color
    let isRight: Bool

    init(celsius: Double?, box: BoxReadings?) {
        guard let celsius else {
            (number, name, colour, isRight) = ("–", "Box, no reading", Look.dim, false)
            return
        }
        let shown = (celsius * 10).rounded() / 10
        number = String(format: "%.1f°", shown)
        guard let box else {
            (name, colour, isRight) = ("Box", .white, false)
            return
        }
        isRight = (box.low...max(box.low, box.high)).contains(shown)
        name = isRight ? "Box" : shown < box.low ? "Box, too cold" : "Box, too warm"
        colour = isRight ? Look.on : shown < box.low ? Look.time : Look.done
    }
}

private struct MiniGraph: View, Equatable {
    let box: BoxReadings
    let marks: [ProofingMark]

    var body: some View {
        ProofingGlance(minutes: box.minutes.map { ($0.at, $0.celsius) }, range: box.low...max(box.low, box.high), marks: marks)
    }
}

public struct PizzaPage: View {
    @ObservedObject var book: TimerBook
    let now: Date
    private let box: BoxReadings?
    private let celsius: Double?
    private let marks: [ProofingMark]
    private let plans: PlanBook?
    private let onGraph: () -> Void
    @State private var setsRise = false
    @State private var showsMore = false

    /// `box`, `celsius`, `marks` and `onGraph` are as SOURDOUGH's.
    public init(book: TimerBook, now: Date, box: BoxReadings? = nil, celsius: Double? = nil,
                marks: [ProofingMark] = [], plans: PlanBook? = nil, onGraph: @escaping () -> Void = {}) {
        self.celsius = celsius
        self.marks = marks
        self.onGraph = onGraph
        self.plans = plans
        self.book = book
        self.now = now
        self.box = box
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            TroubleNote(book: book)
            let rise = book.timer(of: .pizza)
            if let rise {
                BoxGlance(box: box, celsius: celsius, name: "Rising so far", since: rise.startedAt, now: now,
                          marks: marks, onGraph: onGraph)
                LooseCard(.pizza, book: book, now: now, box: box, isOpen: $setsRise, isLarge: true)
            } else {
                BoxGlance(box: box, celsius: celsius, now: now, marks: marks, onGraph: onGraph)
            }
            SmallRecipe(parts: book.pizza.parts, isWeighed: rise != nil)
            // How many and how big, until it is mixed; the dough itself is seldom another.
            let lines = book.pizza.lines, always = rise == nil ? 2 : 0
            ForEach(lines.prefix(always)) { row($0) }
            WideButton(title: showsMore ? "LESS" : "MORE", detail: showsMore ? "" : Self.shares(lines.dropFirst(2))) {
                showsMore.toggle()
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            if showsMore { ForEach(lines.dropFirst(always)) { row($0) } }
            if rise == nil { LooseCard(.pizza, book: book, now: now, box: box, isOpen: $setsRise) }
            HStack(spacing: 10) {
                if rise == nil, !setsRise { Tile(title: "RISE", detail: "start timer") { setsRise = true } }
                if let plans { PlanButton(kind: .pizza, plans: plans, book: book, now: now) }
            }
        }
        .padding()
    }

    private func row(_ line: Pizza.Line) -> some View {
        SetRow(name: line.name, value: line.value) { book.pizza.adjust(line, $0) }
    }

    /// "62 % water, 20 % sourdough, 3.0 % salt"
    private static func shares(_ lines: ArraySlice<Pizza.Line>) -> String {
        lines.filter { $0.value.contains("%") }.map { "\($0.value) \($0.name.lowercased())" }.joined(separator: ", ")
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

    private enum Tab { case coffee, timers, dough }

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
            DoughPage(book: book, bakes: bakes, display: display, box: proofing, plans: plans, backup: backup)
                .tabItem { Label { Text("Dough") } icon: { Loaf.image } }
                .tag(Tab.dough)
        }
        .tint(Look.coffee)
        .preferredColorScheme(.dark)
        .onChange(of: tab) { Keyboard.down() }
        .background { Companion(display: display, feel: feel) }
        .background { BoxForBakes(log: bakes, book: book, box: proofing) }
        .background { BakesToKitchen(backup: backup, log: bakes, display: display) }
    }

    private func page(@ViewBuilder _ content: () -> some View) -> some View {
        ScrollView { content() }
            .putsKeyboardAway()
            .background(Look.paper)
    }
}
