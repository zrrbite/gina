import Foundation

/// Where the bakes are kept besides the phone: the kitchen display's page. A
/// stand-in in the tests. Both throw when it can't be reached, or is too old.
@MainActor public protocol BakeShelf: AnyObject {
    func bakes() async throws -> [BakeRecord]
    func keep(_ bakes: [BakeRecord]) async throws
}

/// The bakes and their stars, copied to the kitchen display by themselves, and
/// back from it to a phone that has none: a new one, or the app put on anew.
@MainActor public final class BakeBackup: ObservableObject {
    /// When all the bakes were last there.
    @Published public private(set) var savedAt: Date?
    /// Whether they are there as they are here.
    public var isSaved: Bool { saved == log.bakes }

    private let log: BakeLog
    private let shelf: BakeShelf
    private let store: UserDefaults
    @Published private var saved: [BakeRecord]?
    private var isBusy = false

    /// The bakes that were there last: one of these that the phone hasn't any
    /// more was removed here, and doesn't come back.
    private var known: [String] {
        get { store.stringArray(forKey: "backup.known") ?? [] }
        set { store.set(newValue, forKey: "backup.known") }
    }

    public init(log: BakeLog, shelf: BakeShelf, store: UserDefaults = .standard) {
        self.log = log
        self.shelf = shelf
        self.store = store
        savedAt = store.object(forKey: "backup.at") as? Date
    }

    /// Tried again until it is done; nothing to do when nothing is new.
    public func sync(now: Date = .now) async {
        // Bakes that couldn't be read aren't none.
        guard !isBusy, log.trouble == nil, !isSaved else { return }
        isBusy = true
        defer { isBusy = false }
        do {
            let theirs = try await shelf.bakes()
            guard log.trouble == nil else { return }
            let gone = Set(known)
            log.takeBack(theirs.filter { !gone.contains($0.id.uuidString) })
            let all = log.bakes
            if theirs != all { try await shelf.keep(all) }
            known = all.map(\.id.uuidString)
            (saved, savedAt) = (all, now)
            store.set(now, forKey: "backup.at")
        } catch {} // out of reach: the next time
    }
}
