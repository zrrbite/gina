import GinaKit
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
    private func muteButton(_ timer: DisplayTimer) -> some View {
        Button {
            display.mute(timer, !timer.muted)
            Task { await display.deliver() }
        } label: {
            Image(systemName: timer.muted ? "speaker.slash.fill" : "speaker.wave.2.fill")
                .font(.title3)
                .frame(width: 48, height: 48)
                .foregroundStyle(timer.muted ? Look.dim : Look.coffee)
        }
        .buttonStyle(.plain)
        .accessibilityLabel(timer.muted ? "Unmute \(timer.step) in the kitchen" : "Mute \(timer.step) in the kitchen")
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
                muteButton(timer)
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
            if !isDone, let copy = display.copy(of: timer) {
                muteButton(copy)
            } else if !isDone, display.canShare(timer) {
                Button {
                    display.share(timer)
                    Task { await display.deliver() }
                } label: {
                    Image(systemName: "hifispeaker")
                        .font(.title3).frame(width: 48, height: 48).foregroundStyle(Look.dim)
                }
                .buttonStyle(.plain)
                .accessibilityLabel("Ring \(timer.title) in the kitchen too")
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

public struct SourdoughPage: View {
    @ObservedObject var book: TimerBook

    public init(book: TimerBook) { self.book = book }

    public var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            TroubleNote(book: book)
            Recipe(parts: book.bake.parts)
            SetRow(name: "FLOUR", value: "\(book.bake.flourG) g") { book.bake.adjustFlour($0) }
            SetRow(name: "WATER", value: "\(book.bake.waterPct) %") { book.bake.adjustWater($0) }
            Text(book.bake.folds == 0 ? "STEPS" : "STEPS · FOLDS SO FAR: \(book.bake.folds)")
                .font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
            ForEach(Bake.steps) { step in
                WideButton(title: step.name,
                           detail: step.minutes > 0 ? Kitchen.length(minutes: step.minutes) : "ends the bake") {
                    Task { await book.startStep(step) }
                }
            }
        }
        .padding()
    }
}

public struct PizzaPage: View {
    @ObservedObject var book: TimerBook

    public init(book: TimerBook) { self.book = book }

    public var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            TroubleNote(book: book)
            Recipe(parts: book.pizza.parts)
            ForEach(book.pizza.lines) { line in
                SetRow(name: line.name, value: line.value) { book.pizza.adjust(line, $0) }
            }
        }
        .padding()
    }
}

/// The whole app: a tab for each page.
public struct RootView: View {
    @ObservedObject var book: TimerBook
    let coffee: Coffee
    let display: KitchenDisplay

    public init(book: TimerBook, coffee: Coffee, display: KitchenDisplay) {
        self.book = book
        self.coffee = coffee
        self.display = display
    }

    public var body: some View {
        TabView {
            page { CoffeePage(coffee: coffee) }
                .tabItem { Label("Coffee", systemImage: "cup.and.saucer") }
            page { TimelineView(.periodic(from: .now, by: 1)) { TimersPage(book: book, display: display, now: $0.date) } }
                .tabItem { Label("Timers", systemImage: "timer") }
            page { SourdoughPage(book: book) }
                .tabItem { Label("Sourdough", systemImage: "birthday.cake") }
            page { PizzaPage(book: book) }
                .tabItem { Label("Pizza", systemImage: "circle.grid.2x2") }
        }
        .tint(Look.coffee)
        .preferredColorScheme(.dark)
    }

    private func page(@ViewBuilder _ content: () -> some View) -> some View {
        ScrollView { content() }
            .scrollDismissesKeyboard(.interactively)
            .background(Look.paper)
    }
}
