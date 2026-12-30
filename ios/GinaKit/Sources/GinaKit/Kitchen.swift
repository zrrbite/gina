import CKitchen
import Foundation

/// Reads a text the C++ writes into a buffer. The longest is a recipe or a
/// file of a few hundred bytes.
private func text(_ fill: (UnsafeMutablePointer<CChar>, Int) -> Void) -> String {
    var buffer = [CChar](repeating: 0, count: 2048)
    buffer.withUnsafeMutableBufferPointer { fill($0.baseAddress!, $0.count) }
    return buffer.withUnsafeBufferPointer { String(cString: $0.baseAddress!) }
}

private func pairs(_ lines: String) -> [(String, String)] {
    lines.split(separator: "\n").compactMap { line in
        let halves = line.split(separator: "\t", maxSplits: 1)
        return halves.count == 2 ? (String(halves[0]), String(halves[1])) : nil
    }
}

/// How the console writes times and titles.
public enum Kitchen {
    public static func left(_ seconds: Double) -> String { text { ck_left(seconds, $0, $1) } }
    public static func length(minutes: Int) -> String { text { ck_length(Int32(minutes), $0, $1) } }
    public static func adjust(minutes: Int, by direction: Int) -> Int {
        Int(ck_adjust_minutes(Int32(minutes), Int32(direction)))
    }
    public static func title(_ typed: String) -> String { text { ck_title(typed, $0, $1) } }
}

/// One ingredient: "355" g of "water".
public struct Part: Equatable, Identifiable, Sendable {
    public let grams: String
    public let name: String
    public var id: String { name }
}

/// SOURDOUGH, kept as the text of the console's own file.
public struct Bake: Equatable, Sendable {
    public private(set) var file: String

    public init(file: String = "") { self.file = file }

    public var flourG: Int { Int(ck_bake_read(file).flourG) }
    public var waterPct: Int { Int(ck_bake_read(file).waterPct) }
    public var folds: Int { Int(ck_bake_read(file).folds) }
    /// The step to start next; nil with no bake under way.
    public var next: Step? {
        let next = Int(ck_bake_read(file).next)
        return Self.steps.first { $0.id == next }
    }
    public var isUnderWay: Bool { ck_bake_read(file).underWay }
    public var parts: [Part] {
        pairs(text { ck_bake_parts(file, $0, $1) }).map { Part(grams: $0.0, name: $0.1) }
    }

    public mutating func adjustFlour(_ direction: Int) {
        file = text { ck_bake_adjust(file, Int32(direction), 0, $0, $1) }
    }
    public mutating func adjustWater(_ direction: Int) {
        file = text { ck_bake_adjust(file, 0, Int32(direction), $0, $1) }
    }

    public struct Step: Identifiable, Equatable, Sendable {
        public let id: Int
        public let name: String
        public let minutes: Int // 0: it ends the bake
    }
    public static let steps: [Step] = (0..<Int(ck_bake_steps())).map { i in
        Step(id: i, name: text { ck_bake_step_name(Int32(i), $0, $1) },
             minutes: Int(ck_bake_step_minutes(Int32(i))))
    }

    /// Starts a step: its timer's title, or nil for the one that ends the bake.
    public mutating func start(_ step: Step, now: Date) -> String? {
        var title = ""
        let before = file
        file = text { out, size in
            title = text { ck_bake_start(before, Int32(step.id), now.timeIntervalSince1970, out, size, $0, $1) }
        }
        return title.isEmpty ? nil : title
    }
    /// Its timer was taken away before it rang.
    public mutating func removed(title: String, now: Date) {
        file = text { ck_bake_removed(file, title, now.timeIntervalSince1970, $0, $1) }
    }
    /// Its timer rang: the step after it is next.
    public mutating func ended(title: String, at: Date) {
        file = text { ck_bake_ended(file, title, at.timeIntervalSince1970, $0, $1) }
    }
    /// Something was done with it now, so it isn't forgotten.
    public mutating func touch(now: Date) {
        file = text { ck_bake_touch(file, now.timeIntervalSince1970, $0, $1) }
    }
    /// A bake forgotten in the fridge ends by itself.
    public mutating func expire(running: Bool, now: Date) {
        file = text { ck_bake_expire(file, running, now.timeIntervalSince1970, $0, $1) }
    }
}

/// PIZZA, kept as the text of the console's own file.
public struct Pizza: Equatable, Sendable {
    public private(set) var file: String

    public init(file: String = "") { self.file = file }

    public struct Line: Identifiable, Equatable, Sendable {
        public let id: Int
        public let name: String
        public let value: String
    }
    public var lines: [Line] {
        pairs(text { ck_pizza_lines(file, $0, $1) }).enumerated().map {
            Line(id: $0.offset, name: $0.element.0, value: $0.element.1)
        }
    }
    public var parts: [Part] {
        pairs(text { ck_pizza_parts(file, $0, $1) }).map { Part(grams: $0.0, name: $0.1) }
    }
    public mutating func adjust(_ line: Line, _ direction: Int) {
        file = text { ck_pizza_adjust(file, Int32(line.id), Int32(direction), $0, $1) }
    }
}
