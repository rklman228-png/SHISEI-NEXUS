import SwiftUI
import Foundation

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
    let modifiedUnixMs: Int64
    let `extension`: String
    let hidden: Bool

    var id: String { path }
    var modified: Date { Date(timeIntervalSince1970: Double(modifiedUnixMs) / 1000.0) }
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

private struct PingReply: Codable { let ok: Bool; let machine: String }
private struct RenameReply: Codable { let path: String }
private struct DeleteReply: Codable { let ok: Bool }

@MainActor
final class ExplorerStore: ObservableObject {
    @Published var networkID: String = UserDefaults.standard.string(forKey: "networkID") ?? ""
    @Published var pcAddress: String = UserDefaults.standard.string(forKey: "pcAddress") ?? ""
    @Published var token: String = UserDefaults.standard.string(forKey: "token") ?? ""
    @Published var localNodeID: String = ""
    @Published var connectionStatus: String = "Not connected"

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

    private let transport = EmbeddedZeroTier.shared
    private let decoder = JSONDecoder()

    var hasNetworkID: Bool { !networkID.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }
    var hasPCPairing: Bool {
        !pcAddress.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty &&
        !token.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
    }

    func saveConnection() {
        networkID = normalizeNetworkID(networkID)
        pcAddress = pcAddress.trimmingCharacters(in: .whitespacesAndNewlines)
        token = token.trimmingCharacters(in: .whitespacesAndNewlines)
        UserDefaults.standard.set(networkID, forKey: "networkID")
        UserDefaults.standard.set(pcAddress, forKey: "pcAddress")
        UserDefaults.standard.set(token, forKey: "token")
    }

    func prepareZeroTier() async {
        guard hasNetworkID else {
            connectionStatus = "Enter a ZeroTier Network ID"
            return
        }
        connectionStatus = "Starting embedded ZeroTier…"
        do {
            localNodeID = try await transport.start(networkID: networkID)
            connectionStatus = "ZeroTier node \(localNodeID) started"
        } catch {
            setError(error)
            connectionStatus = "ZeroTier start failed"
        }
    }

    func connectAndLoad() async {
        await prepareZeroTier()
        guard hasNetworkID, hasPCPairing else { return }
        await loadDrives()
    }

    func testConnection() async {
        saveConnection()
        guard hasNetworkID, hasPCPairing else {
            errorMessage = "Enter the Network ID, Windows ZeroTier IPv4 address, and WinBridge access token."
            return
        }
        isLoading = true
        connectionStatus = "Connecting to Windows…"
        defer { isLoading = false }
        do {
            localNodeID = try await transport.start(networkID: networkID)
            let reply: PingReply = try await requestJSON(BridgeRequestHeader(op: "ping", token: token))
            connectionStatus = reply.ok ? "Connected to \(reply.machine) via embedded ZeroTier" : "Connection failed"
        } catch {
            setError(error)
            connectionStatus = "Connection failed"
        }
    }

    func loadDrives() async {
        guard hasNetworkID, hasPCPairing else { return }
        isLoading = true
        errorMessage = nil
        defer { isLoading = false }
        do {
            localNodeID = try await transport.start(networkID: networkID)
            drives = try await requestJSON(BridgeRequestHeader(op: "drives", token: token))
            currentPath = ""
            parentPath = nil
            items = []
            connectionStatus = "Connected via embedded ZeroTier"
            syncActiveTab(title: "This PC", path: "")
        } catch {
            setError(error)
            connectionStatus = "Not connected"
        }
    }

    func open(_ path: String) async {
        guard !path.isEmpty else { await loadDrives(); return }
        isLoading = true
        errorMessage = nil
        defer { isLoading = false }
        do {
            let listing: DirectoryListing = try await requestJSON(
                BridgeRequestHeader(op: "list", token: token, path: path)
            )
            currentPath = listing.path
            parentPath = listing.parent
            items = listing.items.sorted {
                if $0.isDirectory != $1.isDirectory { return $0.isDirectory && !$1.isDirectory }
                return $0.name.localizedStandardCompare($1.name) == .orderedAscending
            }
            let title = URL(fileURLWithPath: listing.path).lastPathComponent
            syncActiveTab(title: title.isEmpty ? listing.path : title, path: listing.path)
        } catch { setError(error) }
    }

    func search() async {
        let query = searchText.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !currentPath.isEmpty, !query.isEmpty else { return }
        isLoading = true
        defer { isLoading = false }
        do {
            let result: [RemoteItem] = try await requestJSON(
                BridgeRequestHeader(op: "search", token: token, path: currentPath, query: query)
            )
            items = result.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
        } catch { setError(error) }
    }

    func download(_ item: RemoteItem) async -> URL? {
        guard !item.isDirectory else { return nil }
        do {
            let directory = FileManager.default.temporaryDirectory.appendingPathComponent("WinBridge", isDirectory: true)
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
            let destination = directory.appendingPathComponent(UUID().uuidString + "-" + item.name)
            _ = try await transport.perform(
                networkID: networkID,
                pcAddress: pcAddress,
                request: BridgeRequestHeader(op: "download", token: token, path: item.path),
                downloadURL: destination
            )
            return destination
        } catch {
            setError(error)
            return nil
        }
    }

    func upload(urls: [URL]) async {
        guard !currentPath.isEmpty else { return }
        isLoading = true
        defer { isLoading = false }
        for url in urls {
            let scoped = url.startAccessingSecurityScopedResource()
            defer { if scoped { url.stopAccessingSecurityScopedResource() } }
            do {
                let values = try url.resourceValues(forKeys: [.fileSizeKey])
                let length = Int64(values.fileSize ?? 0)
                _ = try await transport.perform(
                    networkID: networkID,
                    pcAddress: pcAddress,
                    request: BridgeRequestHeader(
                        op: "upload",
                        token: token,
                        path: currentPath,
                        name: url.lastPathComponent,
                        length: length
                    ),
                    uploadURL: url
                )
            } catch { setError(error); break }
        }
        await open(currentPath)
    }

    func createFolder(named name: String) async {
        guard !currentPath.isEmpty else { return }
        do {
            let _: RemoteItem = try await requestJSON(
                BridgeRequestHeader(op: "folder", token: token, path: currentPath, name: name)
            )
            await open(currentPath)
        } catch { setError(error) }
    }

    func rename(_ item: RemoteItem, to name: String) async {
        do {
            let _: RenameReply = try await requestJSON(
                BridgeRequestHeader(op: "rename", token: token, path: item.path, name: name)
            )
            await open(currentPath)
        } catch { setError(error) }
    }

    func delete(_ item: RemoteItem) async {
        do {
            let _: DeleteReply = try await requestJSON(
                BridgeRequestHeader(op: "delete", token: token, path: item.path)
            )
            await open(currentPath)
        } catch { setError(error) }
    }

    func newTab(path: String = "") {
        tabs.append(ExplorerTab(title: path.isEmpty ? "This PC" : URL(fileURLWithPath: path).lastPathComponent, path: path))
        activeTab = tabs.count - 1
        Task { path.isEmpty ? await loadDrives() : await open(path) }
    }

    func closeTab(_ index: Int) {
        guard tabs.count > 1, tabs.indices.contains(index) else { return }
        tabs.remove(at: index)
        activeTab = min(activeTab, tabs.count - 1)
        let path = tabs[activeTab].path
        Task { path.isEmpty ? await loadDrives() : await open(path) }
    }

    func activateTab(_ index: Int) {
        guard tabs.indices.contains(index) else { return }
        activeTab = index
        let path = tabs[index].path
        Task { path.isEmpty ? await loadDrives() : await open(path) }
    }

    private func requestJSON<T: Decodable>(_ request: BridgeRequestHeader, as type: T.Type = T.self) async throws -> T {
        let (_, body) = try await transport.perform(
            networkID: networkID,
            pcAddress: pcAddress,
            request: request
        )
        guard let body else { throw BridgeTransportError.invalidResponse }
        return try decoder.decode(T.self, from: body)
    }

    private func normalizeNetworkID(_ value: String) -> String {
        var result = value.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        if result.hasPrefix("0x") { result.removeFirst(2) }
        return result
    }

    private func syncActiveTab(title: String, path: String) {
        guard tabs.indices.contains(activeTab) else { return }
        tabs[activeTab] = ExplorerTab(title: title, path: path)
    }

    private func setError(_ error: Error) {
        errorMessage = error.localizedDescription
    }
}

struct ExplorerTab: Identifiable, Hashable {
    let id = UUID()
    var title: String
    var path: String
}
