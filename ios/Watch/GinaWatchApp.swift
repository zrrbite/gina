import SwiftUI

@main struct GinaWatchApp: App {
    @StateObject private var phone = Phone()

    var body: some Scene {
        WindowGroup { HomeScreen(phone: phone) }
    }
}
