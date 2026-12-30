import GinaKit
import SwiftUI

/// How far the bulk fermentation is, filling toward its end, and when that
/// should be. It moves with the box's warmth, a pause in the fridge and the jar.
struct BulkCard: View {
    @ObservedObject var book: TimerBook
    let bulk: BulkProgress
    let box: BoxReadings?
    let now: Date
    /// Not where the step has the jar already.
    let offersJar: Bool
    @State private var showsJar: Bool
    @State private var showsAim: Bool

    init(book: TimerBook, bulk: BulkProgress, box: BoxReadings?, now: Date, offersJar: Bool,
         showsJar: Bool = false, showsAim: Bool = false) {
        self.book = book
        self.bulk = bulk
        self.box = box
        self.now = now
        self.offersJar = offersJar
        _showsJar = State(initialValue: showsJar)
        _showsAim = State(initialValue: showsAim)
    }

    private var canRead: Bool { offersJar && bulk.canRead && book.pause == nil }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .top) {
                VStack(alignment: .leading, spacing: 0) {
                    Text(bulk.isReady ? "Bulk" : book.pause == nil ? "Bulk ready" : "Bulk ready, if it comes out now")
                        .font(.footnote).foregroundStyle(Look.dim)
                    Text(bulk.readyAt.map { "about \(clock($0))" } ?? "about ready")
                        .font(.system(size: 28, weight: .bold, design: .rounded).monospacedDigit())
                        .foregroundStyle(bulk.isReady ? Look.on : .white)
                }
                .accessibilityElement(children: .combine)
                Spacer()
                if canRead { link(showsJar ? "DONE" : "RISE CHECK") { showsJar.toggle() } }
            }
            BulkBar(bulk: bulk)
            HStack {
                Text(length).foregroundStyle(.white)
                Spacer()
                Button { showsAim.toggle() } label: {
                    Text("of about \(Kitchen.length(minutes: bulk.aim.minutes))").foregroundStyle(Look.dim)
                        + Text(showsAim ? "  Done" : "  Change").fontWeight(.semibold).foregroundStyle(Look.coffee)
                }
                .buttonStyle(.plain)
                .frame(minHeight: 44)
                .contentShape(Rectangle())
                .padding(.vertical, -12) // what is tapped is higher than its text
            }
            .font(.subheadline)
            BulkParts(bulk: bulk)
            if let ferment = book.fermentation(at: now) { FermentNote(ferment: ferment, now: now) }
            if let note { Text(note).font(.subheadline).foregroundStyle(.white).lineLimit(3) }
            if canRead, showsJar { JarRow(book: book, box: box, now: now) }
            if showsAim {
                SetRow(name: "BULK IN A WARM BOX", value: Kitchen.length(minutes: bulk.aim.minutes), fill: Look.raised) { book.adjustAim(minutes: $0) }
                SetRow(name: "RISEN BY THEN", value: "\(bulk.aim.risen) %", fill: Look.raised) { book.adjustAim(risen: $0) }
            }
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        // Else the texts shrink to save height, with room to spare.
        .fixedSize(horizontal: false, vertical: true)
        .padding(.horizontal, 16)
        .padding(.vertical, 12)
        .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }

    private func link(_ name: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(name).font(.subheadline.weight(.bold)).foregroundStyle(Look.coffee)
                .frame(minHeight: 44)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }

    /// To five minutes: it is no better than that.
    private func clock(_ at: Date) -> String {
        PlanPage.time(Date(timeIntervalSinceReferenceDate: (at.timeIntervalSinceReferenceDate / 300).rounded() * 300), from: now)
    }

    private var isByClock: Bool { bulk.jar == nil && abs(bulk.done - (book.bulk(at: now, box: nil)?.done ?? 0)) < 1 && BulkPart.all(bulk).isEmpty }

    private var length: String {
        isByClock ? Kitchen.length(minutes: Int(bulk.done)) : "about \(Kitchen.length(minutes: Int((bulk.done / 5).rounded()) * 5))"
    }

    private var note: String? {
        if bulk.isReady { return "Look at the dough: domed, bubbly, and loose at the edge of the tub?" }
        if let jar = bulk.jar {
            let own = book.bulk(at: now, box: box, byJar: false)?.readyAt.map { ". By the clock, \(clock($0))" } ?? ""
            return "Jar at \(PlanPage.time(jar.at, from: now)): \(jar.risen) % risen\(own)"
        }
        guard let readyAt = bulk.readyAt, let warm = book.bulk(at: now, box: nil)?.readyAt else { return nil }
        let more = Int((readyAt.timeIntervalSince(warm) / 300).rounded()) * 5
        guard abs(more) >= 10 else { return nil }
        return "\(Kitchen.length(minutes: abs(more))) \(more > 0 ? "later than in a warm box" : "sooner: the box is too warm, or was")"
    }
}

/// How far a bulk had come that is over.
struct BulkDone: View {
    let bulk: BulkProgress

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("Fermented, as hours in a warm box").font(.footnote).foregroundStyle(Look.dim)
            BulkBar(bulk: bulk)
            HStack {
                Text("about \(Kitchen.length(minutes: Int((bulk.done / 5).rounded()) * 5))").fontWeight(.semibold).foregroundStyle(.white)
                Spacer()
                Text("of about \(Kitchen.length(minutes: bulk.aim.minutes))").foregroundStyle(Look.dim)
            }
            .font(.subheadline)
            BulkParts(bulk: bulk)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
    }
}

/// What a bulk is made of, once the cold has had a part in it.
private struct BulkPart: Identifiable {
    let name: String
    let minutes: Int
    let isEstimate: Bool
    var id: String { name }

    static func all(_ bulk: BulkProgress) -> [BulkPart] {
        guard bulk.cooling + bulk.warmingUp > 0 else { return [] }
        return [BulkPart(name: "Warm", minutes: bulk.warm, isEstimate: false),
                BulkPart(name: "While it cooled", minutes: bulk.cooling, isEstimate: true),
                BulkPart(name: "While it warmed up", minutes: bulk.warmingUp, isEstimate: true)].filter { $0.minutes > 0 }
    }

    /// Striped: an estimate.
    @MainActor @ViewBuilder var fill: some View {
        if isEstimate {
            Canvas { context, size in
                context.fill(Path(CGRect(origin: .zero, size: size)), with: .color(Look.time.opacity(0.4)))
                var stripes = Path()
                for x in stride(from: -size.height, to: size.width, by: 6) {
                    stripes.move(to: CGPoint(x: x, y: size.height))
                    stripes.addLine(to: CGPoint(x: x + size.height, y: 0))
                }
                context.stroke(stripes, with: .color(Look.time), lineWidth: 2)
            }
            .clipped() // else the stripes run into what is beside them
        } else {
            Look.coffee
        }
    }
}

/// What each is, and how long.
private struct BulkParts: View {
    let bulk: BulkProgress

    var body: some View {
        ForEach(BulkPart.all(bulk)) { part in
            HStack(spacing: 8) {
                part.fill.frame(width: 11, height: 11).clipShape(RoundedRectangle(cornerRadius: 3))
                Text(part.name)
                Spacer()
                Text("\(part.isEstimate ? "about " : "")\(Kitchen.length(minutes: part.minutes))").fontWeight(.semibold)
            }
            .accessibilityElement(children: .combine)
        }
        .font(.subheadline).foregroundStyle(.white)
    }
}

/// The bar that fills toward the end of the bulk, with the jar as a dot.
private struct BulkBar: View {
    let bulk: BulkProgress

    var body: some View {
        let parts = BulkPart.all(bulk)
        return GeometryReader { room in
            let width = room.size.width
            ZStack(alignment: .leading) {
                Look.paper
                if parts.isEmpty || bulk.isReady {
                    Rectangle().fill(bulk.isReady ? Look.on : Look.coffee).frame(width: width * bulk.share)
                } else {
                    HStack(spacing: 0) {
                        ForEach(parts) { part in
                            part.fill.frame(width: width * CGFloat(part.minutes) / CGFloat(bulk.aim.minutes))
                        }
                    }
                }
            }
            .clipShape(RoundedRectangle(cornerRadius: 5))
            .overlay(alignment: .leading) {
                if let at = bulk.jarShare {
                    Circle().fill(.white).frame(width: 9, height: 9)
                        .padding(2).background(Look.card, in: Circle())
                        .offset(x: min(width - 13, max(0, width * at - 6.5)))
                }
            }
        }
        .frame(height: 16)
        .accessibilityHidden(true)
    }
}

/// What a jar with a piece of the dough says. Left alone, nothing is noted.
struct JarRow: View {
    @ObservedObject var book: TimerBook
    let box: BoxReadings?
    let now: Date

    var body: some View {
        let jar = book.freshJar(at: now)
        VStack(alignment: .leading, spacing: 0) {
            SetRow(name: "RISE IN THE JAR", value: jar.map { "\($0.risen) %" } ?? "not read", fill: Look.raised) {
                book.adjustJar($0, box: box)
            }
            HStack {
                Text("Expected about \(book.expectedInJar(at: now, box: box) ?? 0) %. Aim for \(book.aim.risen) %.").foregroundStyle(Look.dim)
                Spacer()
                if jar != nil {
                    Button { book.forgetJar() } label: {
                        Text("Not read").fontWeight(.semibold).foregroundStyle(Look.coffee)
                            .frame(minHeight: 44)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .padding(.vertical, -12)
                }
            }
            .frame(minHeight: 20) // as high without Not read: + stays where it is
            .font(.footnote)
            .lineLimit(1)
            .minimumScaleFactor(0.7)
        }
    }
}
