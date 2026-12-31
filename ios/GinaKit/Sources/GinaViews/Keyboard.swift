import SwiftUI
#if canImport(UIKit) && !os(watchOS)
import UIKit
#endif

/// The keyboard covers the tabs, so it must never be left standing: it goes
/// down on Done, on a tap beside the field, on a drag, on START and when the
/// tab changes.
enum Keyboard {
    @MainActor static func down() {
        #if canImport(UIKit) && !os(watchOS)
        UIApplication.shared.sendAction(#selector(UIResponder.resignFirstResponder), to: nil, from: nil, for: nil)
        #endif
    }
}

extension View {
    /// A scrolling page: a drag or a tap on anything but a field or a button
    /// puts the keyboard away.
    func putsKeyboardAway() -> some View {
        scrollDismissesKeyboard(.immediately)
            .contentShape(Rectangle())
            .onTapGesture { Keyboard.down() }
    }
}
