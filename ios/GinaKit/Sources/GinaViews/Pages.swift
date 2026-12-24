import GinaKit
import SwiftUI

/// The running timers, a new one, and the recent ones. `now` comes from
/// outside, so a picture of it can be taken at any time.
public struct TimersPage: View {
    @ObservedObject var book: TimerBook
    let now: Date
    @State private var minutes = 25
    @State private var name = ""

    public init(book: TimerBook, now: Date) {
        self.book = book
        self.now = now
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            TroubleNote(book: book)
            ForEach(book.timers) { timer in running(timer) }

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
        }
        .padding()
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
                Text("\(timer.title) · \(Kitchen.length(minutes: timer.minutes))")
                    .foregroundStyle(Look.dim)
            }
            Spacer()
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

    public init(book: TimerBook, coffee: Coffee) {
        self.book = book
        self.coffee = coffee
    }

    public var body: some View {
        TabView {
            page { CoffeePage(coffee: coffee) }
                .tabItem { Label("Coffee", systemImage: "cup.and.saucer") }
            page { TimelineView(.periodic(from: .now, by: 1)) { TimersPage(book: book, now: $0.date) } }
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
