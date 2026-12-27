import GinaKit
import SwiftUI

/// The timer of what rises beside the bake and is no part of it: the sourdough
/// starter, or a pizza dough. It can be started late: it counts from when the
/// starter was fed, or the rise began.
struct LooseCard: View {
    let kind: Loose
    @ObservedObject var book: TimerBook
    let now: Date
    let box: BoxReadings?
    /// The first thing on its page, with its age told above it.
    private let isLarge: Bool
    @State private var isOpen: Bool
    @State private var agoMinutes = 0
    @State private var isBusy = false

    init(_ kind: Loose, book: TimerBook, now: Date, box: BoxReadings? = nil, isOpen: Bool = false,
         isLarge: Bool = false) {
        self.isLarge = isLarge
        self.kind = kind
        self.book = book
        self.now = now
        self.box = box
        _isOpen = State(initialValue: isOpen)
    }

    var body: some View {
        if let timer = book.timer(of: kind) {
            // Else the texts shrink to save height, with room to spare.
            rising(timer).fixedSize(horizontal: false, vertical: true).card()
        } else if isOpen {
            setting.card()
        } else {
            WideButton(title: kind.title, detail: "time it") { isOpen = true }
        }
    }

    private var setting: some View {
        let from = now.addingTimeInterval(Double(-agoMinutes) * 60)
        let ringsAt = from.addingTimeInterval(Double(book.minutes(of: kind)) * 60)
        return VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text(kind.title).font(.title3.weight(.bold))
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
            Text(ringsAt > now ? "Rings at \(clock(ringsAt))." : "That was over at \(clock(ringsAt)). Give it longer.")
                .font(.subheadline).foregroundStyle(Look.dim)
            StepButton(title: "START", strong: true) { start() }
                .disabled(isBusy || ringsAt <= now)
                .opacity(ringsAt > now ? 1 : 0.4)
        }
    }

    private func rising(_ timer: KitchenTimer) -> some View {
        let left = timer.endsAt.timeIntervalSince(now)
        let isDone = timer.isDone(at: now)
        let age = Kitchen.length(minutes: max(0, Int(now.timeIntervalSince(timer.startedAt) / 60)))
        return VStack(alignment: .leading, spacing: 12) {
            HStack {
                VStack(alignment: .leading, spacing: 0) {
                    Text(kind.title).font(isLarge ? .title3.weight(.bold) : .headline)
                    if !isLarge { number(isDone ? "DONE" : Kitchen.left(left), size: 40, isDone: isDone) }
                }
                Spacer()
                Button { book.remove(timer) } label: {
                    Image(systemName: isDone ? "checkmark" : "xmark")
                        .font(.title2.weight(.bold))
                        .frame(width: 52, height: 52)
                        .foregroundStyle(isDone ? .black : Look.dim)
                        .background(isDone ? Look.coffee : Look.paper, in: Circle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel("\(isDone ? "Put away" : "Stop") the \(kind == .starter ? "starter" : "pizza")'s timer")
            }
            if isLarge {
                number(isDone ? "DONE" : Kitchen.left(left), size: 96, isDone: isDone)
                    .frame(maxWidth: .infinity, minHeight: 96, maxHeight: 96, alignment: .leading)
            }
            if !isDone { StepBar(gone: 1 - left / (Double(timer.minutes) * 60)) }
            HStack(alignment: .firstTextBaseline) {
                Text("\(kind == .starter ? "fed" : "from") \(clock(timer.startedAt))\(isLarge ? "" : ", \(age) ago")")
                Spacer()
                Text("\(isDone ? "rang" : "rings") at \(clock(timer.endsAt))")
            }
            .font(.subheadline).foregroundStyle(Look.dim)
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            if let pace = box.flatMap({ BoxPace($0, timer: timer, meant: book.minutes(of: kind), now: now) }) {
                PaceOffer(pace: pace, timer: timer, isBusy: isBusy) { extend(timer, by: $0) }
                    .id(timer.id)
            }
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
