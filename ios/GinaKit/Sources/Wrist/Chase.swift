import Foundation

/// How a pour stands against the time to have all the water in, as the
/// kitchen display's own chase says it: by the whole seconds the clock shows.
public struct Chase: Equatable, Sendable {
    public enum Pace: Sendable { case early, onTime, late }

    public let pace: Pace
    /// The water is all in: the time stands still.
    public let isOver: Bool
    /// How much of the time is gone, 0 to 1; the window is its last part.
    public let gone: Double
    public let windowStart: Double
    /// "0:43 left", "0:05 late", "on time", "0:13 early".
    public let text: String

    /// - Parameter pouredS: when the water was all in; nil: not yet.
    /// - Parameter isDone: the brew is, so there is no time left to tell.
    public init(window: ClosedRange<Double>, elapsedS: Double, pouredS: Double?, isDone: Bool) {
        let at = (pouredS ?? elapsedS).rounded(.down)
        pace = at < window.lowerBound ? .early : at > window.upperBound ? .late : .onTime
        isOver = pouredS != nil
        gone = min(at / window.upperBound, 1)
        windowStart = window.lowerBound / window.upperBound
        text = switch (pace, isOver) {
        case (.late, _): "\(brewClock(at - window.upperBound)) late"
        case (.early, true): "\(brewClock(window.lowerBound - at)) early"
        case (.onTime, true): "on time"
        case (_, false): isDone ? "" : "\(brewClock(window.upperBound - at)) left"
        }
    }
}

public func brewClock(_ s: Double) -> String { String(format: "%d:%02d", Int(s) / 60, Int(s) % 60) }
