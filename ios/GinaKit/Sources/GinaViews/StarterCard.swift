import GinaKit
import SwiftUI

/// The sourdough starter's own timer, beside the bake and no part of it. It
/// can be started late: it counts from when the starter was fed.
struct StarterCard: View {
    @ObservedObject var book: TimerBook
    let now: Date
    let box: BoxReadings?
    @State private var isOpen: Bool
    @State private var agoMinutes = 0
    @State private var isBusy = false

    init(book: TimerBook, now: Date, box: BoxReadings? = nil, isOpen: Bool = false) {
        self.book = book
        self.now = now
        self.box = box
        _isOpen = State(initialValue: isOpen)
    }

    var body: some View {
        if let timer = book.starter {
            fermenting(timer).card()
        } else if isOpen {
            setting.card()
        } else {
            WideButton(title: "STARTER", detail: "time it") { isOpen = true }
        }
    }

    private var setting: some View {
        let fedAt = now.addingTimeInterval(Double(-agoMinutes) * 60)
        let ringsAt = fedAt.addingTimeInterval(Double(book.starterMinutes) * 60)
        return VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("STARTER").font(.title3.weight(.bold))
                Spacer()
                Button("NOT NOW") { (isOpen, agoMinutes) = (false, 0) }
                    .buttonStyle(.plain).font(.subheadline.weight(.semibold)).foregroundStyle(Look.dim)
                    .frame(minHeight: 44)
            }
            // + is further back, as the value says.
            SetRow(name: "FED", value: agoMinutes == 0 ? "now" : "\(Kitchen.length(minutes: agoMinutes)) ago", fill: Look.raised) {
                agoMinutes = min(24 * 60, max(0, agoMinutes + $0 * 15))
            }
            SetRow(name: "GIVE IT", value: Kitchen.length(minutes: book.starterMinutes), fill: Look.raised) { book.adjustStarter($0) }
            Text(ringsAt > now ? "Rings at \(clock(ringsAt))." : "That was over at \(clock(ringsAt)). Give it longer.")
                .font(.subheadline).foregroundStyle(Look.dim)
            StepButton(title: "START", strong: true) { start() }
                .disabled(isBusy || ringsAt <= now)
                .opacity(ringsAt > now ? 1 : 0.4)
        }
    }

    private func fermenting(_ timer: KitchenTimer) -> some View {
        let left = timer.endsAt.timeIntervalSince(now)
        let isDone = timer.isDone(at: now)
        let age = Kitchen.length(minutes: max(0, Int(now.timeIntervalSince(timer.startedAt) / 60)))
        return VStack(alignment: .leading, spacing: 12) {
            HStack {
                VStack(alignment: .leading, spacing: 0) {
                    Text("STARTER").font(.headline)
                    Text(isDone ? "DONE" : Kitchen.left(left))
                        .font(.system(size: 40, weight: .bold, design: .rounded).monospacedDigit())
                        .foregroundStyle(isDone ? Look.done : .white)
                        .minimumScaleFactor(0.6)
                        .lineLimit(1)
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
                .accessibilityLabel(isDone ? "Put the starter's timer away" : "Stop the starter's timer")
            }
            if !isDone { StepBar(gone: 1 - left / (Double(timer.minutes) * 60)) }
            HStack(alignment: .firstTextBaseline) {
                Text("fed at \(clock(timer.startedAt)), \(age) ago")
                Spacer()
                Text("\(isDone ? "rang" : "rings") at \(clock(timer.endsAt))")
            }
            .font(.subheadline).foregroundStyle(Look.dim)
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            if let cool = box.flatMap({ CoolBox($0, timer: timer, meant: book.starterMinutes, now: now) }) {
                CoolBoxButton(cool: cool) { extend(timer, by: cool.moreMinutes) }
                    .disabled(isBusy)
            }
        }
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
        let fedAt = Date.now.addingTimeInterval(Double(-agoMinutes) * 60)
        Task {
            await book.startStarter(fedAt: fedAt)
            if book.starter != nil { (isOpen, agoMinutes) = (false, 0) }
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
