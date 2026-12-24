import Combine
import GinaKit
import GinaViews
import SwiftUI

@main struct GinaApp: App {
    @StateObject private var book = TimerBook(folder: .applicationSupportDirectory, alarms: PhoneAlarms())
    @StateObject private var coffee = Coffee(link: GinaLink())
    @Environment(\.scenePhase) private var phase
    @State private var grace: Task<Void, Never>?
    private let second = Timer.publish(every: 1, on: .main, in: .common).autoconnect()

    var body: some Scene {
        WindowGroup {
            RootView(book: book, coffee: coffee)
                .onChange(of: phase, initial: true) { _, now in
                    switch now {
                    case .active: back()
                    case .background: away()
                    default: break
                    }
                }
                // A brew is watched, not touched: the screen stays on.
                .onChange(of: coffee.link, initial: true) { _, link in
                    UIApplication.shared.isIdleTimerDisabled = link == .connected
                }
                .onReceive(second) { _ in if phase != .background { coffee.tick() } }
        }
    }

    private func back() {
        grace?.cancel()
        grace = nil
        coffee.resume()
        book.wake()
    }

    /// A glance at another app keeps the Gina; a longer one lets go of her,
    /// before iOS puts this app to sleep with her still in its hand.
    private func away() {
        guard coffee.link != .idle else { return }
        var work = UIBackgroundTaskIdentifier.invalid
        let end = {
            coffee.pause()
            UIApplication.shared.endBackgroundTask(work)
            work = .invalid
        }
        work = UIApplication.shared.beginBackgroundTask { MainActor.assumeIsolated { if work != .invalid { end() } } }
        grace = Task {
            try? await Task.sleep(for: .seconds(15))
            guard work != .invalid else { return }
            if Task.isCancelled {
                UIApplication.shared.endBackgroundTask(work)
                work = .invalid
            } else {
                end()
            }
        }
    }
}
