import SwiftUI
import Wrist
import WristViews

/// The home page, and the way to the others. The pages are the package's;
/// what the watch alone has, the crown, the wrist and the phone, is here.
struct HomeScreen: View {
    @ObservedObject var phone: Phone
    @Environment(\.scenePhase) private var phase
    @State private var path: [HomePage.Tap] = []
    /// A brew comes up by itself once, not again after you have left it.
    @State private var hasShownBrew = false

    var body: some View {
        NavigationStack(path: $path) {
            ScrollView {
                TimelineView(.periodic(from: .now, by: 1)) { time in
                    HomePage(state: phone.state, brew: phone.brew, trouble: phone.trouble, now: time.date,
                             open: { path.append($0) }, ask: { ask($0) }, closeTrouble: { phone.trouble = nil })
                }
            }
            .disabled(phone.isAsking)
            .navigationTitle("Gina")
            .navigationDestination(for: HomePage.Tap.self) { page($0) }
        }
        .onChange(of: phase) { _, now in
            if now == .active { Task { await wake() } }
        }
        .task(id: phase == .background) {
            if phase != .background { await phone.feelTimers() }
        }
        // The card with the brew, while the home page is looked at.
        .task(id: phase == .active && path.isEmpty) {
            if phase == .active, path.isEmpty { await phone.followBrew(staysInFront: false) }
        }
    }

    @ViewBuilder private func page(_ tap: HomePage.Tap) -> some View {
        switch tap {
        case .brew: BrewScreen(phone: phone)
        case .newTimer: NewTimerScreen(phone: phone) { path = [] }
        case .bake: BakeScreen(phone: phone)
        case .timer(let id):
            counting { now in
                if let timer = phone.state.timers.first(where: { $0.id == id }) {
                    TimerPage(timer: timer, now: now) { ask($0) }
                }
            }
            .onChange(of: phone.state.timers.contains { $0.id == id }) { _, isThere in if !isThere { path = [] } }
        case .kitchen(let timer):
            counting { now in
                // Muted or not is the only thing about it that changes.
                TimerPage(kitchen: phone.state.kitchen.first { $0.id == timer.id } ?? timer, now: now) { ask($0) }
            }
            .onChange(of: phone.state.kitchen.contains { $0.id == timer.id }) { _, isThere in
                if !isThere { path = [] }
            }
        }
    }

    private func counting(@ViewBuilder _ page: @escaping (Date) -> some View) -> some View {
        TimelineView(.periodic(from: .now, by: 1)) { page($0.date) }.disabled(phone.isAsking)
    }

    private func ask(_ ask: WristAsk) {
        Task {
            // What went wrong is told on the home page.
            if await !phone.ask(ask) { path = [] }
        }
    }

    private func wake() async {
        await phone.ask(.look)
        await phone.lookAtBrew()
        let isOn = phone.brew?.isOn == true
        if isOn, !hasShownBrew, path.isEmpty { path = [.brew] }
        hasShownBrew = isOn
    }
}

private struct NewTimerScreen: View {
    @ObservedObject var phone: Phone
    let leave: () -> Void
    @AppStorage("minutes") private var minutes = 25
    @State private var name = ""

    var body: some View {
        NewTimerPage(minutes: $minutes, name: $name) {
            Task {
                await phone.ask(.start(title: name, minutes: minutes))
                leave()
            }
        }
        .disabled(phone.isAsking)
    }
}

private struct BakeScreen: View {
    @ObservedObject var phone: Phone
    @State private var isEnding: WristBake.Step?

    var body: some View {
        ScrollView {
            TimelineView(.periodic(from: .now, by: 1)) { time in
                BakePage(state: phone.state, now: time.date, trouble: phone.trouble, start: { step in
                    if step.minutes > 0 { start(step) } else { isEnding = step }
                }, closeTrouble: { phone.trouble = nil })
            }
        }
        .disabled(phone.isAsking)
        .navigationTitle("Bread")
        .confirmationDialog("End this bake?", isPresented: .init(get: { isEnding != nil }, set: { if !$0 { isEnding = nil } }),
                            titleVisibility: .visible, presenting: isEnding) { step in
            Button("\(step.name.capitalized), end bake") { start(step) }
            Button("Cancel", role: .cancel) {}
        }
    }

    private func start(_ step: WristBake.Step) {
        Task { await phone.ask(.step(step.id)) }
    }
}

/// The brew, and a turn of the crown below it the recipe and the rest.
private struct BrewScreen: View {
    @ObservedObject var phone: Phone

    var body: some View {
        Group {
            if let brew = phone.brew {
                TabView {
                    TimelineView(.periodic(from: .now, by: 0.5)) { BrewPage(brew: brew, now: $0.date) }
                    ScrollView { BrewDetails(brew: brew) }
                }
                .tabViewStyle(.verticalPage)
            } else {
                NoBrewPage(note: phone.brewNote)
            }
        }
        .navigationTitle("Coffee")
        .task { await phone.followBrew(staysInFront: true) }
    }
}
