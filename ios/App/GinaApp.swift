import AppIntents
import Combine
import GinaKit
import GinaViews
import ProofingKit
import SwiftUI
import WidgetKit

@main struct GinaApp: App {
    @StateObject private var book: TimerBook
    @StateObject private var coffee: Coffee
    @StateObject private var log: BrewLog
    @StateObject private var bakes: BakeLog
    @StateObject private var display: KitchenDisplay
    @StateObject private var feel: PourFeel
    @StateObject private var proofing = ProofingBox(link: NetworkProofing())
    private let plans: PlanBook
    private let backup: BakeBackup
    private let doughPost: DoughPost
    private let wrist: WristLink
    private let alarms: PhoneAlarms
    /// Once each time the app is started: an install starts it anew.
    @State private var hasLookedForCards = false
    @Environment(\.scenePhase) private var phase
    @State private var grace: Task<Void, Never>?
    private let second = Timer.publish(every: 1, on: .main, in: .common).autoconnect()
    private let fiveSeconds = Timer.publish(every: 5, on: .main, in: .common).autoconnect()

    /// All of it is ready before any screen: the watch and Siri can start
    /// the app in the background, with none.
    init() {
        let alarms = PhoneAlarms()
        self.alarms = alarms
        let book = TimerBook(folder: .applicationSupportDirectory, alarms: alarms)
        let kitchen = NetworkDisplay()
        let display = KitchenDisplay(link: kitchen)
        book.onStart = {
            display.started($0)
            Self.deliver(display)
        }
        book.onRemove = {
            display.removed($0)
            Self.deliver(display)
        }
        let plans = PlanBook(folder: .applicationSupportDirectory, reminders: PhoneReminders())
        // Once what is under way in the book is done.
        book.onChange = { [weak book] in
            guard let book else { return }
            Self.post(book)
            Task { plans.follow(book) }
        }
        self.plans = plans
        let coffee = Coffee(link: GinaLink())
        let log = BrewLog(folder: .applicationSupportDirectory)
        coffee.onFinish = { log.add($0) }
        display.onBrews = { log.kitchen($0) }
        let bakes = BakeLog(folder: .applicationSupportDirectory)
        book.onBaked = { bakes.add($0) }
        backup = BakeBackup(log: bakes, shelf: kitchen)
        doughPost = DoughPost(board: kitchen)
        _bakes = StateObject(wrappedValue: bakes)
        _coffee = StateObject(wrappedValue: coffee)
        _log = StateObject(wrappedValue: log)
        _book = StateObject(wrappedValue: book)
        _display = StateObject(wrappedValue: display)
        let haptics = Haptics()
        _feel = StateObject(wrappedValue: PourFeel(coffee: coffee, display: display) { haptics.play($0, nearness: $1) })
        let desk = WristDesk(book: book, coffee: coffee, display: display)
        wrist = WristLink(desk: desk, book: book, display: display)
        AppDependencyManager.shared.add(dependency: desk)
    }

    var body: some Scene {
        WindowGroup {
            RootView(book: book, coffee: coffee, log: log, bakes: bakes, display: display, feel: feel,
                     proofing: proofing, plans: plans, backup: backup)
                .onChange(of: phase, initial: true) { _, now in
                    switch now {
                    case .active: back()
                    case .background: away()
                    default: break
                    }
                }
                // A brew is watched, not touched: the screen stays on.
                .onChange(of: coffee.link == .connected || display.brew?.isUnderWay == true, initial: true) {
                    UIApplication.shared.isIdleTimerDisabled = $1
                }
                .onReceive(second) { _ in if phase != .background { coffee.tick() } }
                .onReceive(proofing.$reading) { Self.post($0) }
                .onReceive(fiveSeconds) { _ in
                    guard phase == .active else { return }
                    Task {
                        await display.refresh()
                        await doughPost.tell(book)
                    }
                }
        }
    }

    /// To the end, also with the phone locked at once, or the app started in
    /// the background by the watch.
    private static func deliver(_ display: KitchenDisplay) {
        let work = UIApplication.shared.beginBackgroundTask()
        Task {
            await display.deliver()
            UIApplication.shared.endBackgroundTask(work)
        }
    }

    /// The running timers to the home screen's widget, when they changed.
    private static func post(_ book: TimerBook) {
        if TimerBoard(book.timers, ready: book.readyTimes(at: .now)).write(to: TimerBoard.shared) {
            WidgetCenter.shared.reloadTimelines(ofKind: TimerBoard.kind)
        }
    }

    /// The box's temperature to the lock screen's widget, and where the box
    /// is, for the widget to ask it by itself. "page" is where ProofingKit
    /// keeps that.
    private static func post(_ reading: ProofingReading?) {
        guard let note = reading.flatMap({ BoxNote($0, page: UserDefaults.standard.url(forKey: "page")) }),
              note.saysMore(than: BoxNote.read(from: TimerBoard.shared)),
              note.write(to: TimerBoard.shared) else { return }
        WidgetCenter.shared.reloadTimelines(ofKind: BoxNote.kind)
    }

    private func back() {
        grace?.cancel()
        grace = nil
        coffee.resume()
        book.wake()
        Self.post(book)
        plans.follow(book)
        if !hasLookedForCards {
            hasLookedForCards = true
            Task {
                // What is on the lock screen is listed a moment after the start.
                try? await Task.sleep(for: .seconds(2))
                let now = Date.now
                await alarms.restoreCards(of: book.timers.filter { !$0.isDone(at: now) }) { timer in
                    book.trouble = "The alarm for \(timer.title) is missing. Stop the timer and start it again."
                }
            }
        }
        Task {
            await display.refresh()
            await doughPost.tell(book)
        }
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
