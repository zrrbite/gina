import Foundation

/// How a step of the bake is worded. Its timer runs toward the thing to do: the
/// dough is stretched when FIRST STRETCH rings, not while it counts. So a
/// running one says what is waited for, its alarm that it is time, and the
/// button after it what was just done. The timer's own title stays what it
/// was ("COIL FOLD 2"): the bake, its record, the graph and the kitchen
/// display all go by that.
public enum StepWords {
    private enum Kind {
        case preferment, stretch, fold(Int)
    }

    /// Between a timer's title and what it runs toward, where both are told in one.
    private static let mark: Character = "\u{1F}"

    /// A leg of a route in one title: the timer's own, and what is done when it rings.
    public static func leg(_ title: String, then action: String?) -> String {
        action.map { "\(title)\(mark)\($0)" } ?? title
    }

    private static func leg(_ words: String) -> (title: String, then: String)? {
        let parts = words.split(separator: mark, maxSplits: 1)
        return parts.count == 2 ? (String(parts[0]), String(parts[1])) : nil
    }

    /// "INTO THE BOX" as "Into the box".
    public static func sentence(_ words: String) -> String {
        words.prefix(1).uppercased() + words.dropFirst().lowercased()
    }

    /// Whether these are the words of a leg with something to do at its end.
    public static func isLeg(_ words: String) -> Bool { leg(words) != nil }

    private static func kind(_ title: String) -> Kind? {
        if title == Bake.steps[0].name { return .preferment }
        if title == Bake.steps[1].name { return .stretch }
        let fold = Bake.steps[BakeLine.fold].name + " "
        guard title.hasPrefix(fold), let number = Int(title.dropFirst(fold.count)), number > 0 else { return nil }
        return .fold(number)
    }

    /// A timer's title as it is read. The starter's timer is kept, sent and matched as
    /// "STARTER" (the kitchen display and the box's graph know it by that), and
    /// is read as the levain it times.
    public static func shown(_ title: String) -> String {
        if let its = leg(title) { return shown(its.title) }
        return title == Loose.starter.rawValue ? "LEVAIN" : title
    }

    /// Whether a timer of this title is a step of a bake.
    public static func isStep(_ title: String) -> Bool { kind(title) != nil }

    /// Over its countdown: "COIL FOLD 2 IN". Any other timer keeps its title.
    public static func wait(_ title: String) -> String {
        if let its = leg(title) { return "\(shown(its.title)) · \(its.then) IN" }
        return switch kind(title) {
        case .preferment: "MIX THE DOUGH IN"
        case .stretch, .fold: "\(title) IN"
        case nil: shown(title)
        }
    }

    /// When it rings: "Time for coil fold 2". Any other timer is done.
    public static func due(_ title: String) -> String {
        if let its = leg(title) { return "\(sentence(shown(its.title))): \(its.then.lowercased()) now" }
        return switch kind(title) {
        case .preferment: "Time to mix the dough"
        case .stretch: "Time for the first stretch"
        case .fold(let number): "Time for coil fold \(number)"
        case nil: "\(shown(title)) is done"
        }
    }

    /// Beside the countdown, with the time it ends: "fold at 15.30".
    public static func when(_ title: String, _ time: String) -> String {
        if let its = leg(title) { return "\(its.then.lowercased()) at \(time)" }
        return switch kind(title) {
        case .preferment: "mix at \(time)"
        case .stretch: "stretch at \(time)"
        case .fold: "fold at \(time)"
        case nil: "rings at \(time)"
        }
    }

    /// The button that starts a step's timer says what was done just before,
    /// as far as that is known: `step` is the one to start, `folds` the folds
    /// behind it, and `before` whether the step before it was done or left out.
    public static func start(step: Int, folds: Int, before isDone: Bool) -> String {
        let wait = "START THE WAIT"
        if step == BakeLine.fold, folds > 0 { return "FOLD \(folds) DONE, \(wait)" }
        if step == BakeLine.fold, isDone { return "STRETCH DONE, \(wait)" }
        if step == 1 { return "MIXED, \(wait)" }
        return wait
    }
}
