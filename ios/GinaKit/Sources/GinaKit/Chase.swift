import Wrist

extension CoffeeLook {
    /// Nil when there is no time to race, or no pour yet to race it.
    public var chase: Chase? {
        guard let window = pourWindow, phase == .brewing || phase == .done || phase == .ready else { return nil }
        return Chase(window: window, elapsedS: elapsedS, pouredS: pouredS, isDone: phase == .done)
    }

    static func window(_ from: Double?, _ to: Double?) -> ClosedRange<Double>? {
        guard let from, let to, to > 0, from <= to else { return nil }
        return from...to
    }
}
