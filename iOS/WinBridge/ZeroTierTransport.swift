import Foundation
import zt

struct BridgeRequestHeader: Codable {
    let op: String
    let token: String
    var path: String? = nil
    var query: String? = nil
    var name: String? = nil
    var length: Int64 = 0
}

struct BridgeResponseHeader: Codable {
    let status: Int
    let message: String?
    let length: Int64
    let fileName: String?
    let contentType: String?
}

enum BridgeTransportError: LocalizedError {
    case invalidNetworkID
    case zeroTier(String)
    case networkNotReady(String)
    case invalidAddress
    case socket(String)
    case invalidResponse
    case server(Int, String)

    var errorDescription: String? {
        switch self {
        case .invalidNetworkID: return "ZeroTier Network ID must be exactly 16 hexadecimal characters."
        case .zeroTier(let message): return message
        case .networkNotReady(let node): return "ZeroTier network is not ready. If the network is private, authorize iPhone node \(node) in the ZeroTier controller and try again."
        case .invalidAddress: return "Enter the Windows PC ZeroTier IPv4 address."
        case .socket(let message): return message
        case .invalidResponse: return "The Windows companion returned an invalid response."
        case .server(let status, let message): return "Windows error \(status): \(message)"
        }
    }
}

final class EmbeddedZeroTier {
    static let shared = EmbeddedZeroTier()

    private let queue = DispatchQueue(label: "com.winbridge.zerotier", qos: .userInitiated)
    private var initialized = false
    private var started = false
    private var joinedNetwork: UInt64?

    private init() {}

    func start(networkID: String) async throws -> String {
        try await run { try self.startSync(networkID: networkID) }
    }

    func isReady(networkID: String) async throws -> Bool {
        try await run {
            let nwid = try self.parseNetworkID(networkID)
            _ = try self.startSync(networkID: networkID)
            return zts_net_transport_is_ready(nwid) == 1
        }
    }

    func perform(
        networkID: String,
        pcAddress: String,
        request: BridgeRequestHeader,
        uploadURL: URL? = nil,
        downloadURL: URL? = nil
    ) async throws -> (BridgeResponseHeader, Data?) {
        try await run {
            try self.performSync(
                networkID: networkID,
                pcAddress: pcAddress,
                request: request,
                uploadURL: uploadURL,
                downloadURL: downloadURL
            )
        }
    }

    private func run<T>(_ block: @escaping () throws -> T) async throws -> T {
        try await withCheckedThrowingContinuation { continuation in
            queue.async {
                do { continuation.resume(returning: try block()) }
                catch { continuation.resume(throwing: error) }
            }
        }
    }

    private func parseNetworkID(_ text: String) throws -> UInt64 {
        var value = text.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        if value.hasPrefix("0x") { value.removeFirst(2) }
        guard value.count == 16, let nwid = UInt64(value, radix: 16) else {
            throw BridgeTransportError.invalidNetworkID
        }
        return nwid
    }

    private func startSync(networkID: String) throws -> String {
        let nwid = try parseNetworkID(networkID)

        if !initialized {
            let root = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first!
                .appendingPathComponent("WinBridge", isDirectory: true)
                .appendingPathComponent("ZeroTier", isDirectory: true)
            try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
            let initResult = root.path.withCString { zts_init_from_storage($0) }
            guard initResult == ZTS_ERR_OK.rawValue else {
                throw BridgeTransportError.zeroTier("Could not initialize embedded ZeroTier (\(initResult)).")
            }
            _ = zts_init_set_random_port_range(40000, 50000)
            initialized = true
        }

        if !started {
            let result = zts_node_start()
            guard result == ZTS_ERR_OK.rawValue else {
                throw BridgeTransportError.zeroTier("Could not start embedded ZeroTier (\(result)).")
            }
            started = true
            let deadline = Date().addingTimeInterval(30)
            while zts_node_is_online() != 1 && Date() < deadline {
                Thread.sleep(forTimeInterval: 0.1)
            }
            guard zts_node_is_online() == 1 else {
                throw BridgeTransportError.zeroTier("Embedded ZeroTier could not reach the ZeroTier root network.")
            }
        }

        if joinedNetwork != nwid {
            if let previous = joinedNetwork { _ = zts_net_leave(previous) }
            let result = zts_net_join(nwid)
            guard result == ZTS_ERR_OK.rawValue else {
                throw BridgeTransportError.zeroTier("Could not join ZeroTier network (\(result)).")
            }
            joinedNetwork = nwid
        }

        return String(format: "%010llx", zts_node_get_id())
    }

    private func waitUntilReady(networkID: String, timeout: TimeInterval = 15) throws -> UInt64 {
        let nwid = try parseNetworkID(networkID)
        let nodeID = try startSync(networkID: networkID)
        let deadline = Date().addingTimeInterval(timeout)
        while zts_net_transport_is_ready(nwid) != 1 && Date() < deadline {
            Thread.sleep(forTimeInterval: 0.15)
        }
        guard zts_net_transport_is_ready(nwid) == 1 else {
            throw BridgeTransportError.networkNotReady(nodeID)
        }
        return nwid
    }

    private func performSync(
        networkID: String,
        pcAddress: String,
        request: BridgeRequestHeader,
        uploadURL: URL?,
        downloadURL: URL?
    ) throws -> (BridgeResponseHeader, Data?) {
        _ = try waitUntilReady(networkID: networkID)
        let address = pcAddress.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !address.isEmpty else { throw BridgeTransportError.invalidAddress }

        let fd = address.withCString { zts_tcp_client($0, UInt16(45123)) }
        guard fd >= 0 else {
            throw BridgeTransportError.socket("Could not connect to the Windows PC over embedded ZeroTier (\(fd)).")
        }
        defer { _ = zts_close(fd) }

        let header = try JSONEncoder().encode(request)
        try sendFrame(fd: fd, payload: header)

        if let uploadURL {
            let handle = try FileHandle(forReadingFrom: uploadURL)
            defer { try? handle.close() }
            while true {
                let chunk = try handle.read(upToCount: 1024 * 1024) ?? Data()
                if chunk.isEmpty { break }
                try sendData(fd: fd, data: chunk)
            }
        }

        let responseData = try receiveFrame(fd: fd)
        let response = try JSONDecoder().decode(BridgeResponseHeader.self, from: responseData)
        if response.status >= 400 {
            throw BridgeTransportError.server(response.status, response.message ?? "Unknown error")
        }
        guard response.length >= 0 else { throw BridgeTransportError.invalidResponse }

        if let downloadURL {
            FileManager.default.createFile(atPath: downloadURL.path, contents: nil)
            let handle = try FileHandle(forWritingTo: downloadURL)
            defer { try? handle.close() }
            var remaining = response.length
            while remaining > 0 {
                let count = Int(min(Int64(1024 * 1024), remaining))
                let chunk = try receiveExactly(fd: fd, count: count)
                try handle.write(contentsOf: chunk)
                remaining -= Int64(chunk.count)
            }
            return (response, nil)
        }

        if response.length == 0 { return (response, Data()) }
        guard response.length <= Int64(Int.max) else { throw BridgeTransportError.invalidResponse }
        return (response, try receiveExactly(fd: fd, count: Int(response.length)))
    }

    private func sendFrame(fd: Int32, payload: Data) throws {
        guard payload.count > 0 && payload.count <= 1024 * 1024 else {
            throw BridgeTransportError.socket("Invalid WinBridge request header.")
        }
        var length = UInt32(payload.count).bigEndian
        var prefix = Data(bytes: &length, count: 4)
        prefix.append(payload)
        try sendData(fd: fd, data: prefix)
    }

    private func receiveFrame(fd: Int32) throws -> Data {
        let prefix = try receiveExactly(fd: fd, count: 4)
        let bytes = [UInt8](prefix)
        let length = Int(UInt32(bytes[0]) << 24 | UInt32(bytes[1]) << 16 | UInt32(bytes[2]) << 8 | UInt32(bytes[3]))
        guard length > 0 && length <= 1024 * 1024 else { throw BridgeTransportError.invalidResponse }
        return try receiveExactly(fd: fd, count: length)
    }

    private func sendData(fd: Int32, data: Data) throws {
        if data.isEmpty { return }
        try data.withUnsafeBytes { rawBuffer in
            guard let base = rawBuffer.baseAddress else { return }
            var offset = 0
            while offset < data.count {
                let written = Int(zts_write(fd, base.advanced(by: offset), data.count - offset))
                guard written > 0 else {
                    throw BridgeTransportError.socket("ZeroTier socket write failed (\(written)).")
                }
                offset += written
            }
        }
    }

    private func receiveExactly(fd: Int32, count: Int) throws -> Data {
        var output = Data()
        output.reserveCapacity(count)
        while output.count < count {
            let wanted = min(1024 * 1024, count - output.count)
            var buffer = [UInt8](repeating: 0, count: wanted)
            let received = buffer.withUnsafeMutableBytes { rawBuffer -> Int in
                guard let base = rawBuffer.baseAddress else { return -1 }
                return Int(zts_read(fd, base, wanted))
            }
            guard received > 0 else {
                throw BridgeTransportError.socket("ZeroTier socket read failed (\(received)).")
            }
            output.append(contentsOf: buffer.prefix(received))
        }
        return output
    }
}
