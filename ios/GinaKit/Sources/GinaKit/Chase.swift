import Foundation

/// How a pour stands against the time to have all the water in, as the
/// kitchen display's own chase says it: by the whole seconds the clock shows.
public struct Chase: Equatable {
    public enum Pace { case early, onTime, late }

    public let pace: Pace
    /// The water is all in: the time stands still.
    public let isOver: Bool
    /// How much of the time is gone, 0 to 1; the window is its last part.
    public let gone: Double
    public let windowStart: Double
    /// "0:43 left", "0:05 late", "on time", "0:13 early".
    public let text: String
}

extension CoffeeLook {
    /// Nil when there is no time to race, or no pour yet to race it.
    public var chase: Chase? {
        guard let window = pourWindow, phase == .brewing || phase == .done || phase == .ready else { return nil }
        let at = (pouredS ?? elapsedS).rounded(.down)
        let pace: Chase.Pace = at < window.lowerBound ? .early : at > window.upperBound ? .late : .onTime
        let text = switch (pace, pouredS != nil) {
        case (.late, _): "\(brewClock(at - window.upperBound)) late"
        case (.early, true): "\(brewClock(window.lowerBound - at)) early"
        case (.onTime, true): "on time"
        case (_, false): phase == .done ? "" : "\(brewClock(window.upperBound - at)) left"
        }
        return Chase(pace: pace, isOver: pouredS != nil, gone: min(at / window.upperBound, 1),
                     windowStart: window.lowerBound / window.upperBound, text: text)
    }

    static func window(_ from: Double?, _ to: Double?) -> ClosedRange<Double>? {
        guard let from, let to, to > 0, from <= to else { return nil }
        return from...to
    }
}

public func brewClock(_ s: Double) -> String { String(format: "%d:%02d", Int(s) / 60, Int(s) % 60) }
