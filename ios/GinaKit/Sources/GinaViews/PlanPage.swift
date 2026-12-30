import GinaKit
import SwiftUI

/// The way to a plan, on its kind's page: what comes next, once there is one.
struct PlanButton: View {
    let kind: PlanKind
    @ObservedObject var plans: PlanBook
    let book: TimerBook
    let now: Date
    @State private var isOpen = false

    var body: some View {
        Tile(title: "PLAN", detail: detail) {
            plans.open(kind, book: book)
            isOpen = true
        }
        .sheet(isPresented: $isOpen) {
            TimelineView(.periodic(from: .now, by: 10)) { PlanPage(kind: kind, plans: plans, book: book, now: $0.date) }
        }
    }

    private var detail: String {
        guard let plan = plans.plans[kind], plan.isOn else { return "ready when?" }
        let next = plan.entries(at: now).first { !$0.isBehind }
        return next.map { "\($0.step.name) \(PlanPage.time($0.at, from: now))" } ?? "ready \(PlanPage.time(plan.ready(at: now), from: now))"
    }
}

/// When it is to be ready, and every step back from there. Followed, a step
/// begun late moves the rest.
struct PlanPage: View {
    let kind: PlanKind
    @ObservedObject var plans: PlanBook
    let book: TimerBook
    let now: Date
    @State private var setsTimes: Bool
    @Environment(\.dismiss) private var dismiss

    init(kind: PlanKind, plans: PlanBook, book: TimerBook, now: Date, setsTimes: Bool = false) {
        self.kind = kind
        self.plans = plans
        self.book = book
        self.now = now
        _setsTimes = State(initialValue: setsTimes)
    }

    var body: some View {
        ScrollView { page.padding() }.background(Look.paper)
    }

    var page: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text(kind == .bread ? "BREAD" : "PIZZA").font(.title.weight(.bold)).foregroundStyle(.white)
                Spacer()
                Button("Close") { dismiss() }.frame(minHeight: 44)
            }
            .foregroundStyle(Look.coffee)
            .buttonStyle(.plain)
            if let plan = plans.plans[kind] {
                ready(plan)
                steps(plan)
                times(plan)
                if let trouble = plans.trouble, plan.isOn { Text(trouble).font(.subheadline).foregroundStyle(Look.done) }
                if plan.isOn {
                    StepButton(title: "STOP THE PLAN", strong: false) { plans.stop(kind) }
                } else {
                    StepButton(title: "REMIND ME AT EACH STEP", strong: true) { plans.start(kind, book: book) }
                }
            }
        }
    }

    private func ready(_ plan: Plan) -> some View {
        let at = plan.ready(at: now)
        let isLate = at > plan.readyAt.addingTimeInterval(60)
        return VStack(alignment: .leading, spacing: 4) {
            if plan.isPaused == true {
                Text("The dough waits in the fridge: if it comes out now. No reminders until then.")
                    .font(.footnote).foregroundStyle(Look.time).lineLimit(2)
            }
            Text(isLate ? "Ready, instead of \(Self.day(plan.readyAt)) \(Self.clock(plan.readyAt))" : "Ready")
                .font(.footnote).foregroundStyle(Look.dim)
            Text("\(Self.day(at)) \(Self.clock(at))")
                .font(.system(size: 40, weight: .bold, design: .rounded).monospacedDigit())
                .foregroundStyle(isLate ? Look.under : .white)
            SetRow(name: "DAY", value: plan.readyAt.formatted(.dateTime.weekday(.wide).day().month(.abbreviated)), fill: Look.raised) {
                plans.move(kind, days: $0, book: book)
            }
            SetRow(name: "TIME", value: Self.clock(plan.readyAt), fill: Look.raised) {
                plans.move(kind, halfHours: $0, book: book)
            }
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .planCard()
    }

    private func steps(_ plan: Plan) -> some View {
        let entries = plan.entries(at: now)
        let next = entries.first { !$0.isBehind }?.step
        return VStack(alignment: .leading, spacing: 0) {
            ForEach(Array(entries.enumerated()), id: \.element.id) { i, entry in
                if i == 0 || !Calendar.current.isDate(entry.at, inSameDayAs: entries[i - 1].at) {
                    Text(entry.at.formatted(.dateTime.weekday(.wide))).font(.footnote).foregroundStyle(Look.dim)
                        .padding(.top, i == 0 ? 0 : 10)
                }
                Button { plans.tick(kind, entry.step) } label: { row(entry, plan, isNext: entry.step == next) }
                    .buttonStyle(.plain)
                    .allowsHitTesting(plan.isOn)
            }
            if !plan.isOn, entries.contains(where: { !$0.isBehind && $0.at < now }) {
                Text("What is red should have begun by now.").font(.footnote).foregroundStyle(Look.dim).padding(.top, 8)
            }
        }
        .planCard()
    }

    private func row(_ entry: PlanEntry, _ plan: Plan, isNext: Bool) -> some View {
        let isPast = !entry.isBehind && !plan.isOn && entry.at < now
        return HStack(spacing: 10) {
            Text(Self.clock(entry.at)).fontWeight(.bold).monospacedDigit()
                .foregroundStyle(isPast ? Look.done : entry.isBehind ? Look.dim : .white)
                .frame(width: 58, alignment: .leading)
            Image(systemName: entry.isBehind ? "checkmark.circle.fill" : isNext ? "circle.fill" : "circle")
                .foregroundStyle(entry.isBehind || isNext ? Look.coffee : Look.ring)
                .accessibilityLabel(entry.isBehind ? "done" : isNext ? "next" : "")
            Text(entry.step.name).fontWeight(isNext ? .bold : .regular)
                .foregroundStyle(entry.isBehind ? Look.dim : .white)
            Spacer()
            Text(length(entry, plan)).font(.subheadline).foregroundStyle(Look.dim)
        }
        .lineLimit(1)
        .minimumScaleFactor(0.7)
        .frame(minHeight: 44)
        .contentShape(Rectangle())
        .accessibilityElement(children: .combine)
    }

    private func length(_ entry: PlanEntry, _ plan: Plan) -> String {
        switch entry.step {
        case .folds: "\(plan.value(.folds)) × \(Kitchen.length(minutes: entry.minutes / plan.value(.folds)))"
        default: entry.minutes == 0 ? "" : Kitchen.length(minutes: entry.minutes)
        }
    }

    /// The times it counts with: as they are usually, until changed.
    @ViewBuilder private func times(_ plan: Plan) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Button { setsTimes.toggle() } label: {
                HStack {
                    Text("Your times").foregroundStyle(.white)
                    Spacer()
                    Text(setsTimes ? "Done" : "Change").fontWeight(.semibold).foregroundStyle(Look.coffee)
                }
                .frame(minHeight: 44)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            if setsTimes {
                ForEach(plan.settings, id: \.self) { step in
                    SetRow(name: Self.setting(step), value: step == .folds ? "\(plan.value(step))" : Kitchen.length(minutes: plan.value(step)),
                           fill: Look.raised) {
                        plans.adjust(kind, step, $0, book: book)
                    }
                }
            }
        }
        .planCard()
    }

    private static func setting(_ step: PlanStep) -> String {
        switch step {
        case .starter: "STARTER"
        case .folds: "FOLDS"
        case .fridge: "IN THE FRIDGE"
        case .dough: "DOUGH RISES"
        case .balls: "BALLS RISE"
        case .oven: "OVEN HEATS"
        case .bake: "BAKES"
        case .cool: "COOLS"
        default: step.name.uppercased()
        }
    }

    static func clock(_ at: Date) -> String { at.formatted(date: .omitted, time: .shortened) }
    static func day(_ at: Date) -> String { at.formatted(.dateTime.weekday(.abbreviated)) }
    /// With the day, if that isn't today.
    static func time(_ at: Date, from now: Date) -> String {
        Calendar.current.isDate(at, inSameDayAs: now) ? clock(at) : "\(day(at)) \(clock(at))"
    }
}

private extension View {
    func planCard() -> some View {
        padding(16)
            .frame(maxWidth: .infinity, alignment: .leading)
            // Else the texts shrink to save height, with room to spare.
            .fixedSize(horizontal: false, vertical: true)
            .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
    }
}
