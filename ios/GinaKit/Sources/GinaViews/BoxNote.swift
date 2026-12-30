import Foundation
import ProofingKit
import SwiftUI

/// The proofing box's temperature for the lock screen's widget, with when it
/// was read. The app writes it into the folder it shares with the widget
/// whenever it has a new one, and with it where the box's page is: the
/// widget then asks the box by itself, as often as iOS lets it, with the
/// phone locked and the app closed. An old reading never stands as if it were
/// new: its time is beside it, and after `oldS` it is no longer the number.
public struct BoxNote: Codable, Equatable, Sendable {
    /// The widget's name to the system.
    public static let kind = "GinaBox"
    /// Older than this, a reading is told as the last one, small.
    public static let oldS = 30 * 60.0
    /// How soon the widget asks to be drawn anew. iOS decides: every 15
    /// minutes to an hour, by its own count.
    public static let againS = 15 * 60.0

    /// The box's page on the home network, as the app found it.
    public var page: URL?
    public var celsius: Double?
    public var readAt: Date?
    /// Where it should be.
    public var low: Double
    public var high: Double

    public init(page: URL? = nil, celsius: Double? = nil, readAt: Date? = nil, low: Double = 25, high: Double = 28) {
        self.page = page
        self.celsius = celsius
        self.readAt = readAt
        self.low = low
        self.high = high
    }

    /// nil: the box said no temperature, and what was known stays.
    public init?(_ reading: ProofingReading, page: URL?) {
        guard let celsius = reading.main.celsius, let readAt = reading.main.readAt else { return nil }
        self.init(page: page, celsius: celsius, readAt: readAt,
                  low: reading.range.lowerBound, high: reading.range.upperBound)
    }

    private static func file(in folder: URL) -> URL { folder.appending(path: "box.json") }

    public static func read(from folder: URL?) -> BoxNote {
        guard let folder, let data = try? Data(contentsOf: file(in: folder)),
              let note = try? JSONDecoder().decode(BoxNote.self, from: data) else { return BoxNote() }
        return note
    }

    @discardableResult public func write(to folder: URL?) -> Bool {
        guard let folder else { return false }
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            try JSONEncoder().encode(self).write(to: Self.file(in: folder), options: .atomic)
            return true
        } catch {
            return false
        }
    }

    /// To a tenth, as the app shows it.
    var shown: Double? { celsius.map { ($0 * 10).rounded() / 10 } }

    /// Whether it says more than an earlier one: another temperature, range
    /// or page, or the same a minute later. Only then is it worth writing.
    public func saysMore(than old: BoxNote) -> Bool {
        if page != old.page || shown != old.shown || low != old.low || high != old.high { return true }
        guard let readAt, let before = old.readAt else { return readAt != old.readAt }
        return readAt.timeIntervalSince(before) >= 60
    }

    /// What the box's page answered, as a note that keeps the page. nil: not
    /// its answer, or no temperature in it.
    public func taken(from data: Data, now: Date = .now) -> BoxNote? {
        let decoder = JSONDecoder()
        // ProofingKit's own key: the box's times are taken by their age.
        decoder.userInfo[CodingUserInfoKey(rawValue: "now")!] = now
        return (try? decoder.decode(ProofingReading.self, from: data)).flatMap { BoxNote($0, page: page) }
    }

    /// Asks the box, for a few seconds at most. nil: out of reach, or never found.
    public func asked() async -> BoxNote? {
        guard let page else { return nil }
        var request = URLRequest(url: page.appending(path: "temperature.json"))
        request.timeoutInterval = 5
        request.cachePolicy = .reloadIgnoringLocalCacheData
        guard let (data, answer) = try? await URLSession.shared.data(for: request),
              (answer as? HTTPURLResponse)?.statusCode == 200 else { return nil }
        return taken(from: data)
    }

    public func isOld(at now: Date) -> Bool { readAt.map { now.timeIntervalSince($0) > Self.oldS } ?? true }

    /// When the widget has to be drawn: now, and when the reading gets old.
    public func moments(from now: Date) -> [Date] {
        guard let readAt, !isOld(at: now) else { return [now] }
        return [now, readAt.addingTimeInterval(Self.oldS + 1)]
    }

    // What the widget says.

    var degrees: String? { shown.map { $0.formatted(.number.precision(.fractionLength(1))) + "°" } }
    var time: String? { readAt?.formatted(date: .omitted, time: .shortened) }

    var state: String? {
        shown.map { $0 < low ? "too cold" : $0 > max(low, high) ? "too warm" : "in range" }
    }

    /// Above the clock, in one line.
    func line(at now: Date) -> String {
        guard let degrees, let time else { return "Box: open Gina" }
        return isOld(at: now) ? "Box: none since \(time)" : "Box \(degrees) at \(time)"
    }
}

/// Under the lock screen's clock: the box's temperature, when it was read,
/// and whether that is in its range. The lock screen has no colours.
public struct BoxNoteView: View {
    let note: BoxNote
    let now: Date
    let isInline: Bool

    public init(note: BoxNote, now: Date, isInline: Bool = false) {
        self.note = note
        self.now = now
        self.isInline = isInline
    }

    public var body: some View {
        if isInline {
            Text(note.line(at: now))
        } else {
            VStack(alignment: .leading, spacing: 0) {
                Label("BOX", systemImage: "thermometer.medium").font(.caption2.weight(.semibold))
                if let degrees = note.degrees, let time = note.time, let state = note.state {
                    if note.isOld(at: now) {
                        Text("no reading").font(.headline)
                        Text("last \(degrees) at \(time)").font(.caption)
                    } else {
                        Text(degrees).font(.system(size: 28, weight: .bold, design: .rounded).monospacedDigit())
                        Text("at \(time), \(state)").font(.caption)
                    }
                } else {
                    Text("no reading").font(.headline)
                    Text("Open Gina by the box.").font(.caption)
                }
            }
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
            .accessibilityElement(children: .combine)
        }
    }
}
