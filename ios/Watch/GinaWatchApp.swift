import SwiftUI

@main struct GinaWatchApp: App {
    @StateObject private var phone = Phone()

    var body: some Scene {
        WindowGroup { TimersScreen(phone: phone) }
    }
}
