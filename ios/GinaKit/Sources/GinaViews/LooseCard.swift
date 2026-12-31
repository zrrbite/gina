import GinaKit
import SwiftUI

/// The timer of what rises beside the bake and is no part of it: the sourdough
/// starter, or a pizza dough. It can be started late: it counts from when the
/// starter was fed, or the rise began. Nothing, until it is asked for.
struct LooseCard: View {
    let kind: Loose
    @ObservedObject var book: TimerBook
    let now: Date
    let box: BoxReadings?
    /// The first thing on its page, with its age told above it.
    private let isLarge: Bool
    /// To be set, and started.
    @Binding private var isOpen: Bool
    @State private var agoMinutes = 0
    @State private var isBusy = false
    /// A stop for one that runs already: in how long, what, and how long after it.
    @State private var adds = false
    @State private var stopIn = 60
    @State private var stopDoes = ""
    @State private var stopThen = 120
    /// The stop whose words are typed; and the words.
    @State private var named: UUID?
    @State private var typed = ""
    private static let ownStop = UUID()

    init(_ kind: Loose, book: TimerBook, now: Date, box: BoxReadings? = nil, isOpen: Binding<Bool>,
         isLarge: Bool = false) {
        self.isLarge = isLarge
        self.kind = kind
        self.book = book
        self.now = now
        self.box = box
        _isOpen = isOpen
    }

    var body: some View {
        Group {
            if let timer = book.timer(of: kind) {
                // Else the texts shrink to save height, with room to spare.
                rising(timer).fixedSize(horizontal: false, vertical: true).card()
            } else if isOpen {
                setting.card()
            }
        }
        .alert("What happens at the stop", isPresented: naming) {
            TextField("Stir", text: $typed)
            Button("OK") { name() }
            Button("Cancel", role: .cancel) { named = nil }
        }
    }

    private var setting: some View {
        let from = now.addingTimeInterval(Double(-agoMinutes) * 60)
        let ringsAt = from.addingTimeInterval(Double(book.minutes(of: kind)) * 60)
        return VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text(StepWords.shown(kind.title)).font(.title3.weight(.bold))
                Spacer()
                Button("NOT NOW") { (isOpen, agoMinutes) = (false, 0) }
                    .buttonStyle(.plain).font(.subheadline.weight(.semibold)).foregroundStyle(Look.dim)
                    .frame(minHeight: 44)
            }
            // + is further back, as the value says.
            SetRow(name: kind == .starter ? "FED" : "BEGUN", value: agoMinutes == 0 ? "now" : "\(Kitchen.length(minutes: agoMinutes)) ago", fill: Look.raised) {
                agoMinutes = min(24 * 60, max(0, agoMinutes + $0 * 15))
            }
            SetRow(name: "GIVE IT", value: Kitchen.length(minutes: book.minutes(of: kind)), fill: Look.raised) { book.adjust(kind, $0) }
            let stops = book.stops(of: kind)
            ForEach(stops) { stop in
                actionRow(stop.action, pick: change(stop) { $0.action = $1 }, own: { (named, typed) = (stop.id, "") }) {
                    book.setStops(stops.filter { $0.id != stop.id }, of: kind)
                }
                SetRow(name: "THEN GIVE IT", value: Kitchen.length(minutes: stop.minutes), fill: Look.raised) { direction in
                    let longer = change(stop) { one, _ in one.minutes = Kitchen.adjust(minutes: one.minutes, by: direction) }
                    longer("")
                }
            }
            Button {
                book.setStops(stops + [Stop(action: kind.actions[0], minutes: stops.last?.minutes ?? 4 * 60)], of: kind)
            } label: {
                Text("+ ADD A STOP").font(.subheadline.weight(.bold)).foregroundStyle(Look.coffee)
                    .frame(maxWidth: .infinity, minHeight: 44)
                    .overlay(RoundedRectangle(cornerRadius: 12).strokeBorder(Look.ring, style: StrokeStyle(lineWidth: 2, dash: [6, 5])))
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityHint("Something to do on the way, like feeding it, and a wait after it")
            Text(words(ringsAt: ringsAt, stops: stops))
                .font(.subheadline).foregroundStyle(Look.dim)
            StepButton(title: "START", strong: true) { start() }
                .disabled(isBusy || ringsAt <= now)
                .opacity(ringsAt > now ? 1 : 0.4)
        }
    }

    /// What happens at a stop: one of a few, or one's own words; and, set before
    /// the start, the way to take it out.
    private func actionRow(_ action: String, pick: @escaping (String) -> Void, own: @escaping () -> Void,
                           remove: (() -> Void)? = nil) -> some View {
        HStack(spacing: 10) {
            Menu {
                ForEach(kind.actions, id: \.self) { one in Button(one) { pick(one) } }
                Button("Own words…") { own() }
            } label: {
                HStack {
                    Image(systemName: "arrow.triangle.turn.up.right.circle.fill").foregroundStyle(Look.coffee)
                    Text(action).font(.headline).foregroundStyle(.white).lineLimit(1).minimumScaleFactor(0.7)
                    Spacer()
                    Image(systemName: "chevron.up.chevron.down").font(.footnote).foregroundStyle(Look.dim)
                }
                .padding(.horizontal, 12)
                .frame(maxWidth: .infinity, minHeight: 48)
                .background(Look.raised, in: RoundedRectangle(cornerRadius: 12))
            }
            .accessibilityLabel("At the stop: \(action.lowercased())")
            if let remove {
                Button(action: remove) {
                    Image(systemName: "xmark").font(.headline).foregroundStyle(Look.dim).frame(width: 48, height: 48)
                }
                .buttonStyle(.plain)
                .accessibilityLabel("Take the stop out")
            }
        }
    }

    /// Changes one of the stops it is set with.
    private func change(_ stop: Stop, _ how: @escaping (inout Stop, String) -> Void) -> (String) -> Void {
        { words in
            book.setStops(book.stops(of: kind).map {
                guard $0.id == stop.id else { return $0 }
                var one = $0
                how(&one, words)
                return one
            }, of: kind)
        }
    }

    private func words(ringsAt: Date, stops: [Stop]) -> String {
        guard ringsAt > now else { return "That was over at \(clock(ringsAt)). Give it longer." }
        guard let first = stops.first else { return "Rings at \(clock(ringsAt))." }
        let ready = ringsAt.addingTimeInterval(Double(stops.map(\.minutes).reduce(0, +)) * 60)
        return "\(StepWords.sentence(first.action)) at \(clock(ringsAt)). Ready about \(clock(ready))."
    }

    /// Own words for a stop, of the ones set or of the one being added.
    private var naming: Binding<Bool> {
        Binding { named != nil } set: { if !$0 { named = nil } }
    }

    private func name() {
        if named == Self.ownStop {
            stopDoes = Kitchen.title(typed)
        } else if let stop = book.stops(of: kind).first(where: { $0.id == named }) {
            let rename = change(stop) { $0.action = $1 }
            rename(typed)
        }
        named = nil
    }

    private func rising(_ timer: KitchenTimer) -> some View {
        let left = timer.endsAt.timeIntervalSince(now)
        let isDone = timer.isDone(at: now)
        let route = book.route(of: kind, at: now)
        let due = route?.due
        // At a stop it goes on: the round button would end all of it, and is no tick.
        let isOver = isDone && due == nil
        let age = Kitchen.length(minutes: max(0, Int(now.timeIntervalSince(timer.startedAt) / 60)))
        return VStack(alignment: .leading, spacing: 12) {
            HStack {
                VStack(alignment: .leading, spacing: 0) {
                    Text(due.map { "\(StepWords.shown(kind.title)) · \($0.action) NOW" } ?? StepWords.wait(timer.words))
                        .font(isLarge ? .title3.weight(.bold) : .headline)
                        .lineLimit(1).minimumScaleFactor(0.6)
                    if !isLarge { number(due != nil ? "NOW" : isDone ? "DONE" : Kitchen.left(left), size: 40, isDone: isDone) }
                }
                Spacer()
                Button { book.remove(timer) } label: {
                    Image(systemName: isOver ? "checkmark" : "xmark")
                        .font(.title2.weight(.bold))
                        .frame(width: 52, height: 52)
                        .foregroundStyle(isOver ? .black : Look.dim)
                        .background(isOver ? Look.coffee : Look.paper, in: Circle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel("\(isOver ? "Put away" : "Stop") the \(kind == .starter ? "levain" : "pizza")'s timer")
            }
            if isLarge {
                number(due != nil ? "NOW" : isDone ? "DONE" : Kitchen.left(left), size: 96, isDone: isDone)
                    .frame(maxWidth: .infinity, minHeight: 96, maxHeight: 96, alignment: .leading)
            }
            if !isDone { StepBar(gone: 1 - left / (Double(timer.minutes) * 60)) }
            if let route, let due {
                HStack(spacing: 10) {
                    if route.canSkip {
                        StepButton(title: "SKIP", strong: false) { arrive(skip: true) }.frame(maxWidth: 96)
                    }
                    StepButton(title: "\(Self.did(due.action)), START THE WAIT", strong: true) { arrive(skip: false) }
                }
                .disabled(isBusy)
                .accessibilityHint("\(StepWords.sentence(due.action)), then \(Kitchen.length(minutes: due.minutes)) more")
            }
            if let route {
                RouteRows(route: route, now: now)
                if !isDone, !adds, let next = timer.then {
                    // Done before its time: the leg after it starts at once.
                    StepButton(title: "\(next) NOW", strong: false) { arrive(skip: false) }.disabled(isBusy)
                }
            } else {
                HStack(alignment: .firstTextBaseline) {
                    Text("\(kind == .starter ? "fed" : "from") \(clock(timer.startedAt))\(isLarge ? "" : ", \(age) ago")")
                    Spacer()
                    Text("\(isDone ? "rang" : "rings") at \(clock(timer.endsAt))")
                }
                .font(.subheadline).foregroundStyle(Look.dim)
                .lineLimit(1)
                .minimumScaleFactor(0.7)
            }
            if !isDone {
                if adds {
                    adding(timer)
                } else {
                    HStack(spacing: 10) {
                        RetimeRow(book: book, timer: timer, now: now)
                        Button { open(timer) } label: {
                            Text("+ STOP").font(.subheadline.weight(.semibold)).foregroundStyle(Look.coffee)
                                .frame(maxWidth: 96, minHeight: 40)
                                .background(Look.raised, in: RoundedRectangle(cornerRadius: 12))
                        }
                        .buttonStyle(.plain)
                        .accessibilityLabel("Add a stop on the way")
                    }
                }
            }
            if let pace = box.flatMap({ BoxPace($0, timer: timer, meant: book.meant(kind), now: now) }) {
                PaceOffer(pace: pace, timer: timer, isBusy: isBusy) { extend(timer, by: $0) }
                    .id(timer.id)
            }
        }
    }

    /// A stop for the one that runs: its leg ends there.
    private func adding(_ timer: KitchenTimer) -> some View {
        let stopAt = now.addingTimeInterval(Double(stopIn) * 60)
        return VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text("ADD A STOP").font(.subheadline.weight(.bold))
                Spacer()
                Button("CANCEL") { adds = false }
                    .buttonStyle(.plain).font(.subheadline.weight(.semibold)).foregroundStyle(Look.dim)
                    .frame(minHeight: 44)
            }
            SetRow(name: "STOP IN", value: Kitchen.length(minutes: stopIn), fill: Look.raised) {
                stopIn = max(1, Kitchen.adjust(minutes: stopIn, by: $0))
            }
            actionRow(stopDoes.isEmpty ? kind.actions[0] : stopDoes, pick: { stopDoes = $0 },
                      own: { (named, typed) = (Self.ownStop, "") })
            SetRow(name: "THEN GIVE IT", value: Kitchen.length(minutes: stopThen), fill: Look.raised) {
                stopThen = max(1, Kitchen.adjust(minutes: stopThen, by: $0))
            }
            Text("At \(clock(stopAt)), then until \(clock(stopAt.addingTimeInterval(Double(stopThen) * 60))).")
                .font(.subheadline).foregroundStyle(Look.dim)
            StepButton(title: "ADD THE STOP", strong: true) {
                guard !isBusy else { return }
                isBusy = true
                let (after, does, then) = (stopIn, stopDoes, stopThen)
                Task {
                    await book.addStop(to: kind, in: after, action: does, then: then)
                    (adds, isBusy) = (false, false)
                }
            }
            .disabled(isBusy)
        }
        .padding(.top, 4)
    }

    /// Half of what is left as it was offered, and the rest after it.
    private func open(_ timer: KitchenTimer) {
        let left = max(2, Int(timer.endsAt.timeIntervalSinceNow / 60))
        stopIn = max(1, left / 2 / 5 * 5)
        stopThen = max(1, left - stopIn)
        stopDoes = ""
        adds = true
    }

    /// What was just done, on the button that says so.
    private static func did(_ action: String) -> String {
        switch action {
        case "FEED": "FED"
        case "STIR": "STIRRED"
        default: "DONE"
        }
    }

    private func arrive(skip: Bool) {
        guard !isBusy else { return }
        isBusy = true
        Task {
            await book.arrive(kind, skip: skip)
            isBusy = false
        }
    }

    private func number(_ text: String, size: CGFloat, isDone: Bool) -> some View {
        Text(text)
            .font(.system(size: size, weight: .bold, design: .rounded).monospacedDigit())
            .foregroundStyle(isDone ? Look.done : .white)
            .minimumScaleFactor(0.5)
            .lineLimit(1)
    }

    private func extend(_ timer: KitchenTimer, by minutes: Int) {
        guard !isBusy else { return }
        isBusy = true
        Task {
            await book.extend(timer, by: minutes)
            isBusy = false
        }
    }

    private func clock(_ date: Date) -> String { date.formatted(date: .omitted, time: .shortened) }

    private func start() {
        guard !isBusy else { return }
        isBusy = true
        let from = Date.now.addingTimeInterval(Double(-agoMinutes) * 60)
        Task {
            await book.start(kind, from: from)
            if book.timer(of: kind) != nil { (isOpen, agoMinutes) = (false, 0) }
            isBusy = false
        }
    }
}

private extension View {
    func card() -> some View {
        padding(16)
            .frame(maxWidth: .infinity, alignment: .leading)
            .foregroundStyle(.white)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }
}

/// The way of a loose timer with stops: what is behind, the stop it runs
/// toward, the ones after it and when all of it is over.
struct RouteRows: View {
    let route: Route
    let now: Date

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            ForEach(route.rows) { row in
                HStack(spacing: 10) {
                    mark(row.place)
                    Text(name(row)).font(.subheadline.weight(row.place == .next ? .bold : .regular))
                        .foregroundStyle(isLate(row) ? Look.done : row.place == .ahead ? Look.dim : .white)
                    Spacer()
                    Text(time(row)).font(.subheadline.monospacedDigit())
                        .foregroundStyle(isLate(row) ? Look.done : Look.dim)
                }
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                .accessibilityElement(children: .combine)
            }
        }
    }

    private func isLate(_ row: Route.Row) -> Bool { row.place == .next && route.due != nil }

    private func name(_ row: Route.Row) -> String {
        let words = StepWords.sentence(row.place == .done && row.action == "FEED" ? "FED" : row.action)
        guard row.place == .skipped else { return row.minutes.map { "\(words), then \(Kitchen.length(minutes: $0))" } ?? words }
        return "\(words), skipped"
    }

    private func time(_ row: Route.Row) -> String {
        let clock = row.at.formatted(date: .omitted, time: .shortened)
        if isLate(row) { return "now" }
        return row.place == .end || row.place == .ahead ? "about \(clock)" : clock
    }

    private func mark(_ place: Route.Place) -> some View {
        let symbol = switch place {
        case .done: "checkmark.circle.fill"
        case .skipped: "minus.circle"
        case .next: "circle.inset.filled"
        case .ahead: "circle"
        case .end: "flag.checkered"
        }
        return Image(systemName: symbol)
            .foregroundStyle(place == .ahead ? Look.ring : Look.coffee)
            .frame(width: 22)
    }
}

/// A timer that runs is given longer, or less: by as much as - and + changed
/// it when it was set. Its alarm, and all that shows it, moves with it.
struct RetimeRow: View {
    @ObservedObject var book: TimerBook
    let timer: KitchenTimer
    let now: Date
    var fill = Look.raised
    @State private var isBusy = false

    var body: some View {
        HStack(spacing: 10) {
            press(-1)
            press(1)
        }
    }

    private func press(_ direction: Int) -> some View {
        let by = TimerBook.step(timer, direction)
        let can = book.canExtend(timer, by: by, now: now)
        let length = Kitchen.length(minutes: abs(by))
        return Button {
            guard !isBusy else { return }
            isBusy = true
            Task {
                await book.change(timer, by: by)
                isBusy = false
            }
        } label: {
            Text("\(direction < 0 ? "−" : "+") \(length)")
                .font(.subheadline.weight(.semibold))
                .foregroundStyle(Look.coffee)
                .lineLimit(1)
                .minimumScaleFactor(0.7)
                .frame(maxWidth: .infinity, minHeight: 40)
                .background(fill, in: RoundedRectangle(cornerRadius: 12))
        }
        .buttonStyle(.plain)
        .disabled(isBusy || !can)
        .opacity(can ? 1 : 0.4)
        .accessibilityLabel("\(StepWords.shown(timer.title)): \(direction < 0 ? "shorter" : "longer") by \(length)")
    }
}
