import GinaKit
import GinaViews
import SwiftUI

@main struct GinaApp: App {
    @StateObject private var book = TimerBook(folder: .applicationSupportDirectory, alarms: PhoneAlarms())
    @Environment(\.scenePhase) private var phase

    var body: some Scene {
        WindowGroup {
            RootView(book: book)
                .onChange(of: phase, initial: true) { _, now in
                    if now == .active { book.wake() }
                }
        }
    }
}
