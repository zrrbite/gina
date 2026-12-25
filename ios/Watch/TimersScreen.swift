import SwiftUI
import Wrist

private let coffee = Color(red: 0.86, green: 0.62, blue: 0.35)
private let done = Color(red: 0.95, green: 0.36, blue: 0.30)

struct TimersScreen: View {
    @ObservedObject var phone: Phone
    @Environment(\.scenePhase) private var phase
    @State private var isChoosing = false
    @State private var showsBrew = false
    /// A brew comes up by itself once, not again after you have left it.
    @State private var hasShownBrew = false

    var body: some View {
        NavigationStack {
            List {
                if let trouble = phone.trouble {
                    Text(trouble).font(.footnote).onTapGesture { phone.trouble = nil }
                }
                // Looked at again each second, for the one that ends.
                if !phone.state.timers.isEmpty {
                    TimelineView(.periodic(from: .now, by: 1)) { time in
                        VStack(spacing: 6) {
                            ForEach(phone.state.timers) { running($0, now: time.date) }
                        }
                    }
                    .listRowBackground(Color.clear)
                    .listRowInsets(EdgeInsets())
                }

                Button { showsBrew = true } label: {
                    Label("Coffee", systemImage: "cup.and.saucer.fill").foregroundStyle(coffee)
                }
                Button { isChoosing = true } label: {
                    Label("New timer", systemImage: "plus").foregroundStyle(coffee)
                }
                ForEach(phone.state.recents) { recent in
                    Button { start(recent.title, recent.minutes) } label: {
                        VStack(alignment: .leading) {
                            Text(recent.title).font(.headline)
                            Text(WristTime.length(recent.minutes)).font(.footnote).foregroundStyle(.secondary)
                        }
                    }
                }
            }
            .navigationTitle("Gina")
            .disabled(phone.isAsking)
            .navigationDestination(isPresented: $showsBrew) { BrewScreen(phone: phone) }
            .navigationDestination(isPresented: $isChoosing) {
                NewTimer(isAsking: phone.isAsking) { minutes in
                    isChoosing = false
                    start("", minutes)
                }
            }
        }
        .onChange(of: phase) { _, now in
            if now == .active { Task { await wake() } }
        }
    }

    private func wake() async {
        await phone.ask(.look)
        guard !showsBrew else { return }
        await phone.lookAtBrew()
        let isOn = phone.brew?.isOn == true
        if isOn, !hasShownBrew, !isChoosing { showsBrew = true }
        hasShownBrew = isOn
    }

    private func start(_ title: String, _ minutes: Int) {
        Task { await phone.ask(.start(title: title, minutes: minutes)) }
    }

    private func running(_ timer: WristTimer, now: Date) -> some View {
        let isDone = timer.isDone(at: now)
        return HStack {
            VStack(alignment: .leading, spacing: 0) {
                Group {
                    if isDone {
                        Text("DONE").foregroundStyle(done)
                    } else {
                        Text(timerInterval: timer.startedAt...timer.endsAt, countsDown: true)
                    }
                }
                .font(.system(size: 30, weight: .bold, design: .rounded).monospacedDigit())
                .lineLimit(1)
                .minimumScaleFactor(0.6)
                Text(timer.title).font(.footnote).foregroundStyle(.secondary).lineLimit(1)
            }
            Spacer(minLength: 4)
            Button { Task { await phone.ask(.remove(timer.id)) } } label: {
                Image(systemName: isDone ? "checkmark" : "xmark")
                    .font(.body.weight(.bold))
                    .frame(width: 40, height: 40)
                    .foregroundStyle(isDone ? .black : .white)
                    .background(isDone ? coffee : Color.white.opacity(0.18), in: Circle())
            }
            .buttonStyle(.plain)
            .accessibilityLabel(isDone ? "Put \(timer.title) away" : "Stop \(timer.title)")
        }
        .padding(10)
        .background(Color.white.opacity(0.1), in: RoundedRectangle(cornerRadius: 14))
    }
}

/// The crown picks the time.
struct NewTimer: View {
    let isAsking: Bool
    let start: (Int) -> Void
    @AppStorage("minutes") private var minutes = 25

    var body: some View {
        VStack {
            Picker("Length", selection: $minutes) {
                ForEach(WristTime.choices, id: \.self) { Text(WristTime.length($0)).tag($0) }
            }
            .pickerStyle(.wheel)
            .labelsHidden()
            Button("START") { start(minutes) }
                .buttonStyle(.borderedProminent)
                .tint(coffee)
                .foregroundStyle(.black)
                .disabled(isAsking)
        }
        .navigationTitle("New timer")
    }
}
