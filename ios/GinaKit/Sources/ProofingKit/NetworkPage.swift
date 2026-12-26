import Foundation

struct NotFound: Error {}

/// A small server on the home network, found by the kind it says it is, so
/// there is no address to type.
@MainActor final class NetworkPage: NSObject {
    private let type: String
    private let key: String
    private let browser = NetServiceBrowser()
    private var service: NetService? // held while it is looked up
    private var isLooking = false
    /// Kept, so that the app is there at once the next time.
    private var page: URL? { didSet { UserDefaults.standard.set(page, forKey: key) } }
    private let session: URLSession = {
        let how = URLSessionConfiguration.ephemeral
        how.timeoutIntervalForRequest = 4
        how.waitsForConnectivity = false
        return URLSession(configuration: how)
    }()

    /// `type` is also in Info.plist: iOS lets the app look for no other.
    init(type: String, key: String) {
        self.type = type
        self.key = key
        page = UserDefaults.standard.url(forKey: key)
    }

    func get(_ path: String) async throws -> Data {
        let (data, status) = try await send(URLRequest(url: url(path)))
        guard status == 200 else { throw NotFound() }
        return data
    }

    func url(_ path: String) throws -> URL {
        guard let page else {
            look()
            throw NotFound()
        }
        return page.appending(path: path)
    }

    func send(_ request: URLRequest) async throws -> (Data, Int) {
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
        browser.searchForServices(ofType: type, inDomain: "local.")
    }

    private func stopLooking() {
        browser.stop()
        service = nil
        isLooking = false
    }
}

// The browser calls back on the run loop it was started on: the main one.
extension NetworkPage: NetServiceBrowserDelegate, NetServiceDelegate {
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
