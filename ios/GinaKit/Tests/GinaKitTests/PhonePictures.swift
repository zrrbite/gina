import AppKit
import GinaKit
import ProofingKit
import SwiftUI
import Testing

@testable import GinaViews

/// SOURDOUGH through a bake as a picture, to look at without a phone:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheBake
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheBake() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Date(timeIntervalSince1970: 1_798_200_000)
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    /// A bake with these steps started, each at its minute.
    func book(_ steps: [(Int, Double)]) async -> TimerBook {
        let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
        for (step, minute) in steps { await book.startStep(Bake.steps[step], now: at(minute)) }
        return book
    }
    func skipped() async -> TimerBook {
        let fresh = await book([])
        fresh.skipStep(now: at(0))
        return fresh
    }
    let folds: [(Int, Double)] = [(0, 0), (1, 20), (2, 50), (2, 110)]
    // One that is over, with the box warming up through it.
    let over = await book([])
    let bakes = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    over.onBaked = { bakes.add($0) }
    for (step, minute) in [(1, 20.0), (2, 50), (2, 110), (2, 171), (3, 231)] {
        await over.startStep(Bake.steps[step], now: at(minute))
    }
    let bake = try #require(bakes.bakes.first)
    bakes.keep(BoxReadings(low: 25, high: 29, minutes: (20...231).map { minute in
        .init(at: at(Double(minute)), celsius: 27.3 - 4 * exp(-Double(minute - 20) / 30))
    }), for: bake)
    bakes.add(BakeRecord(flourG: 500, waterPct: 75, folds: 4, laps: [
        .init(step: 1, run: TimerRun(title: "FIRST STRETCH", from: at(-4000), to: at(-3970))),
        .init(step: 2, run: TimerRun(title: "COIL FOLD 1", from: at(-3970), to: at(-3910))),
    ], fridgeAt: at(-3700)))
    let none = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    let shots = [
        Shot(name: "Ready", page: SourdoughPage(book: await book([]), bakes: none, now: at(0))),
        Shot(name: "The preferment skipped", page: SourdoughPage(book: await skipped(), bakes: none, now: at(1))),
        Shot(name: "A step runs", page: SourdoughPage(book: await book([(0, 0), (1, 20)]), bakes: none, now: at(31.6))),
        Shot(name: "A fold runs", page: SourdoughPage(book: await book(folds), bakes: none, now: at(126))),
        Shot(name: "Fold again, or the fridge", page: SourdoughPage(book: await book(folds), bakes: none, now: at(171))),
        Shot(name: "Out of turn", page: SourdoughPage(book: await book([(0, 0)]), bakes: none, now: at(7.6), asked: 2)),
        Shot(name: "Out of turn, nothing running", page: SourdoughPage(book: await book([]), bakes: none, now: at(0), asked: 1)),
        Shot(name: "Over", page: SourdoughPage(book: await book([(1, 20), (2, 50), (2, 110), (3, 171)]), bakes: none, now: at(171))),
    ]
    let fed = await book([])
    await fed.start(.starter, from: at(-90), now: at(0))
    let both = await book([(0, 0)])
    await both.start(.starter, from: at(-90), now: at(0))
    let starters = [
        Shot(name: "The starter, to be set", page: SourdoughPage(book: await book([]), bakes: none, now: at(0), asked: nil, setsStarter: true), height: 940),
        Shot(name: "It ferments", page: SourdoughPage(book: fed, bakes: bakes, now: at(0))),
        Shot(name: "Beside a bake", page: SourdoughPage(book: both, bakes: bakes, now: at(7))),
        Shot(name: "It rang", page: SourdoughPage(book: fed, bakes: bakes, now: at(300))),
    ]
    let fine = BoxReadings(low: 25, high: 29, minutes: (-90...300).map { .init(at: at(Double($0)), celsius: 26.4) })
    func atNow(_ minute: Double) -> BoxReadings {
        BoxReadings(low: 25, high: 29, minutes: fine.minutes.filter { $0.at <= at(minute) })
    }
    let itsMark = [ProofingMark(name: "STARTER", from: at(-90), to: at(270), isBeside: true)]
    let alone = [
        Shot(name: "The starter alone", page: SourdoughPage(book: fed, bakes: bakes, now: at(0), box: atNow(0), celsius: 26.4, marks: itsMark)),
        Shot(name: "It rang", page: SourdoughPage(book: fed, bakes: bakes, now: at(300), box: atNow(300), celsius: 26.4, marks: itsMark)),
        Shot(name: "Beside a bake", page: SourdoughPage(book: both, bakes: bakes, now: at(7), box: atNow(7), celsius: 26.4,
                                                       marks: itsMark + [ProofingMark(name: "PREFERMENT", from: at(0), to: at(20))])),
    ]
    let aloneRow = HStack(alignment: .top, spacing: 20) { ForEach(0..<3) { alone[$0] } }
    try draw(aloneRow.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "starterlook.png"))
    let cold = BoxReadings(low: 25, high: 29, minutes: (-90...140).map { .init(at: at(Double($0)), celsius: 22.4) })
    let slow = [
        Shot(name: "A cold box, first stretch", page: SourdoughPage(book: await book([(0, 0), (1, 20)]), bakes: none, now: at(31.6), box: cold, celsius: 22.4)),
        Shot(name: "A cold box, a fold", page: SourdoughPage(book: await book(folds), bakes: none, now: at(126), box: cold, celsius: 22.4)),
        Shot(name: "A cold box, the starter", page: SourdoughPage(book: fed, bakes: bakes, now: at(0), box: cold)),
    ]
    let warm = BoxReadings(low: 25, high: 29, minutes: (-80...290).map { minute in
        .init(at: at(Double(minute)), celsius: 27.3 - 4 * exp(-Double(minute + 80) / 60) + 0.3 * sin(Double(minute) / 25))
    })
    let many: [(Int, Double)] = [(1, 20)] + (0..<5).map { (2, 50 + 60 * Double($0)) }
    func look(_ name: String, _ steps: [(Int, Double)], _ minute: Double, _ celsius: Double, asked: Int? = nil) async -> Shot {
        let book = await book(steps)
        let box = BoxReadings(low: 25, high: 29, minutes: warm.minutes.filter { $0.at <= at(minute) })
        let marks = book.steps.map { ProofingMark(name: $0.title, from: $0.from, to: $0.to) }
        return Shot(name: name, page: SourdoughPage(book: book, bakes: bakes, now: at(minute), box: box, celsius: celsius,
                                                    marks: marks, asked: asked))
    }
    let looks = [
        await look("The preferment, too cold", [(0, 0)], 7, 24.2),
        await look("A fold", folds, 126, 27),
        await look("Fold again, or the fridge", folds, 171, 27),
        await look("Many folds, going back, too warm", many, 290, 29.4, asked: 1),
    ]
    let lookRow = HStack(alignment: .top, spacing: 20) { ForEach(0..<4) { looks[$0] } }
    try draw(lookRow.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "newlook.png"))
    let hot = BoxReadings(low: 25, high: 29, minutes: (-90...140).map { .init(at: at(Double($0)), celsius: 31) })
    let paces = [
        Shot(name: "Cold: later", page: SourdoughPage(book: await book(folds), bakes: none, now: at(136), box: cold, celsius: 22.4)),
        Shot(name: "Warm: sooner", page: SourdoughPage(book: await book(folds), bakes: none, now: at(136), box: hot, celsius: 31)),
    ]
    let paceRow = HStack(alignment: .top, spacing: 20) { ForEach(0..<2) { paces[$0] } }
    try draw(paceRow.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "pace.png"))
    let slowRow = HStack(alignment: .top, spacing: 20) { ForEach(0..<3) { slow[$0] } }
    try draw(slowRow.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "coldbox.png"))
    let row = HStack(alignment: .top, spacing: 20) { ForEach(0..<4) { starters[$0] } }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "starter.png"))
    let plain = await book([])
    await fed.start(.pizza, from: at(-40), now: at(0))
    let pizzas = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<2) { i in
            PizzaPage(book: [plain, fed][i], now: at(0), box: cold).frame(width: 375, height: 1100, alignment: .top).background(Look.paper)
        }
    }
    try draw(pizzas.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "pizza.png"))
    // An earlier bake to compare it with: a warmer box, fewer folds, a gap.
    let before = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    let other = BakeRecord(flourG: 500, waterPct: 78, folds: 2, laps: [
        .init(step: 1, run: TimerRun(title: "FIRST STRETCH", from: at(-4000), to: at(-3970))),
        .init(step: 2, run: TimerRun(title: "COIL FOLD 1", from: at(-3970), to: at(-3910))),
        .init(step: 2, run: TimerRun(title: "COIL FOLD 2", from: at(-3910), to: at(-3835))),
    ], fridgeAt: at(-3835), box: BoxReadings(low: 25, high: 29, minutes: (0...165).filter { !(60...75).contains($0) }.map { minute in
        .init(at: at(Double(minute) - 4000), celsius: 29.6 - 3 * exp(-Double(minute) / 50))
    }), stars: 3)
    before.add(other)
    before.add(try #require(bakes.bakes.first { $0.id == bake.id }))
    before.rate(bake, 5)
    let backup = BakeBackup(log: before, shelf: Shelf(), store: freshStore())
    await backup.sync()
    let compare = HStack(alignment: .top, spacing: 20) {
        BakesPage(log: before, compares: true).list.padding().frame(width: 375, height: 1150, alignment: .top).background(Look.paper)
        BakesPage(log: before, backup: backup).list.padding().frame(width: 375, height: 1150, alignment: .top).background(Look.paper)
    }
    try draw(compare.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "compare.png"))
    let icons = HStack(spacing: 30) {
        Loaf.image.resizable().frame(width: 140, height: 140)
        ForEach(0..<2) { i in
            HStack(spacing: 24) {
                Image(systemName: "timer")
                Loaf.image
                Image(systemName: "thermometer.medium")
            }
            .font(.system(size: 24)).foregroundStyle(i == 0 ? Look.coffee : .white)
        }
    }
    try draw(icons.foregroundStyle(Look.coffee).padding(20).background(Look.paper), to: folder.appending(path: "icons.png"))
    let list = HStack(alignment: .top, spacing: 20) {
        SourdoughPage(book: over, bakes: bakes, now: at(232)).frame(width: 375, height: 1500, alignment: .top)
            .background(Look.paper)
        BakesPage(log: bakes).list.padding().frame(width: 375, height: 1500, alignment: .top).background(Look.paper)
    }
    try draw(list.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "bakes.png"))
    // The width of an iPhone 13 mini.
    let sheet = Grid(horizontalSpacing: 20, verticalSpacing: 20) {
        GridRow { ForEach(0..<4) { shots[$0] } }
        GridRow { ForEach(4..<8) { shots[$0] } }
    }
    .padding(20)
    .background(Color(white: 0.25))
    try draw(sheet, to: folder.appending(path: "sourdough.png"))
}

/// A bake that waits in the fridge, before, during and after:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawThePause
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawThePause() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Date(timeIntervalSince1970: 1_798_200_000)
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    let none = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    func box(_ to: Double) -> BoxReadings {
        BoxReadings(low: 25, high: 29, minutes: (0...Int(to)).map { .init(at: at(Double($0)), celsius: 26.6) })
    }
    func book(paused: Double?, out: Double? = nil, fold: Double? = nil) async -> TimerBook {
        let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
        for (step, minute) in [(1, 0.0), (2, 30), (2, 90)] { await book.startStep(Bake.steps[step], now: at(minute)) }
        if let paused { book.pauseBake(now: at(paused)) }
        if let out { await book.takeOut(now: at(out)) }
        if let fold { await book.startStep(Bake.steps[2], now: at(fold)) }
        return book
    }
    func page(_ name: String, _ book: TimerBook, _ now: Double, asked: Int? = nil) -> Shot {
        Shot(name: name, page: SourdoughPage(book: book, bakes: none, now: at(now), box: box(now), celsius: 26.6, asked: asked), height: 1130)
    }
    let log = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    let ended = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
    ended.onBaked = { log.add($0) }
    for (step, minute) in [(0, 0.0), (1, 20), (3, 60)] { await ended.startStep(Bake.steps[step], now: at(minute)) }
    let measured = await book(paused: 115, out: 840)
    measured.measured(14, now: at(900))
    let shots = [
        page("A fold runs", await book(paused: nil), 115),
        page("Done with the folds?", await book(paused: nil), 115, asked: 3),
        page("It waits, in a fold", await book(paused: 115), 840),
        page("It waits, between two", await book(paused: 150), 840),
        page("Out again, the fold goes on", await book(paused: 115, out: 840), 860),
        page("Out again, the next fold", await book(paused: 150, out: 840), 860),
        page("Measured, and warmer", measured, 905),
        Shot(name: "Not done after all", page: SourdoughPage(book: ended, bakes: log, now: at(80), box: box(80), celsius: 26.6), height: 1130),
    ]
    let row = HStack(alignment: .top, spacing: 20) { ForEach(0..<8) { shots[$0] } }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "pause.png"))
    let entry = DoughCard(book: measured, box: box(905), celsius: 26.6, now: at(905), measured: 14.5)
        .padding().frame(width: 375).background(Look.paper)
    try draw(entry, to: folder.appending(path: "measure.png"))
}

/// How far the bulk is, through a bake:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheBulk
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheBulk() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Calendar.current.date(bySettingHour: 12, minute: 0, second: 0, of: Date(timeIntervalSince1970: 1_798_200_000))!
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    let none = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    func box(_ to: Double, coldFrom: Double = .infinity) -> BoxReadings {
        BoxReadings(low: 25, high: 29, minutes: (0..<Int(to)).map { .init(at: at(Double($0)), celsius: Double($0) < coldFrom ? 26.8 : 23.4) })
    }
    /// So many folds begun, and the jar read at these minutes.
    func book(_ folds: Int, jars: [(Double, Int)] = []) async -> TimerBook {
        let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
        for (step, minute) in ([(0, 0.0), (1, 20)] + (0..<folds).map { (2, 50 + 60 * Double($0)) }) {
            await book.startStep(Bake.steps[step], now: at(minute))
        }
        for (minute, risen) in jars {
            for _ in 0..<100 where (book.freshJar(at: at(minute))?.risen ?? 0) < risen { book.adjustJar(1, box: nil, now: at(minute)) }
        }
        return book
    }
    func page(_ name: String, _ book: TimerBook, _ now: Double, coldFrom: Double = .infinity) -> Shot {
        Shot(name: name, page: SourdoughPage(book: book, bakes: none, now: at(now), box: box(now, coldFrom: coldFrom),
                                             celsius: now > coldFrom ? 23.4 : 26.8), height: 880)
    }
    let read = await book(4, jars: [(230, 12)])
    let shots = [
        page("In every bake", await book(2), 155),
        page("The box got cold", await book(2), 155, coldFrom: 95),
        page("Between folds, not read", await book(3), 230),
        page("The jar is read", await book(3, jars: [(230, 12)]), 230.5),
        page("The next fold", read, 245),
        page("About ready", await book(4, jars: [(230, 12), (290, 28)]), 303),
    ]
    let row = HStack(alignment: .top, spacing: 20) { ForEach(0..<6) { shots[$0] } }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "bulk.png"))
    let card = BulkCard(book: read, bulk: try #require(read.bulk(at: at(260), box: nil)), box: nil, now: at(260), offersJar: true,
                        showsJar: true, showsAim: true)
        .padding().frame(width: 375).background(Look.paper)
    try draw(card, to: folder.appending(path: "bulkcard.png"))
}

/// A bake that is over, with a night in the fridge and the jar read, and one without either:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawAWholeBake
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawAWholeBake() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Calendar.current.date(bySettingHour: 22, minute: 26, second: 0, of: Date(timeIntervalSince1970: 1_798_200_000))!
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    func box(_ minutes: Range<Int>) -> BoxReadings {
        BoxReadings(low: 25, high: 29, minutes: minutes.map { .init(at: at(Double($0)), celsius: 26.8 + 0.6 * sin(Double($0) / 25)) })
    }
    /// One pause, two of them, or none.
    func baked(_ pauses: Int, box isKnown: Bool = true) async throws -> BakeLog {
        let log = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
        let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
        book.onBaked = { log.add($0) }
        for (step, minute) in [(0, 0.0), (1, 31)] { await book.startStep(Bake.steps[step], now: at(minute)) }
        var fold = 61.0
        if pauses > 0 {
            book.pauseBake(now: at(161))
            await book.takeOut(now: at(690))
            book.measured(13, now: at(750))
            fold = 870
        }
        /// Until its timer rings.
        func ring() { fold += Double(book.timers.first?.minutes ?? 60) }
        for i in 0..<(pauses > 0 ? 2 : 3) {
            await book.startStep(Bake.steps[2], now: at(fold))
            if pauses > 1, i == 1 {
                book.pauseBake(now: at(fold + 30))
                fold += 330
                await book.takeOut(now: at(fold))
            }
            ring()
        }
        let jarAt = at(fold - 40)
        book.adjustJar(-1, box: nil, now: jarAt)
        while let risen = book.freshJar(at: jarAt)?.risen, risen > 24 { book.adjustJar(-1, box: nil, now: jarAt) }
        await book.startStep(Bake.steps[3], now: at(fold))
        if isKnown {
            let bake = try #require(log.bakes.first)
            let all = box(0..<Int(fold)).minutes.filter { minute in !(bake.pauses ?? []).contains { $0.contains(minute.at) } }
            log.keep(BoxReadings(low: 25, high: 29, minutes: all), for: bake)
        }
        return log
    }
    let logs = [try await baked(1), try await baked(2), try await baked(0), try await baked(1, box: false)]
    let names = ["A night in the fridge", "Two pauses", "No pause", "The box wasn't reached"]
    let row = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<4) { i in
            VStack(spacing: 8) {
                BakesPage(log: logs[i]).list.padding().frame(width: 375, height: 1150, alignment: .top)
                    .background(Look.paper, in: RoundedRectangle(cornerRadius: 30))
                Text(names[i]).foregroundStyle(.white)
            }
        }
    }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "whole.png"))
}

/// A dough after its bulk: in the fridge, beside a new bake, in the oven, and baked in BAKES:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawAfterTheFridge
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawAfterTheFridge() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Calendar.current.date(bySettingHour: 11, minute: 40, second: 0, of: Date(timeIntervalSince1970: 1_798_200_000))!
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    /// The rolls into the fridge at 15.50, and by then: a focaccia begun, the rolls
    /// moved on so many times, the focaccia in the fridge too.
    func page(now: Double, focaccia: Bool = false, rolls moves: [Double] = [], both: Bool = false) async throws -> (SourdoughPage, BakeLog) {
        let log = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
        let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
        book.onBaked = { log.add($0) }
        for (step, minute) in [(1, 0.0), (2, 30), (2, 90), (2, 150), (3, 250)] { await book.startStep(Bake.steps[step], now: at(minute)) }
        let rolls = try #require(log.bakes.first)
        if focaccia {
            book.newBake(now: at(285))
            book.bake.adjustFlour(1)
            for (step, minute) in [(1, 290.0), (2, 320)] { await book.startStep(Bake.steps[step], now: at(minute)) }
            if both { await book.startStep(Bake.steps[3], now: at(560)) }
        }
        for minute in moves { log.moveOn(rolls, now: at(minute)) }
        if focaccia { log.name(rolls, "Rolls") }
        if both, let other = log.bakes.first(where: { $0.id != rolls.id }) { log.name(other, "Focaccia") }
        return (SourdoughPage(book: book, bakes: log, now: at(now)), log)
    }
    let pages = [try await page(now: 262), try await page(now: 345, focaccia: true),
                 try await page(now: 1290, focaccia: true, rolls: [1235], both: true),
                 try await page(now: 1310, focaccia: true, rolls: [1235, 1282], both: true),
                 try await page(now: 1330, focaccia: true, rolls: [1235, 1282, 1317], both: true),
                 try await page(now: 1330, rolls: [1235, 1282, 1317])] // the rolls alone, for BAKES
    let names = ["Into the fridge", "A new bake beside it", "Out, and the next waits", "In the oven", "Baked", "In BAKES"]
    let row = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<6) { i in
            VStack(spacing: 8) {
                Group {
                    if i < 5 { pages[i].0 } else { BakesPage(log: pages[5].1).list.padding() }
                }
                .frame(width: 375, height: 812, alignment: .top)
                .background(Look.paper, in: RoundedRectangle(cornerRadius: 30))
                .clipShape(RoundedRectangle(cornerRadius: 30))
                Text(names[i]).foregroundStyle(.white)
            }
        }
    }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "after.png"))
}

/// The doughs by where they are: NOW with a focaccia in bulk and the starter's timer, WAITING with the
/// rolls in the fridge and a plan, BAKES, and NOW with nothing in hand and with a new bread:
///
///     GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheStages
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheStages() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Calendar.current.date(bySettingHour: 11, minute: 40, second: 0, of: Date(timeIntervalSince1970: 1_798_200_000))!
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    let its = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let log = BakeLog(folder: its)
    let book = TimerBook(folder: its, alarms: Quiet())
    let plans = PlanBook(folder: its, reminders: Silent())
    book.onBaked = { log.add($0) }
    // An earlier bread, baked; the rolls into the fridge at 15.50; then a focaccia, with the starter fed beside it.
    for (step, minute) in [(1, -2900.0), (2, -2870), (2, -2810), (3, -2700)] { await book.startStep(Bake.steps[step], now: at(minute)) }
    let bread = try #require(log.bakes.first)
    for minute in [-1800.0, -1750, -1710] { log.moveOn(bread, now: at(minute)) }
    log.rate(bread, 4)
    book.newBake(now: at(-1700))
    for (step, minute) in [(1, 0.0), (2, 30), (2, 90), (2, 150), (3, 250)] { await book.startStep(Bake.steps[step], now: at(minute)) }
    if let rolls = log.bakes.first(where: { $0.id != bread.id }) { log.name(rolls, "Rolls") }
    book.newBake(now: at(285))
    for (step, minute) in [(1, 290.0), (2, 320), (2, 380)] { await book.startStep(Bake.steps[step], now: at(minute)) }
    await book.start(.starter, from: at(330), now: at(330))
    plans.open(.pizza, book: book, now: at(400))
    plans.start(.pizza, book: book, now: at(400))
    let now = at(405)
    let box = BoxReadings(low: 25, high: 28, minutes: (290...405).map { .init(at: at(Double($0)), celsius: 26.8 - 2 * exp(-Double($0 - 290) / 20)) })
    let fresh = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
    let none = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    func top(_ stage: DoughStage, _ waiting: Int) -> some View {
        HStack(spacing: 10) {
            StageSwitch(stage: .constant(stage), waiting: waiting)
            Image(systemName: "plus").font(.title3.weight(.bold)).foregroundStyle(Look.coffee)
                .frame(width: 46, height: 46).background(Look.card, in: Circle())
        }
        .padding([.horizontal, .top])
    }
    let pages: [AnyView] = [
        AnyView(VStack(spacing: 0) {
            top(.now, 2)
            SourdoughPage(book: book, bakes: log, now: now, box: box, celsius: 26.8, asked: nil, isSetting: false)
        }),
        AnyView(VStack(spacing: 0) {
            top(.waiting, 2)
            WaitingPage(book: book, bakes: log, plans: plans, now: now, box: box, celsius: 26.8, onNow: {}, onPlan: { _ in })
        }),
        AnyView(VStack(spacing: 0) {
            top(.bakes, 2)
            BakesPage(log: log, isSheet: false).list.padding()
        }),
        AnyView(VStack(spacing: 0) {
            top(.now, 0)
            SourdoughPage(book: fresh, bakes: none, now: now, box: box, celsius: 26.8, asked: nil, isSetting: false)
        }),
        AnyView(VStack(spacing: 0) {
            top(.now, 0)
            SourdoughPage(book: fresh, bakes: none, now: now, box: box, celsius: 26.8, asked: nil, isSetting: true, onClose: {})
        }),
    ]
    let names = ["Now: a focaccia in bulk", "Waiting: the rolls, and a plan", "Bakes", "Now: nothing in hand", "+ Bread"]
    // The line is the foot of an iPhone 13 mini's page, over the tabs.
    let row = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<5) { i in
            VStack(spacing: 8) {
                pages[i].frame(width: 375, height: 900, alignment: .top)
                    .background(Look.paper, in: RoundedRectangle(cornerRadius: 30))
                    .clipShape(RoundedRectangle(cornerRadius: 30))
                    .overlay(alignment: .top) { Rectangle().fill(Look.done).frame(height: 1).offset(y: 679) }
                Text(names[i]).foregroundStyle(.white)
            }
        }
    }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "stages.png"))
}

/// A plan, before it is on, under way and late, with its times, and a pizza's.
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawThePlans() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let now = Calendar.current.date(bySettingHour: 8, minute: 30, second: 0, of: Date(timeIntervalSince1970: 1_798_200_000))!
    func fresh() -> (TimerBook, PlanBook) {
        let its = URL.temporaryDirectory.appending(path: UUID().uuidString)
        return (TimerBook(folder: its, alarms: Quiet()), PlanBook(folder: its, reminders: Silent()))
    }
    let (book, plans) = fresh()
    plans.open(.bread, book: book, now: now)
    plans.open(.pizza, book: book, now: now)
    let (lateBook, late) = fresh()
    late.open(.bread, book: lateBook, now: now)
    late.start(.bread, book: lateBook, now: now)
    await lateBook.start(.starter, from: now.addingTimeInterval(5400), now: now.addingTimeInterval(5400))
    late.follow(lateBook, now: now.addingTimeInterval(5400))
    let pages = [
        PlanPage(kind: .bread, plans: plans, book: book, now: now),
        PlanPage(kind: .bread, plans: late, book: lateBook, now: now.addingTimeInterval(7200)),
        PlanPage(kind: .bread, plans: plans, book: book, now: now, setsTimes: true),
        PlanPage(kind: .pizza, plans: plans, book: book, now: now),
    ]
    let row = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<4) { pages[$0].page.padding().frame(width: 375, height: 1250, alignment: .top).background(Look.paper) }
    }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "plans.png"))
    let buttons = HStack(alignment: .top, spacing: 20) {
        SourdoughPage(book: lateBook, bakes: BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString)),
                      now: now.addingTimeInterval(7200), plans: late)
            .frame(width: 375, height: 1100, alignment: .top).background(Look.paper)
        PizzaPage(book: book, now: now, plans: plans).frame(width: 375, height: 1100, alignment: .top).background(Look.paper)
    }
    try draw(buttons.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "planbutton.png"))
}

/// The three tabs, as they are used most.
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheTabs() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Date(timeIntervalSince1970: 1_798_200_000)
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    func fresh() -> TimerBook { TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet()) }
    let its = URL.temporaryDirectory.appending(path: UUID().uuidString)
    let plans = PlanBook(folder: its, reminders: Silent())
    let bakes = BakeLog(folder: its)
    bakes.add(BakeRecord(flourG: 500, waterPct: 75, folds: 4, laps: [], fridgeAt: at(-3700)))
    let bread = fresh()
    for (step, minute) in [(0, 0.0), (1, 20), (2, 50), (2, 110)] { await bread.startStep(Bake.steps[step], now: at(minute)) }
    let box = BoxReadings(low: 25, high: 29, minutes: (0...126).map { .init(at: at(Double($0)), celsius: 27 - exp(-Double($0) / 30)) })
    let marks = bread.steps.map { ProofingMark(name: $0.title, from: $0.from, to: $0.to) }
    let rising = fresh()
    await rising.start(.pizza, from: at(80), now: at(126))
    let timers = fresh()
    for (title, minutes) in [("Eggs", 7), ("Rice", 12)] {
        _ = await timers.start(title: title, minutes: minutes, now: at(100))
        timers.remove(try #require(timers.timers.first))
    }
    _ = await timers.start(title: "Pizza", minutes: 20, now: at(113))
    let store = freshStore()
    let coffee = Coffee(link: NoScale(), store: store), display = KitchenDisplay(link: NetworkDisplay(), store: store)
    let feel = PourFeel(coffee: coffee, display: display) { _, _ in }
    display.isOn = true
    let pages: [AnyView] = [
        AnyView(CoffeePage(coffee: coffee, log: BrewLog(folder: its), display: display, feel: feel)),
        AnyView(TimersPage(book: timers, display: display, now: at(126))),
        AnyView(VStack(spacing: 0) {
            StageSwitch(stage: .constant(.now), waiting: 0).padding([.horizontal, .top])
            SourdoughPage(book: bread, bakes: bakes, now: at(126), box: box, celsius: 27, marks: marks, plans: plans)
        }),
        AnyView(VStack(spacing: 0) {
            StageSwitch(stage: .constant(.now), waiting: 0).padding([.horizontal, .top])
            SourdoughPage(book: fresh(), bakes: bakes, now: at(126), box: box, celsius: 23.4, plans: plans)
        }),
        AnyView(VStack(spacing: 0) {
            StageSwitch(stage: .constant(.now), waiting: 0).padding([.horizontal, .top])
            PizzaPage(book: fresh(), now: at(126), box: box, celsius: 27, plans: plans)
        }),
        AnyView(VStack(spacing: 0) {
            StageSwitch(stage: .constant(.now), waiting: 0).padding([.horizontal, .top])
            PizzaPage(book: rising, now: at(126), box: box, celsius: 27,
                      marks: [ProofingMark(name: "PIZZA RISE", from: at(80), to: at(200))], plans: plans)
        }),
    ]
    // The line is the foot of an iPhone 13 mini's page, over the tabs.
    let row = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<6) { i in
            pages[i].frame(width: 375, height: 900, alignment: .top).background(Look.paper)
                .overlay(alignment: .top) { Rectangle().fill(.white.opacity(0.3)).frame(height: 1).offset(y: 679) }
        }
    }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "tabs.png"))
}

/// A levain with a stop on its way, and the buttons that change a running timer.
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheRoute() async throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let start = Date(timeIntervalSince1970: 1_798_200_000)
    func at(_ minutes: Double) -> Date { start.addingTimeInterval(minutes * 60) }
    func levain(_ stops: [Stop]) -> TimerBook {
        let book = TimerBook(folder: .temporaryDirectory.appending(path: UUID().uuidString), alarms: Quiet())
        for _ in 0..<12 { book.adjust(.starter, -1) } // 3 h
        book.setStops(stops, of: .starter)
        return book
    }
    let feed = [Stop(action: "FEED", minutes: 240)]
    let toSet = levain(feed)
    let running = levain(feed), late = levain(feed), plain = levain([]), bread = levain(feed)
    for book in [running, late, plain, bread] { await book.start(.starter, from: at(0), now: at(0)) }
    let past = levain(feed)
    await past.start(.starter, from: at(0), now: at(0))
    await past.arrive(.starter, now: at(200))
    await bread.startStep(Bake.steps[2], now: at(80))
    _ = await plain.start(title: "Rice", minutes: 20, now: at(100))
    let bakes = BakeLog(folder: .temporaryDirectory.appending(path: UUID().uuidString))
    let display = KitchenDisplay(link: NetworkDisplay(), store: freshStore())
    func card(_ book: TimerBook, _ now: Double, isOpen: Bool = false) -> AnyView {
        AnyView(LooseCard(.starter, book: book, now: at(now), isOpen: .constant(isOpen), isLarge: true).padding())
    }
    let pages: [(String, AnyView)] = [
        ("To be set", card(toSet, 0, isOpen: true)), ("Under way", card(running, 108)), ("It rang, 20 min ago", card(late, 200)),
        ("After the stop", card(past, 260)), ("Beside a bread", AnyView(SourdoughPage(book: bread, bakes: bakes, now: at(108)))),
        ("Timers", AnyView(TimersPage(book: plain, display: display, now: at(108)))),
    ]
    let row = HStack(alignment: .top, spacing: 20) {
        ForEach(0..<6) { i in
            VStack {
                pages[i].1.frame(width: 375, height: 900, alignment: .top).background(Look.paper)
                    .overlay(alignment: .top) { Rectangle().fill(.white.opacity(0.3)).frame(height: 1).offset(y: 679) }
                Text(pages[i].0).foregroundStyle(.white)
            }
        }
    }
    try draw(row.padding(20).background(Color(white: 0.25)), to: folder.appending(path: "route.png"))
}

private final class Silent: Reminders {
    func set(_ reminders: [Reminder]) async throws {}
}

@MainActor private func draw(_ view: some View, to file: URL) throws {
    let renderer = ImageRenderer(content: view.environment(\.colorScheme, .dark))
    renderer.scale = 2
    let image = try #require(renderer.cgImage)
    let png = try #require(NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:]))
    try png.write(to: file)
}

private struct Shot: View {
    let name: String
    let page: SourdoughPage
    var height: CGFloat = 920

    var body: some View {
        VStack(spacing: 8) {
            page.frame(width: 375, height: height, alignment: .top)
                .background(Look.paper, in: RoundedRectangle(cornerRadius: 30))
            Text(name).foregroundStyle(.white)
        }
    }
}

@MainActor private final class Quiet: Alarms {
    func ring(_ id: UUID, title: String, at date: Date) async throws {}
    func cancel(_ id: UUID) {}
}
