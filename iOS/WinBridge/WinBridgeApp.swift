import SwiftUI

@main
struct WinBridgeApp: App {
    @StateObject private var store = ExplorerStore()

    var body: some Scene {
        WindowGroup {
            RootView()
                .environmentObject(store)
        }
    }
}

struct RemoteItem: Codable, Identifiable, Hashable {
    let name: String
    let path: String
    let isDirectory: Bool
    let size: Int64?
    let modified: Date
    let `extension`: String
    let hidden: Bool
    var id: String { path }
}

struct DirectoryListing: Codable {
    let path: String
    let parent: String?
    let items: [RemoteItem]
}

struct DriveInfo: Codable, Identifiable, Hashable {
    let name: String
    let label: String
    let type: String
    let total: Int64
    let free: Int64
    var id: String { name }
}

@MainActor
final class ExplorerStore: ObservableObject {
    @Published var serverURL: String = UserDefaults.standard.string(forKey: "serverURL") ?? ""
    @Published var token: String = UserDefaults.standard.string(forKey: "token") ?? ""
    @Published var currentPath: String = ""
    @Published var parentPath: String?
    @Published var items: [RemoteItem] = []
    @Published var drives: [DriveInfo] = []
    @Published var selection: RemoteItem?
    @Published var searchText = ""
    @Published var isLoading = false
    @Published var errorMessage: String?
    @Published var tabs: [ExplorerTab] = [ExplorerTab(title: "This PC", path: "")]
    @Published var activeTab = 0

    var isConfigured: Bool {
        !serverURL.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty &&
        !token.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
    }

    private let session: URLSession = {
        let config = URLSessionConfiguration.default
        config.timeoutIntervalForRequest = 60
        config.timeoutIntervalForResource = 60 * 60
        return URLSession(configuration: config)
    }()

    private let decoder: JSONDecoder = {
        let d = JSONDecoder()
        d.dateDecodingStrategy = .iso8601
        return d
    }()

    func saveConnection() {
        serverURL = normalizedServerURL(serverURL)
        token = token.trimmingCharacters(in: .whitespacesAndNewlines)
        UserDefaults.standard.set(serverURL, forKey: "serverURL")
        UserDefaults.standard.set(token, forKey: "token")
    }

    func testConnection() async -> Bool {
        do {
            let req = try request("/health")
            let (_, response) = try await session.data(for: req)
            try validate(response)
            return true
        } catch {
            errorMessage = error.localizedDescription
            return false
        }
    }

    func request(_ path: String, method: String = "GET", query: [URLQueryItem] = [], body: Data? = nil, contentType: String? = nil) throws -> URLRequest {
        let base = normalizedServerURL(serverURL)
        guard !base.isEmpty, var comps = URLComponents(string: base + path) else { throw URLError(.badURL) }
        if !query.isEmpty { comps.queryItems = query }
        guard let url = comps.url else { throw URLError(.badURL) }
        var req = URLRequest(url: url)
        req.httpMethod = method
        req.setValue("Bearer \(token)", forHTTPHeaderField: "Authorization")
        if let contentType { req.setValue(contentType, forHTTPHeaderField: "Content-Type") }
        req.httpBody = body
        return req
    }

    func loadDrives() async {
        guard isConfigured else { return }
        isLoading = true
        errorMessage = nil
        defer { isLoading = false }
        do {
            let (data, response) = try await session.data(for: request("/api/drives"))
            try validate(response)
            drives = try decoder.decode([DriveInfo].self, from: data)
            currentPath = ""
            items = []
            syncActiveTab(title: "This PC", path: "")
        } catch { errorMessage = error.localizedDescription }
    }

    func open(_ path: String) async {
        guard !path.isEmpty else { await loadDrives(); return }
        isLoading = true
        errorMessage = nil
        defer { isLoading = false }
        do {
            let req = try request("/api/list", query: [URLQueryItem(name: "path", value: path)])
            let (data, response) = try await session.data(for: req)
            try validate(response)
            let listing = try decoder.decode(DirectoryListing.self, from: data)
            currentPath = listing.path
            parentPath = listing.parent
            items = listing.items.sorted {
                if $0.isDirectory != $1.isDirectory { return $0.isDirectory && !$1.isDirectory }
                return $0.name.localizedStandardCompare($1.name) == .orderedAscending
            }
            syncActiveTab(title: URL(fileURLWithPath: listing.path).lastPathComponent.isEmpty ? listing.path : URL(fileURLWithPath: listing.path).lastPathComponent, path: listing.path)
        } catch { errorMessage = error.localizedDescription }
    }

    func search() async {
        guard !currentPath.isEmpty, !searchText.trimmingCharacters(in: .whitespaces).isEmpty else { return }
        isLoading = true
        defer { isLoading = false }
        do {
            let req = try request("/api/search", query: [URLQueryItem(name: "path", value: currentPath), URLQueryItem(name: "q", value: searchText)])
            let (data, response) = try await session.data(for: req)
            try validate(response)
            items = try decoder.decode([RemoteItem].self, from: data)
        } catch { errorMessage = error.localizedDescription }
    }

    func download(_ item: RemoteItem) async -> URL? {
        guard !item.isDirectory else { return nil }
        do {
            let req = try request("/api/download", query: [URLQueryItem(name: "path", value: item.path)])
            let (temp, response) = try await session.download(for: req)
            try validate(response)
            let dst = FileManager.default.temporaryDirectory.appendingPathComponent(item.name)
            try? FileManager.default.removeItem(at: dst)
            try FileManager.default.moveItem(at: temp, to: dst)
            return dst
        } catch { errorMessage = error.localizedDescription; return nil }
    }

    func upload(urls: [URL]) async {
        guard !currentPath.isEmpty else { return }
        for url in urls {
            do {
                let scoped = url.startAccessingSecurityScopedResource()
                defer { if scoped { url.stopAccessingSecurityScopedResource() } }
                let boundary = "Boundary-\(UUID().uuidString)"
                var body = Data()
                body.append("--\(boundary)\r\n".data(using: .utf8)!)
                body.append("Content-Disposition: form-data; name=\"file\"; filename=\"\(url.lastPathComponent)\"\r\n".data(using: .utf8)!)
                body.append("Content-Type: application/octet-stream\r\n\r\n".data(using: .utf8)!)
                body.append(try Data(contentsOf: url))
                body.append("\r\n--\(boundary)--\r\n".data(using: .utf8)!)
                let req = try request("/api/upload", method: "POST", query: [URLQueryItem(name: "path", value: currentPath)], body: body, contentType: "multipart/form-data; boundary=\(boundary)")
                let (_, response) = try await session.data(for: req)
                try validate(response)
            } catch { errorMessage = error.localizedDescription }
        }
        await open(currentPath)
    }

    func createFolder(named name: String) async {
        guard !currentPath.isEmpty else { return }
        do {
            let data = try JSONEncoder().encode(["parent": currentPath, "name": name])
            let req = try request("/api/folder", method: "POST", body: data, contentType: "application/json")
            let (_, response) = try await session.data(for: req)
            try validate(response)
            await open(currentPath)
        } catch { errorMessage = error.localizedDescription }
    }

    func delete(_ item: RemoteItem) async {
        do {
            let req = try request("/api/item", method: "DELETE", query: [URLQueryItem(name: "path", value: item.path)])
            let (_, response) = try await session.data(for: req)
            try validate(response)
            await open(currentPath)
        } catch { errorMessage = error.localizedDescription }
    }

    func newTab(path: String = "") {
        tabs.append(ExplorerTab(title: path.isEmpty ? "This PC" : URL(fileURLWithPath: path).lastPathComponent, path: path))
        activeTab = tabs.count - 1
        Task { path.isEmpty ? await loadDrives() : await open(path) }
    }

    func closeTab(_ index: Int) {
        guard tabs.count > 1 else { return }
        tabs.remove(at: index)
        activeTab = min(activeTab, tabs.count - 1)
        let p = tabs[activeTab].path
        Task { p.isEmpty ? await loadDrives() : await open(p) }
    }

    func activateTab(_ index: Int) {
        activeTab = index
        let p = tabs[index].path
        Task { p.isEmpty ? await loadDrives() : await open(p) }
    }

    private func normalizedServerURL(_ raw: String) -> String {
        var value = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !value.isEmpty else { return "" }
        while value.hasSuffix("/") { value.removeLast() }
        if !value.contains("://") { value = "http://" + value }
        guard var comps = URLComponents(string: value) else { return value }
        if comps.port == nil { comps.port = 45123 }
        comps.path = ""
        comps.query = nil
        comps.fragment = nil
        return comps.string?.trimmingCharacters(in: CharacterSet(charactersIn: "/")) ?? value
    }

    private func syncActiveTab(title: String, path: String) {
        guard tabs.indices.contains(activeTab) else { return }
        tabs[activeTab] = ExplorerTab(title: title, path: path)
    }

    private func validate(_ response: URLResponse) throws {
        guard let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode) else { throw URLError(.badServerResponse) }
    }
}

struct ExplorerTab: Identifiable, Hashable {
    let id = UUID()
    var title: String
    var path: String
}
