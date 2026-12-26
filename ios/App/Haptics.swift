import CoreHaptics
import Wrist

/// What the phone's own motor makes of a brew. Unlike the watch it can be
/// told how hard and how long.
@MainActor final class Haptics {
    private var engine: CHHapticEngine?

    func play(_ buzz: Buzz, nearness: Double) {
        guard CHHapticEngine.capabilitiesForHardware().supportsHaptics else { return }
        do {
            let engine = try engine ?? CHHapticEngine()
            self.engine = engine
            engine.playsHapticsOnly = true // music goes on
            engine.isAutoShutdownEnabled = true
            try engine.start() // stopped when idle, or by iOS
            let pattern = try CHHapticPattern(events: buzz.events(nearness: Float(nearness)), parameters: [])
            try engine.makePlayer(with: pattern).start(atTime: CHHapticTimeImmediate)
        } catch {
            engine = nil // made anew for the next one
        }
    }
}

private func knock(_ at: Double, _ strength: Float, sharp: Float = 0.6) -> CHHapticEvent {
    CHHapticEvent(eventType: .hapticTransient, parameters: [
        CHHapticEventParameter(parameterID: .hapticIntensity, value: strength),
        CHHapticEventParameter(parameterID: .hapticSharpness, value: sharp),
    ], relativeTime: at)
}

private func hum(_ at: Double, for length: Double, _ strength: Float, sharp: Float = 0.5) -> CHHapticEvent {
    CHHapticEvent(eventType: .hapticContinuous, parameters: [
        CHHapticEventParameter(parameterID: .hapticIntensity, value: strength),
        CHHapticEventParameter(parameterID: .hapticSharpness, value: sharp),
    ], relativeTime: at, duration: length)
}

private extension Buzz {
    /// Knocks and hums. Only the word to stop is one long hum: it must not be
    /// taken for another. All of it is to be tuned by hand (WHAT YOU FEEL).
    func events(nearness: Float) -> [CHHapticEvent] {
        switch self {
        case .near, .soon, .changed: [knock(0, 0.5 + 0.5 * nearness, sharp: 0.4 + 0.5 * nearness)]
        case .enough: [hum(0, for: 0.7, 1)]
        case .over: [hum(0, for: 0.12, 1, sharp: 1), hum(0.22, for: 0.12, 1, sharp: 1), hum(0.44, for: 0.12, 1, sharp: 1)]
        case .next: [knock(0, 0.5), knock(0.14, 1), knock(0.18, 1)] // up
        case .back: [knock(0, 1), knock(0.14, 0.4)] // down
        case .lost: [knock(0, 1), knock(0.14, 0.4), knock(0.5, 1), knock(0.64, 0.4)]
        case .clockStarts, .started: [knock(0, 1, sharp: 0.3)]
        case .windowOpens, .rang: [knock(0, 1), knock(0.2, 1)]
        case .timeIsUp: [knock(0, 1), knock(0.2, 1), knock(0.4, 1), knock(0.6, 1)]
        case .done, .stopped: [hum(0, for: 0.2, 0.6, sharp: 0.2), hum(0.35, for: 0.2, 0.4, sharp: 0.1)]
        case .failed: [hum(0, for: 0.12, 1), hum(0.22, for: 0.12, 1)]
        }
    }
}
