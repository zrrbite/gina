import GinaKit
import ProofingKit
import SwiftUI

/// Bread and pizza, one at a time, and behind their small graph the proofing
/// box's own page. The box is asked while any of them is up, and once more when
/// a bake is over (BoxForBakes): until then nothing is looked for on the network.
struct DoughPage: View {
    @ObservedObject var book: TimerBook
    let bakes: BakeLog
    @ObservedObject var display: KitchenDisplay
    @ObservedObject var box: ProofingBox
    let plans: PlanBook
    let backup: BakeBackup
    @AppStorage("dough.pizza") private var isPizza = false
    @State private var showsBox = false
    @Environment(\.scenePhase) private var phase

    var body: some View {
        if showsBox {
            VStack(alignment: .leading, spacing: 0) {
                Button { showsBox = false } label: {
                    Label(isPizza ? "Pizza" : "Bread", systemImage: "chevron.left")
                        .font(.headline).foregroundStyle(Look.coffee)
                        .padding(.horizontal, 16)
                        .frame(minHeight: 44)
                        .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                ProofingPage(box: box, book: book, bakes: bakes, display: display, backup: backup)
            }
            .background(Look.paper)
        } else {
            ScrollView {
                VStack(spacing: 0) {
                    DoughSwitch(isPizza: $isPizza).padding([.horizontal, .top])
                    TimelineView(.periodic(from: .now, by: 1)) { page(now: $0.date) }
                    if readings == nil || !Self.hasGraph(isPizza: isPizza, book: book, now: .now) {
                        WideButton(title: "PROOFING BOX", detail: temperature) { showsBox = true }
                            .padding([.horizontal, .bottom])
                    }
                }
            }
            .background(Look.paper)
            .task(id: phase) {
                while phase == .active, !Task.isCancelled {
                    await box.refresh()
                    try? await Task.sleep(for: .seconds(10))
                }
            }
        }
    }

    @ViewBuilder private func page(now: Date) -> some View {
        let readings = readings, celsius = readings == nil ? nil : box.reading?.main.celsius
        let marks = proofingMarks(book: book, display: display)
        if isPizza {
            PizzaPage(book: book, now: now, box: readings, celsius: celsius, marks: marks, plans: plans) { showsBox = true }
        } else {
            SourdoughPage(book: book, bakes: bakes, now: now, box: readings, celsius: celsius, marks: marks,
                          plans: plans, backup: backup) { showsBox = true }
        }
    }

    /// Whether the page has the small graph, the other way to the box's page:
    /// only with something rising.
    static func hasGraph(isPizza: Bool, book: TimerBook, now: Date) -> Bool {
        isPizza ? book.timer(of: .pizza) != nil : book.line(at: now).isBaking || book.timer(of: .starter) != nil
    }

    private var temperature: String {
        guard readings != nil, let celsius = box.reading?.main.celsius else { return "no reading" }
        return String(format: "%.1f°", celsius)
    }

    /// None from a box that is silent now, or out of reach.
    private var readings: BoxReadings? {
        guard box.isFound, let reading = box.reading, reading.main.celsius != nil else { return nil }
        return BoxForBakes.readings(reading, in: DateInterval(start: .distantPast, end: .distantFuture))
    }
}

/// Bread or pizza.
struct DoughSwitch: View {
    @Binding var isPizza: Bool

    var body: some View {
        HStack(spacing: 0) {
            choice("Bread", false)
            choice("Pizza", true)
        }
        .padding(3)
        .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
    }

    private func choice(_ name: String, _ pizza: Bool) -> some View {
        Button { isPizza = pizza } label: {
            Text(name)
                .font(.subheadline.weight(.semibold))
                .frame(maxWidth: .infinity, minHeight: 40)
                .foregroundStyle(isPizza == pizza ? .black : Look.dim)
                .background(isPizza == pizza ? Look.coffee : .clear, in: RoundedRectangle(cornerRadius: 11))
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(isPizza == pizza ? .isSelected : [])
    }
}

/// What goes on the box's graph: the steps of the bake with a pizza's rises,
/// which are doughs too, and the starter beside them.
@MainActor private func proofingMarks(book: TimerBook, display: KitchenDisplay) -> [ProofingMark] {
    (bakeRuns(book: book, display: display) + book.runs(of: .pizza, at: .now)).map {
        ProofingMark(name: $0.title, from: $0.from, to: $0.to)
    } + book.runs(of: .starter, at: .now).map {
        ProofingMark(name: $0.title, from: $0.from, to: $0.to, isBeside: true)
    }
}

private struct ProofingPage: View {
    let box: ProofingBox
    @ObservedObject var book: TimerBook
    @ObservedObject var bakes: BakeLog
    @ObservedObject var display: KitchenDisplay
    let backup: BakeBackup
    @State private var showsBakes = false
    @Environment(\.scenePhase) private var phase

    var body: some View {
        ProofingScreen(box: box, marks: proofingMarks(book: book, display: display)) {
            if !bakes.bakes.isEmpty {
                WideButton(title: "BAKES", detail: "\(bakes.bakes.count)") { showsBakes = true }
                    .padding([.horizontal, .bottom], 20)
            }
        }
        .sheet(isPresented: $showsBakes) { BakesPage(log: bakes, backup: backup) }
        .task(id: phase) { if phase == .active { await box.follow() } }
    }
}
