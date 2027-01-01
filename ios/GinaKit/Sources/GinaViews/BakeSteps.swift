import GinaKit
import SwiftUI

/// The bake's steps down one line: ticked behind, large where it is now, and
/// quiet ahead. The next thing to do is the one button that stands out. One
/// out of turn can still be started, but it asks first. With the bake under way
/// it is the step it has come to, as large as there is room for, over a row of
/// them all.
struct BakeSteps: View {
    @ObservedObject var book: TimerBook
    let line: BakeLine
    let now: Date
    let box: BoxReadings?
    /// How far the bulk is; nil: that isn't known.
    let bulk: BulkProgress?
    /// The bake in the fridge goes on after all; nil: it can't.
    let onReopen: (() -> Void)?
    /// The recipe, shown or not, where it can be asked for: behind the •••.
    private let showsRecipe: Binding<Bool>?
    /// The step tapped out of turn.
    @State private var asked: Int?
    @State private var isBusy = false
    /// Pause, or done with the folds: asked, as both are the fridge.
    @State private var asksFridge = false
    /// What is seldom wanted: the recipe, another step, stopping.
    @State private var showsMore = false
    @State private var showsDots = false

    init(book: TimerBook, line: BakeLine, now: Date, box: BoxReadings? = nil, bulk: BulkProgress? = nil, asked: Int? = nil,
         onReopen: (() -> Void)? = nil, showsRecipe: Binding<Bool>? = nil) {
        self.showsRecipe = showsRecipe
        self.book = book
        self.line = line
        self.now = now
        self.box = box
        self.bulk = bulk
        self.onReopen = onReopen
        _asked = State(initialValue: asked)
    }

    var body: some View {
        if line.isBaking { underWay } else { list }
    }

    private var list: some View {
        VStack(alignment: .leading, spacing: 0) {
            ForEach(line.rows) { row in
                content(row)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.leading, 48)
                    .overlay(alignment: .topLeading) { mark(row) }
            }
        }
    }

    // MARK: Under way

    private var underWay: some View {
        VStack(spacing: 14) {
            ForEach(line.rows) { row in
                switch row.place {
                case .running(let timer): large(row, timer)
                case .paused(let pause): paused(row, pause)
                case .ready: ready(row)
                default: EmptyView()
                }
            }
            // The steps in a row, when another is wanted: seldom, so behind the •••.
            if book.pause == nil, showsDots || line.rows.contains(where: isAsked) {
                HStack(alignment: .top, spacing: 0) {
                    ForEach(Array(dots.enumerated()), id: \.offset) { i, dot in stop(dot, i) }
                }
            }
            if let row = line.rows.first(where: isAsked) { ask(row) }
        }
        // Else the texts shrink to save height, with room to spare.
        .fixedSize(horizontal: false, vertical: true)
        // The fridge is two things: a pause at any time, or the end of the folds.
        .confirmationDialog("Into the fridge", isPresented: $asksFridge, titleVisibility: .visible) { fridgeChoices }
        .background {
            Color.clear.confirmationDialog("This bread", isPresented: $showsMore, titleVisibility: .visible) {
                if let showsRecipe {
                    Button(showsRecipe.wrappedValue ? "Hide the recipe" : "Recipe, \(book.bake.flourG) g, \(book.bake.waterPct) %") {
                        showsRecipe.wrappedValue.toggle()
                    }
                }
                if book.pause == nil {
                    Button(showsDots ? "Hide the steps" : "Go to another step") { showsDots.toggle() }
                    // Where FRIDGE… has no room of its own.
                    if !hasFridgeButton { fridgeChoices }
                }
                if let timer = runningTimer { Button("Stop \(timer.title)'s timer") { book.remove(timer) } }
                if line.canStop { Button("Stop bake without saving", role: .destructive) { book.stopBake() } }
                Button("Close", role: .cancel) {}
            }
        }
    }

    @ViewBuilder private var fridgeChoices: some View {
        Button("Pause in the fridge, resume later") { once { book.pauseBake() } }
        if let fridge = line.rows.last { Button("Into the fridge, folds finished") { start(fridge.step) } }
    }

    private var runningTimer: KitchenTimer? {
        for case .running(let timer) in line.rows.map(\.place) { return timer }
        return nil
    }

    /// A step that runs has it, and a fold that is ready.
    private var hasFridgeButton: Bool {
        line.rows.contains { row in
            if case .running = row.place { return true }
            return row.place == .ready && isFold(row)
        }
    }

    private var fridgeButton: some View {
        StepButton(title: "FRIDGE…", strong: bulk?.isReady == true) { asksFridge = true }
            .disabled(isBusy)
            .accessibilityLabel("Into the fridge")
            .accessibilityHint("Choose a pause or the end of the folds")
    }

    private var moreButton: some View {
        Button { showsMore = true } label: {
            Image(systemName: "ellipsis")
                .font(.headline)
                .foregroundStyle(Look.coffee)
                .frame(width: 48, height: 34)
                .background(Look.raised, in: Capsule())
                .frame(minHeight: 44)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .padding(.vertical, -6) // what is tapped is higher than what is seen
        .accessibilityLabel("More: the recipe, another step, stopping")
    }

    private func large(_ row: BakeLine.Row, _ timer: KitchenTimer) -> some View {
        let left = timer.endsAt.timeIntervalSince(now)
        return VStack(alignment: .leading, spacing: 12) {
            HStack {
                VStack(alignment: .leading, spacing: 2) {
                    Text(StepWords.wait(timer.title)).font(.title3.weight(.bold))
                    Text(StepWords.when(timer.title, timer.endsAt.formatted(date: .omitted, time: .shortened)))
                        .font(.subheadline).foregroundStyle(Look.dim)
                }
                Spacer()
                moreButton
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            Text(Kitchen.left(left))
                .font(.system(size: 96, weight: .bold, design: .rounded).monospacedDigit())
                .lineLimit(1)
                .minimumScaleFactor(0.5)
                .frame(maxWidth: .infinity, minHeight: 96, maxHeight: 96, alignment: .leading)
            StepBar(gone: 1 - left / (Double(timer.minutes) * 60))
            RetimeRow(book: book, timer: timer, now: now)
            if let pace = book.pace(at: now) {
                PaceOffer(pace: pace, timer: timer, isBusy: isBusy) { _ in once { await book.follow(pace) } }
                    .id("dough \(timer.id)")
            } else if let pace = box.flatMap({ BoxPace($0, timer: timer, meant: book.given(row.step), now: now) }) {
                PaceOffer(pace: pace, timer: timer, isBusy: isBusy) { more in once { await book.extend(timer, by: more) } }
                    .id(timer.id)
            }
            // Stopping its timer is behind the •••: seldom wanted, and not by accident.
            HStack(spacing: 10) {
                fridgeButton.frame(maxWidth: isFold(row) ? 124 : .infinity)
                if isFold(row) {
                    StepButton(title: "FOLD NOW", strong: false) { start(row.step) }
                        .disabled(isBusy)
                }
            }
        }
        .stepCard()
    }

    /// A step's place in the row. The folds behind share one, or the names would
    /// have no room.
    private struct Dot {
        let name: String
        let row: BakeLine.Row
        let place: BakeLine.Place
    }

    private var dots: [Dot] {
        let names = ["Preferment", "Stretch", "Folds", "Fridge"]
        return line.rows.flatMap { row -> [Dot] in
            guard isFold(row) else { return [Dot(name: names[row.id], row: row, place: row.place)] }
            let done = line.folds > 1 ? [Dot(name: "\(line.folds) folds", row: row, place: .done)]
                : (0..<line.folds).map { _ in Dot(name: "Fold 1", row: row, place: .done) }
            return done + [Dot(name: row.isCurrent ? "Fold \(line.folds + 1)" : "Folds", row: row, place: row.place)]
        }
    }

    private func stop(_ dot: Dot, _ i: Int) -> some View {
        let isNow = dot.row.isCurrent && dot.place != .done
        let isBehind = dot.row.id < current || (dot.row.id == current && !isNow)
        return Button { asked = dot.row.id } label: {
            VStack(spacing: 6) {
                ZStack {
                    HStack(spacing: 0) {
                        thread(i == 0 ? .clear : isBehind || isNow ? Look.coffee : Look.thread, wide: true)
                        thread(i == dots.count - 1 ? .clear : isBehind ? Look.coffee : Look.thread, wide: true)
                    }
                    StepMark(number: nil, place: dot.place)
                }
                Text(dot.name).font(.caption).foregroundStyle(isNow ? .white : Look.dim)
                    .lineLimit(1)
                    .minimumScaleFactor(0.7)
            }
            .frame(maxWidth: .infinity)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .allowsHitTesting(!dot.row.isCurrent && book.pause == nil)
    }

    // MARK: The line

    private var current: Int { line.rows.first { $0.isCurrent }?.id ?? 0 }

    private func mark(_ row: BakeLine.Row) -> some View {
        VStack(spacing: 0) {
            thread(row.id == 0 ? .clear : row.id <= current ? Look.coffee : Look.thread)
                .frame(height: isLarge(row) ? 14 : 7)
            StepMark(number: row.id + 1, place: row.place)
            thread(row.id == line.rows.count - 1 ? .clear : row.id < current ? Look.coffee : Look.thread)
                .frame(maxHeight: .infinity)
        }
        .accessibilityHidden(true)
    }

    private func thread(_ colour: Color, wide: Bool = false) -> some View {
        Rectangle().fill(colour).frame(width: wide ? nil : 3, height: wide ? 3 : nil)
    }

    private func isLarge(_ row: BakeLine.Row) -> Bool { row.isCurrent || row.place == .choice || isAsked(row) }

    // MARK: A step

    @ViewBuilder private func content(_ row: BakeLine.Row) -> some View {
        if isAsked(row) {
            ask(row).padding(.top, 4).padding(.bottom, 10)
        } else {
            switch row.place {
            case .running(let timer):
                running(row, timer).padding(.top, 4).padding(.bottom, 10)
            case .ready:
                ready(row).padding(.top, 4).padding(.bottom, 10)
            case .choice:
                StepButton(title: "INTO THE FRIDGE", strong: false) { start(row.step) }
                    .disabled(isBusy)
                    .padding(.top, 5)
            case .over:
                over.padding(.top, 4)
            case .done, .skipped, .next, .later, .paused:
                quiet(row)
            }
        }
    }

    private func ready(_ row: BakeLine.Row) -> some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(alignment: .firstTextBaseline) {
                Text(isFold(row) ? "\(row.step.name) \(line.folds + 1)" : row.step.name).font(.title3.weight(.bold))
                Spacer()
                Text("in \(length(row.step))").foregroundStyle(Look.dim)
                if line.isBaking { moreButton }
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            if isFold(row) { FoldDots(done: line.folds, isFolding: false) }
            if isFold(row), bulk?.canRead == true { JarRow(book: book, box: box, now: now) }
            HStack(spacing: 10) {
                if isFold(row), line.isBaking { fridgeButton.frame(width: 124) }
                if !isFold(row) {
                    StepButton(title: "SKIP", strong: false, action: skip)
                        .frame(width: 96)
                        .accessibilityLabel("Skip \(row.step.name)")
                }
                StepButton(title: StepWords.start(step: row.id, folds: line.folds, before: row.id > 0 && line.rows[row.id - 1].place == .done),
                           strong: !(isFold(row) && bulk?.isReady == true)) { start(row.step) }
            }
            .disabled(isBusy)
        }
        .stepCard()
        .overlay(RoundedRectangle(cornerRadius: 18).stroke(Look.coffee, lineWidth: 2))
    }

    private func running(_ row: BakeLine.Row, _ timer: KitchenTimer) -> some View {
        let left = timer.endsAt.timeIntervalSince(now)
        return VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text(Kitchen.left(left))
                    .font(.system(size: 58, weight: .bold, design: .rounded).monospacedDigit())
                    .minimumScaleFactor(0.6)
                    .lineLimit(1)
                Spacer()
                Button { book.remove(timer) } label: {
                    Image(systemName: "xmark")
                        .font(.title2.weight(.bold))
                        .frame(width: 52, height: 52)
                        .foregroundStyle(Look.dim)
                        .background(Look.paper, in: Circle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel("Stop \(timer.title)")
            }
            StepBar(gone: 1 - left / (Double(timer.minutes) * 60))
            HStack(alignment: .firstTextBaseline) {
                Text(StepWords.wait(timer.title)).font(.headline)
                Spacer()
                Text(StepWords.when(timer.title, timer.endsAt.formatted(date: .omitted, time: .shortened)))
                    .font(.subheadline).foregroundStyle(Look.dim)
            }
            if let pace = book.pace(at: now) {
                PaceOffer(pace: pace, timer: timer, isBusy: isBusy) { _ in once { await book.follow(pace) } }
                    .id("dough \(timer.id)")
            } else if let pace = box.flatMap({ BoxPace($0, timer: timer, meant: book.given(row.step), now: now) }) {
                PaceOffer(pace: pace, timer: timer, isBusy: isBusy) { more in once { await book.extend(timer, by: more) } }
                    .id(timer.id)
            }
            if isFold(row) {
                FoldDots(done: line.folds, isFolding: true)
                StepButton(title: "FOLD NOW", strong: false) { start(row.step) }
                    .disabled(isBusy)
            }
        }
        .stepCard()
    }

    private var over: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("IN THE FRIDGE").font(.title3.weight(.bold))
            // Kept, it goes on at the top of the page, whatever is begun here.
            Text("\(FoldDots.words(line.folds)). " + (onReopen == nil ? "The bulk is done." : "The bulk is done. Continue this dough above. You can start a new bake at the same time."))
                .font(.subheadline).foregroundStyle(Look.dim)
                .fixedSize(horizontal: false, vertical: true)
            StepButton(title: "NEW BAKE", strong: true) { book.newBake() }
            if let onReopen { StepButton(title: "PAUSE ONLY, RESUME LATER", strong: false, action: onReopen) }
        }
        .stepCard()
    }

    private func quiet(_ row: BakeLine.Row) -> some View {
        Button { if !line.isOver { asked = row.id } } label: {
            HStack {
                Text(row.step.name).font(.headline)
                    .foregroundStyle(row.place == .next ? .white : row.isBehind ? Look.dim : Color(white: 0.78))
                Spacer()
                Text(note(row)).font(.subheadline).foregroundStyle(Look.dim)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            .frame(minHeight: 48)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .allowsHitTesting(!line.isOver) // not disabled: that would fade what was done
    }

    private func note(_ row: BakeLine.Row) -> String {
        let length = Kitchen.length(minutes: row.step.minutes)
        switch row.place {
        case .skipped: return "skipped"
        case .done: return isFold(row) ? FoldDots.words(line.folds) : "done"
        default:
            if row.step.minutes == 0 { return "when the folds are done" }
            if row.place == .next { return "next · \(length)" }
            return isFold(row) ? "\(length), repeated" : length
        }
    }

    // MARK: In the fridge for a while

    private func paused(_ row: BakeLine.Row, _ pause: Pause) -> some View {
        let next = isFold(row) ? "\(row.step.name) \(line.folds + 1)" : row.step.name
        return VStack(alignment: .leading, spacing: 12) {
            HStack(alignment: .firstTextBaseline) {
                Text("IN THE FRIDGE").font(.title3.weight(.bold))
                Spacer()
                Text("\(Kitchen.length(minutes: max(0, Int(now.timeIntervalSince(pause.at) / 60)))), since \(PlanPage.time(pause.at, from: now))")
                    .foregroundStyle(Look.dim)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            Text(pause.title == nil ? "\(next) is next." : "\(Kitchen.length(minutes: pause.minutesLeft)) left until \(next).")
                .font(.subheadline)
            SetRow(name: "\(book.bake.flourG) G FLOUR, WARM-UP TIME", value: Kitchen.length(minutes: book.warmMinutes), fill: Look.raised) { book.adjustWarmth($0) }
            Text(outNow(row, pause, next)).font(.subheadline).foregroundStyle(Look.dim)
            StepButton(title: "RESUME", strong: true) { once { await book.takeOut() } }.disabled(isBusy)
            if let fridge = line.rows.last {
                StepButton(title: "FINISHED, BAKE FROM COLD", strong: false) { start(fridge.step) }.disabled(isBusy)
            }
        }
        .stepCard()
    }

    /// What taking it out now comes to.
    private func outNow(_ row: BakeLine.Row, _ pause: Pause, _ next: String) -> String {
        let warm = book.warming(at: now).map { "warm at \(PlanPage.time($0.warmAt, from: now))" } ?? "already warm"
        let own = pause.title == nil ? row.step.minutes : pause.minutesLeft
        let minutes = own + book.extraMinutes(for: own, at: now)
        return "If taken out now: \(next) at \(PlanPage.time(now.addingTimeInterval(Double(minutes) * 60), from: now)), \(warm)."
    }

    /// With what a cold dough gets on top.
    private func length(_ step: Bake.Step) -> String {
        let extra = book.extraMinutes(for: step.minutes, at: now)
        return Kitchen.length(minutes: step.minutes) + (extra > 0 ? " + \(Kitchen.length(minutes: extra)) to warm" : "")
    }

    // MARK: Out of turn

    /// Not once the bake has come to it by itself.
    private func isAsked(_ row: BakeLine.Row) -> Bool {
        asked == row.id && !row.isCurrent && !line.isOver && book.pause == nil
    }

    private func ask(_ row: BakeLine.Row) -> some View {
        let isFridge = row.step.minutes == 0
        return VStack(alignment: .leading, spacing: 12) {
            VStack(alignment: .leading, spacing: 4) {
                Text(row.isBehind ? "Back to \(row.step.name)?" : isFridge ? "Finish the folds?" : "Skip to \(row.step.name)?")
                    .font(.headline)
                Text(consequence(row)).font(.subheadline).foregroundStyle(Look.dim)
                    .fixedSize(horizontal: false, vertical: true)
            }
            HStack(spacing: 10) {
                StepButton(title: "CANCEL", strong: false) { asked = nil }
                StepButton(title: row.isBehind ? "GO BACK" : isFridge ? "YES" : "SKIP", strong: true) { start(row.step) }
                    .disabled(isBusy)
            }
        }
        .stepCard()
    }

    private func consequence(_ row: BakeLine.Row) -> String {
        for case .running(let timer) in line.rows.map(\.place) {
            return "This stops \(timer.title), with \(Kitchen.left(timer.endsAt.timeIntervalSince(now))) left."
        }
        if row.isBehind { return "The bake continues from there." }
        return line.rows[current..<row.id].map(\.step.name).formatted(.list(type: .and)) + " will be skipped."
    }

    private func isFold(_ row: BakeLine.Row) -> Bool { row.id == BakeLine.fold }

    private func start(_ step: Bake.Step) { once { await book.startStep(step) } }

    private func skip() { once { book.skipStep() } }

    /// Pressed twice with dough on the fingers, it is done once: the button
    /// for the next step comes up where the one for this step was.
    private func once(_ press: @escaping @MainActor () async -> Void) {
        guard !isBusy else { return }
        isBusy = true
        Task {
            await press()
            asked = nil
            try? await Task.sleep(for: .seconds(0.8))
            isBusy = false
        }
    }
}

extension BakeLine {
    /// Begun, and not in the fridge yet.
    var isBaking: Bool { isUnderWay && !isOver }
    var isOver: Bool { rows.contains { $0.place == .over } }
}

private extension BakeLine.Row {
    var isCurrent: Bool {
        switch place {
        case .running, .paused, .ready, .over: true
        default: false
        }
    }
    var isBehind: Bool { place == .done || place == .skipped }
}

private extension View {
    func stepCard() -> some View {
        padding(16)
            .frame(maxWidth: .infinity, alignment: .leading)
            .foregroundStyle(.white)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }
}
