import Foundation
import Testing

@testable import GinaKit

@MainActor final class Shelf: BakeShelf {
    var kept: [BakeRecord] = []
    var isThere = true
    var posts = 0
    /// While the list is on its way there.
    var onKeep: (() -> Void)?

    func bakes() async throws -> [BakeRecord] {
        guard isThere else { throw URLError(.timedOut) }
        // As it comes back from the display.
        return try JSONDecoder().decode([BakeRecord].self, from: JSONEncoder().encode(kept))
    }

    func keep(_ bakes: [BakeRecord]) async throws {
        guard isThere else { throw URLError(.timedOut) }
        (kept, posts) = (bakes, posts + 1)
        onKeep?()
    }
}

func freshStore() -> UserDefaults { UserDefaults(suiteName: "gina-\(UUID().uuidString)")! }
private func freshLog() -> URL { FileManager.default.temporaryDirectory.appending(path: "gina-\(UUID().uuidString)") }
private func bake(_ day: Double) -> BakeRecord {
    BakeRecord(flourG: 500, waterPct: 75, folds: 3, laps: [], fridgeAt: Date(timeIntervalSince1970: day * 86400 + 0.123456))
}

@MainActor @Test func bakesAndStarsAreCopiedToTheKitchen() async {
    let log = BakeLog(folder: freshLog()), shelf = Shelf()
    let backup = BakeBackup(log: log, shelf: shelf, store: freshStore())
    log.add(bake(1))
    shelf.isThere = false
    await backup.sync()
    #expect(!backup.isSaved && shelf.posts == 0)
    shelf.isThere = true
    await backup.sync()
    #expect(backup.isSaved && shelf.kept == log.bakes && shelf.posts == 1)
    await backup.sync() // nothing new
    #expect(shelf.posts == 1)
    log.rate(log.bakes[0], 4)
    #expect(!backup.isSaved)
    await backup.sync()
    #expect(shelf.kept[0].stars == 4 && shelf.posts == 2)
    // Rated again while the list was on its way: that isn't there yet.
    log.rate(log.bakes[0], 5)
    shelf.onKeep = { log.rate(log.bakes[0], 3) }
    await backup.sync()
    #expect(!backup.isSaved && shelf.kept[0].stars == 5)
    shelf.onKeep = nil
    await backup.sync()
    #expect(backup.isSaved && shelf.kept[0].stars == 3)
}

@MainActor @Test func aNewPhoneGetsTheBakesBack() async {
    let shelf = Shelf(), old = BakeLog(folder: freshLog())
    old.add(bake(1))
    old.add(bake(2))
    old.rate(old.bakes[0], 5)
    await BakeBackup(log: old, shelf: shelf, store: freshStore()).sync()

    let folder = freshLog(), log = BakeLog(folder: folder)
    log.add(bake(3)) // baked before the display was found
    await BakeBackup(log: log, shelf: shelf, store: freshStore()).sync()
    #expect(log.bakes.count == 3 && Array(log.bakes.dropFirst()) == old.bakes && shelf.kept == log.bakes)
    #expect(BakeLog(folder: folder).bakes == log.bakes)
}

@MainActor @Test func aRemovedBakeStaysRemoved() async {
    let shelf = Shelf(), log = BakeLog(folder: freshLog()), store = freshStore()
    log.add(bake(1))
    log.add(bake(2))
    await BakeBackup(log: log, shelf: shelf, store: store).sync()
    log.remove(log.bakes[0])
    await BakeBackup(log: log, shelf: shelf, store: store).sync() // the app was started again
    #expect(log.bakes.count == 1 && shelf.kept == log.bakes)
}

@MainActor @Test func bakesThatCantBeReadDontEmptyTheCopy() async throws {
    let folder = freshLog(), shelf = Shelf()
    shelf.kept = [bake(1)]
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    try Data("{".utf8).write(to: folder.appending(path: "bakes.json"))
    await BakeBackup(log: BakeLog(folder: folder), shelf: shelf, store: freshStore()).sync()
    #expect(shelf.kept.count == 1 && shelf.posts == 0)
}
