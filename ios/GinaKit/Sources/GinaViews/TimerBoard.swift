import GinaKit
import SwiftUI

/// The running timers as the home screen's widget shows them. The app writes
/// them where the widget can read (the two share one folder, the app group),
/// since a widget is another program and sees nothing of the app's own.
public struct TimerBoard: Codable, Equatable, Sendable {
    public struct Line: Codable, Equatable, Identifiable, Sendable {
        public let id: UUID
        public let title: String
        public let startsAt: Date
        public let endsAt: Date
        /// When the route it is a leg of is over; nil: it is no leg.
        public var readyAt: Date? = nil

        public init(id: UUID = UUID(), title: String, startsAt: Date, endsAt: Date, readyAt: Date? = nil) {
            self.readyAt = readyAt
            self.id = id
            self.title = title
            self.startsAt = startsAt
            self.endsAt = endsAt
        }
    }

    /// The folder the app and its widget share.
    public static let group = "group.com.zrrbite.gina"
    /// The widget's name to the system.
    public static let kind = "GinaTimers"
    /// As many lines as a widget has room for.
    public static let room = 3

    public var lines: [Line] // soonest first

    public init(lines: [Line] = []) { self.lines = lines.sorted { $0.endsAt < $1.endsAt } }

    public init(_ timers: [KitchenTimer], ready: [UUID: Date] = [:]) {
        self.init(lines: timers.map {
            Line(id: $0.id, title: $0.words, startsAt: $0.startedAt, endsAt: $0.endsAt, readyAt: ready[$0.id])
        })
    }

    /// nil: the app is built without its group, and the widget stays empty.
    public static var shared: URL? {
        FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: group)
    }

    private static func file(in folder: URL) -> URL { folder.appending(path: "timers.json") }

    /// Nothing, if none was written, or it can't be read.
    public static func read(from folder: URL?) -> TimerBoard {
        guard let folder, let data = try? Data(contentsOf: file(in: folder)),
              let board = try? JSONDecoder().decode(TimerBoard.self, from: data) else { return TimerBoard() }
        return board
    }

    /// Whether it differed from what was there: only then the widget is drawn anew.
    @discardableResult public func write(to folder: URL?) -> Bool {
        guard let folder, self != Self.read(from: folder) else { return false }
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            try JSONEncoder().encode(self).write(to: Self.file(in: folder), options: .atomic)
            return true
        } catch {
            return false
        }
    }

    /// When the widget has to be drawn: now, and as each timer ends. The
    /// counting between is the system's own.
    public func moments(from now: Date) -> [Date] {
        [now] + lines.map(\.endsAt).filter { $0 > now }
    }

    /// The lines to show, and how many are left out for want of room: the
    /// last line then says so.
    public var shown: (lines: [Line], more: Int) {
        lines.count <= Self.room ? (lines, 0) : (Array(lines.prefix(Self.room - 1)), lines.count - Self.room + 1)
    }
}

/// The home screen's widget: every running timer, soonest first. Small, or
/// wide with the time each one ends.
public struct TimerBoardView: View {
    /// Behind it, as behind the app's pages.
    public static let paper = Look.paper

    let board: TimerBoard
    let now: Date
    let isWide: Bool

    public init(board: TimerBoard, now: Date, isWide: Bool) {
        self.board = board
        self.now = now
        self.isWide = isWide
    }

    public var body: some View {
        let (lines, more) = board.shown
        VStack(alignment: .leading, spacing: isWide ? 8 : 6) {
            if lines.isEmpty {
                Text("No timers").font(.headline).foregroundStyle(.white)
                Text("Start one in Gina.").font(.subheadline).foregroundStyle(Look.dim)
            }
            ForEach(lines) { line in
                if isWide { wide(line) } else { small(line) }
            }
            if more > 0 {
                Text("+ \(more) more").font(.caption.weight(.semibold)).foregroundStyle(Look.dim)
            }
        }
        // In the middle: one or two lines leave room, and not all of it below.
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
    }

    private func isDone(_ line: TimerBoard.Line) -> Bool { line.endsAt <= now }

    /// A step of the bake isn't done when it rings: it is time for it.
    private func name(_ line: TimerBoard.Line) -> String {
        isDone(line) ? CountdownWords.due(line.title) ?? StepWords.shown(line.title) : CountdownWords.wait(line.title)
    }

    @ViewBuilder private func left(_ line: TimerBoard.Line, size: CGFloat) -> some View {
        if isDone(line) {
            Text(CountdownWords.due(line.title) == nil ? "DONE" : "NOW")
                .font(.system(size: size, weight: .bold, design: .rounded))
                .foregroundStyle(Look.done)
        } else {
            CountdownClock(starts: line.startsAt, ends: line.endsAt)
                .font(.system(size: size, weight: .bold, design: .rounded))
                .foregroundStyle(Look.coffee)
        }
    }

    private func ready(_ line: TimerBoard.Line) -> String {
        line.readyAt.map { " · ready \($0.formatted(date: .omitted, time: .shortened))" } ?? ""
    }

    private func small(_ line: TimerBoard.Line) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(name(line)).font(.caption2.weight(.semibold)).foregroundStyle(Look.dim)
            left(line, size: 22)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.6)
        .accessibilityElement(children: .combine)
    }

    private func wide(_ line: TimerBoard.Line) -> some View {
        let time = line.endsAt.formatted(date: .omitted, time: .shortened)
        return HStack(alignment: .center, spacing: 12) {
            VStack(alignment: .leading, spacing: 0) {
                Text(name(line)).font(.subheadline.weight(.semibold)).foregroundStyle(.white)
                Text((isDone(line) ? "ended at \(time)" : StepWords.when(line.title, time)) + ready(line))
                    .font(.caption).foregroundStyle(Look.dim)
            }
            Spacer(minLength: 0)
            // To the right edge: the system's counting text is as wide as it is let.
            left(line, size: 28).multilineTextAlignment(.trailing).frame(width: 120, alignment: .trailing)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.6)
        .accessibilityElement(children: .combine)
    }
}
