import CBrew
import Foundation

/// Reads a text the C++ writes into a buffer.
func cText(_ fill: (UnsafeMutablePointer<CChar>, Int) -> Void) -> String {
    var buffer = [CChar](repeating: 0, count: 256)
    buffer.withUnsafeMutableBufferPointer { fill($0.baseAddress!, $0.count) }
    return buffer.withUnsafeBufferPointer { String(cString: $0.baseAddress!) }
}

private func cString<T>(_ field: T) -> String {
    withUnsafeBytes(of: field) { String(decoding: $0.prefix { $0 != 0 }, as: UTF8.self) }
}

public struct Brew: Identifiable, Equatable, Sendable {
    public let id: Int // its place in the file
    public let when: String // "2026-11-28 16:50"
    public let profile: String // empty: a free brew
    public let doseG: Double?
    public let waterG: Double
    public let seconds: Double?
    public let pouredS: Double?
    public let onTime: Bool?
}

/// The brews made with the phone, in the console's own brews.csv format, so
/// the two logs can be put together one day.
@MainActor public final class BrewLog: ObservableObject {
    public struct Count: Equatable, Sendable {
        public var brews = 0
        public var onTime = 0
        public var streak = 0
        public var bestStreak = 0
    }

    @Published public private(set) var brews: [Brew] = [] // newest first
    @Published public private(set) var count = Count()
    @Published public private(set) var trouble: String?

    private let file: URL
    private var lines: [String] = [] // as in the file, without its header

    public init(folder: URL) {
        file = folder.appending(path: "brews.csv")
        do {
            let text = try String(contentsOf: file, encoding: .utf8)
            lines = text.split(whereSeparator: \.isNewline).map(String.init).filter { !$0.hasPrefix("when,") }
        } catch CocoaError.fileReadNoSuchFile {
            // The first brew makes it.
        } catch {
            trouble = "Couldn't read the brew log: \(error.localizedDescription)"
        }
        read()
    }

    public func add(_ line: String) {
        lines.append(line.trimmingCharacters(in: .newlines))
        read()
        save()
    }

    /// Takes one out: a knock that was taken for a brew.
    public func remove(_ brew: Brew) {
        guard brews.contains(brew) else { return }
        lines.remove(at: brew.id)
        read()
        save()
    }

    /// The whole file, to share.
    public var csv: String { cText { cb_header($0, $1) } + lines.map { $0 + "\n" }.joined() }

    nonisolated static func stamp(_ date: Date) -> String {
        let c = Calendar(identifier: .gregorian).dateComponents([.year, .month, .day, .hour, .minute], from: date)
        return String(format: "%04d-%02d-%02d %02d:%02d", c.year!, c.month!, c.day!, c.hour!, c.minute!)
    }

    private func read() {
        brews = lines.enumerated().compactMap { i, line in
            var r = cb_record()
            guard cb_read_record(line, &r) else { return nil }
            return Brew(id: i, when: cString(r.when), profile: cString(r.profile), doseG: r.doseG < 0 ? nil : r.doseG,
                        waterG: r.waterG, seconds: r.seconds < 0 ? nil : r.seconds,
                        pouredS: r.pouredS < 0 ? nil : r.pouredS, onTime: r.onTime < 0 ? nil : r.onTime == 1)
        }.reversed()
        let c = cb_count(csv)
        count = Count(brews: Int(c.brews), onTime: Int(c.onTime), streak: Int(c.streak), bestStreak: Int(c.bestStreak))
    }

    private func save() {
        // A log that couldn't be read is left as it is, not written over.
        guard trouble == nil else { return }
        do {
            try FileManager.default.createDirectory(at: file.deletingLastPathComponent(),
                                                    withIntermediateDirectories: true)
            try Data(csv.utf8).write(to: file, options: .atomic)
        } catch {
            trouble = "Couldn't save the brew log: \(error.localizedDescription)"
        }
    }
}
