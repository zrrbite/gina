import Foundation

/// The kitchen display's page (tools/timer_page.py), found on the home
/// network by the name it gives itself there, so there is no address to type.
@MainActor public final class NetworkDisplay: NSObject, DisplayLink, BakeShelf, DoughBoard {
    private struct BrewPage: Decodable { let brew: KitchenBrew? }
    private struct NotFound: Error {}

    private static let type = "_gina-timers._tcp."
    private let browser = NetServiceBrowser()
    private var service: NetService? // held while it is looked up
    private var isLooking = false
    /// Kept, so that the app is at the display at once when the watch or Siri
    /// starts it in the background, where it hasn't long.
    private var page = UserDefaults.standard.url(forKey: "display.page") {
        didSet { UserDefaults.standard.set(page, forKey: "display.page") }
    }
    private let session: URLSession = {
        let how = URLSessionConfiguration.ephemeral
        how.timeoutIntervalForRequest = 4
        how.waitsForConnectivity = false
        return URLSession(configuration: how)
    }()

    public func page() async throws -> DisplayPage {
        try await JSONDecoder().decode(DisplayPage.self, from: send(URLRequest(url: url("timers.json"))).0)
    }

    public func brews() async throws -> String {
        let (data, status) = try await send(URLRequest(url: url("brews.csv")))
        guard status == 200 else { throw NotFound() } // an older page
        return String(decoding: data, as: UTF8.self)
    }

    public func brew() async throws -> KitchenBrew? {
        let (data, status) = try await send(URLRequest(url: url("brew.json")))
        guard status == 200 else { throw NotFound() } // an older page
        return try JSONDecoder().decode(BrewPage.self, from: data).brew
    }

    public func ask(_ request: DisplayRequest) async throws -> DisplayAnswer {
        let path = request.kind == .start ? "timers" : "timers/\(request.kind.rawValue)"
        var post = URLRequest(url: try url(path))
        post.httpMethod = "POST"
        post.setValue("application/json", forHTTPHeaderField: "Content-Type")
        post.setValue("1", forHTTPHeaderField: "X-Gina")
        post.httpBody = try JSONEncoder().encode(request)
        switch try await send(post).1 {
        case 202: return .taken
        case 409: return .full
        case 400: return .refused
        // An older page that takes nothing, or one in trouble: later, maybe.
        default: throw NotFound()
        }
    }

    public func bakes() async throws -> [BakeRecord] {
        let (data, status) = try await send(URLRequest(url: url("bakes.json")))
        guard status == 200 else { throw NotFound() } // an older page
        return try JSONDecoder().decode([BakeRecord].self, from: data)
    }

    public func keep(_ bakes: [BakeRecord]) async throws {
        var post = URLRequest(url: try url("bakes.json"))
        post.httpMethod = "POST"
        post.setValue("application/json", forHTTPHeaderField: "Content-Type")
        post.setValue("1", forHTTPHeaderField: "X-Gina")
        post.httpBody = try JSONEncoder().encode(bakes)
        guard try await send(post).1 == 204 else { throw NotFound() }
    }

    public func tell(_ now: DoughNow) async throws {
        var post = URLRequest(url: try url("now.json"))
        post.httpMethod = "POST"
        post.setValue("application/json", forHTTPHeaderField: "Content-Type")
        post.setValue("1", forHTTPHeaderField: "X-Gina")
        post.httpBody = try JSONEncoder().encode(now)
        guard try await send(post).1 == 204 else { throw NotFound() } // an older page
    }

    private func url(_ path: String) throws -> URL {
        guard let page else {
            look()
            throw NotFound()
        }
        return page.appending(path: path)
    }

    private func send(_ request: URLRequest) async throws -> (Data, Int) {
        do {
            let (data, answer) = try await session.data(for: request)
            return (data, (answer as? HTTPURLResponse)?.statusCode ?? 0)
        } catch {
            // It may have moved; unless it was this app that stopped asking.
            if !Task.isCancelled { page = nil }
            throw error
        }
    }

    private func look() {
        guard !isLooking else { return }
        isLooking = true
        browser.delegate = self
        browser.searchForServices(ofType: Self.type, inDomain: "local.")
    }

    private func stopLooking() {
        browser.stop()
        service = nil
        isLooking = false
    }
}

// The browser calls back on the run loop it was started on: the main one.
extension NetworkDisplay: NetServiceBrowserDelegate, NetServiceDelegate {
    nonisolated public func netServiceBrowser(_ browser: NetServiceBrowser, didFind found: NetService,
                                              moreComing: Bool) {
        MainActor.assumeIsolated {
            guard service == nil else { return }
            service = found
            found.delegate = self
            found.resolve(withTimeout: 5)
        }
    }

    nonisolated public func netServiceBrowser(_ browser: NetServiceBrowser, didNotSearch why: [String: NSNumber]) {
        MainActor.assumeIsolated { stopLooking() }
    }

    nonisolated public func netServiceDidResolveAddress(_ found: NetService) {
        MainActor.assumeIsolated {
            if let host = found.hostName {
                var url = URLComponents()
                url.scheme = "http"
                url.host = host.hasSuffix(".") ? String(host.dropLast()) : host
                url.port = found.port
                page = url.url
            }
            stopLooking()
        }
    }

    nonisolated public func netService(_ found: NetService, didNotResolve why: [String: NSNumber]) {
        MainActor.assumeIsolated { stopLooking() }
    }
}
