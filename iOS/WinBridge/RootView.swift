import SwiftUI
import UniformTypeIdentifiers
import UIKit

struct RootView: View {
    @EnvironmentObject var store: ExplorerStore
    @State private var showSettings = false
    @State private var showImporter = false
    @State private var showNewFolder = false
    @State private var newFolderName = "New folder"
    @State private var shareURL: URL?

    var body: some View {
        NavigationSplitView {
            SidebarView(showSettings: $showSettings)
        } detail: {
            VStack(spacing: 0) {
                TabStrip()
                ExplorerToolbar(showImporter: $showImporter, showNewFolder: $showNewFolder, showSettings: $showSettings)
                AddressBar()
                Divider()
                ExplorerContent(shareURL: $shareURL)
            }
            .background(Color(uiColor: .systemBackground))
        }
        .task {
            if !store.hasNetworkID || !store.hasPCPairing {
                if store.hasNetworkID { await store.prepareZeroTier() }
                showSettings = true
            } else {
                await store.connectAndLoad()
            }
        }
        .sheet(isPresented: $showSettings) { SettingsView() }
        .fileImporter(isPresented: $showImporter, allowedContentTypes: [.item], allowsMultipleSelection: true) { result in
            if case let .success(urls) = result { Task { await store.upload(urls: urls) } }
        }
        .alert("Create folder", isPresented: $showNewFolder) {
            TextField("Folder name", text: $newFolderName)
            Button("Create") { Task { await store.createFolder(named: newFolderName) } }
            Button("Cancel", role: .cancel) {}
        }
        .sheet(item: Binding(get: { shareURL.map(ShareFile.init) }, set: { if $0 == nil { shareURL = nil } })) { wrapper in
            ShareSheet(items: [wrapper.url])
        }
        .alert("WinBridge", isPresented: Binding(get: { store.errorMessage != nil }, set: { if !$0 { store.errorMessage = nil } })) {
            Button("OK") { store.errorMessage = nil }
        } message: {
            Text(store.errorMessage ?? "")
        }
    }
}

struct SidebarView: View {
    @EnvironmentObject var store: ExplorerStore
    @Binding var showSettings: Bool

    var body: some View {
        List {
            Section("Home") {
                Button { Task { await store.loadDrives() } } label: {
                    Label("This PC", systemImage: "desktopcomputer")
                }
                .buttonStyle(.plain)
            }

            Section("Drives") {
                ForEach(store.drives) { drive in
                    Button {
                        Task { await store.open(drive.name) }
                    } label: {
                        Label(drive.label.isEmpty ? drive.name : "\(drive.label) (\(drive.name))", systemImage: "internaldrive")
                    }
                    .buttonStyle(.plain)
                }
            }

            Section("Connection") {
                HStack(spacing: 8) {
                    Circle()
                        .fill(store.connectionStatus.hasPrefix("Connected") ? Color.green : Color.orange)
                        .frame(width: 8, height: 8)
                    Text(store.connectionStatus)
                        .font(.caption)
                        .lineLimit(2)
                }
                Button { showSettings = true } label: {
                    Label("Connection settings", systemImage: "gearshape")
                }
            }
        }
        .navigationTitle("File Explorer")
    }
}

struct TabStrip: View {
    @EnvironmentObject var store: ExplorerStore

    var body: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 2) {
                ForEach(Array(store.tabs.enumerated()), id: \.element.id) { index, tab in
                    HStack(spacing: 8) {
                        Image(systemName: tab.path.isEmpty ? "desktopcomputer" : "folder")
                        Text(tab.title).lineLimit(1)
                        if store.tabs.count > 1 {
                            Button { store.closeTab(index) } label: {
                                Image(systemName: "xmark").font(.caption)
                            }
                            .buttonStyle(.plain)
                        }
                    }
                    .padding(.horizontal, 12)
                    .padding(.vertical, 9)
                    .background(index == store.activeTab ? Color(uiColor: .secondarySystemBackground) : Color.clear)
                    .clipShape(RoundedRectangle(cornerRadius: 7, style: .continuous))
                    .onTapGesture { store.activateTab(index) }
                }
                Button { store.newTab() } label: { Image(systemName: "plus").padding(9) }
                    .buttonStyle(.plain)
            }
            .padding(.horizontal, 8)
            .padding(.top, 5)
        }
        .background(Color(uiColor: .systemGroupedBackground))
    }
}

struct ExplorerToolbar: View {
    @EnvironmentObject var store: ExplorerStore
    @Binding var showImporter: Bool
    @Binding var showNewFolder: Bool
    @Binding var showSettings: Bool

    var body: some View {
        HStack(spacing: 16) {
            Button {
                if let parent = store.parentPath { Task { await store.open(parent) } }
                else { Task { await store.loadDrives() } }
            } label: { Image(systemName: "arrow.left") }
            .disabled(store.currentPath.isEmpty)

            Button {
                if let parent = store.parentPath { Task { await store.open(parent) } }
            } label: { Image(systemName: "arrow.up") }
            .disabled(store.currentPath.isEmpty || store.parentPath == nil)

            Button {
                Task { store.currentPath.isEmpty ? await store.loadDrives() : await store.open(store.currentPath) }
            } label: { Image(systemName: "arrow.clockwise") }

            Divider().frame(height: 24)

            Button { showImporter = true } label: { Label("Upload", systemImage: "square.and.arrow.up") }
                .disabled(store.currentPath.isEmpty)
            Button { showNewFolder = true } label: { Label("New", systemImage: "folder.badge.plus") }
                .disabled(store.currentPath.isEmpty)

            Spacer()
            if store.isLoading { ProgressView().controlSize(.small) }
            Button { showSettings = true } label: { Image(systemName: "ellipsis") }
        }
        .buttonStyle(.plain)
        .padding(.horizontal, 14)
        .padding(.vertical, 10)
    }
}

struct AddressBar: View {
    @EnvironmentObject var store: ExplorerStore
    @State private var address = ""

    var body: some View {
        HStack(spacing: 10) {
            HStack {
                Image(systemName: store.currentPath.isEmpty ? "desktopcomputer" : "folder")
                TextField("This PC", text: $address)
                    .textInputAutocapitalization(.never)
                    .autocorrectionDisabled()
                    .onSubmit {
                        let value = address.trimmingCharacters(in: .whitespacesAndNewlines)
                        Task { value.isEmpty ? await store.loadDrives() : await store.open(value) }
                    }
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 8)
            .background(Color(uiColor: .secondarySystemBackground))
            .clipShape(RoundedRectangle(cornerRadius: 6))

            HStack {
                Image(systemName: "magnifyingglass")
                TextField("Search", text: $store.searchText)
                    .onSubmit { Task { await store.search() } }
            }
            .frame(maxWidth: 260)
            .padding(.horizontal, 10)
            .padding(.vertical, 8)
            .background(Color(uiColor: .secondarySystemBackground))
            .clipShape(RoundedRectangle(cornerRadius: 6))
        }
        .padding(.horizontal, 12)
        .padding(.bottom, 10)
        .onAppear { address = store.currentPath }
        .onChange(of: store.currentPath) { _, newValue in address = newValue }
    }
}

struct ExplorerContent: View {
    @EnvironmentObject var store: ExplorerStore
    @Binding var shareURL: URL?
    @State private var renameItem: RemoteItem?
    @State private var renameText = ""

    var body: some View {
        Group {
            if store.currentPath.isEmpty {
                DriveGrid()
            } else {
                ScrollView([.horizontal, .vertical]) {
                    LazyVStack(spacing: 0) {
                        DetailsHeader()
                        Divider()
                        ForEach(store.items) { item in
                            DetailRow(item: item)
                                .contentShape(Rectangle())
                                .onTapGesture(count: 2) { open(item) }
                                .contextMenu {
                                    Button("Open") { open(item) }
                                    if !item.isDirectory {
                                        Button("Download / Share") { download(item) }
                                    }
                                    Button("Rename") {
                                        renameItem = item
                                        renameText = item.name
                                    }
                                    Divider()
                                    Button("Delete", role: .destructive) {
                                        Task { await store.delete(item) }
                                    }
                                }
                            Divider()
                        }
                    }
                    .frame(minWidth: 760, alignment: .topLeading)
                }
            }
        }
        .alert("Rename", isPresented: Binding(get: { renameItem != nil }, set: { if !$0 { renameItem = nil } })) {
            TextField("Name", text: $renameText)
            Button("Rename") {
                if let item = renameItem { Task { await store.rename(item, to: renameText) } }
                renameItem = nil
            }
            Button("Cancel", role: .cancel) { renameItem = nil }
        }
    }

    @ViewBuilder
    private func DetailRow(item: RemoteItem) -> some View {
        HStack(spacing: 10) {
            HStack(spacing: 9) {
                Image(systemName: icon(for: item))
                    .foregroundStyle(item.isDirectory ? .yellow : .blue)
                    .frame(width: 22)
                Text(item.name).lineLimit(1)
            }
            .frame(width: 340, alignment: .leading)

            Text(item.modified.formatted(date: .numeric, time: .shortened))
                .font(.caption)
                .frame(width: 165, alignment: .leading)

            Text(item.isDirectory ? "File folder" : (item.extension.isEmpty ? "File" : item.extension.uppercased()))
                .font(.caption)
                .frame(width: 110, alignment: .leading)

            Text(item.isDirectory ? "" : ByteCountFormatter.string(fromByteCount: item.size ?? 0, countStyle: .file))
                .font(.caption)
                .frame(width: 105, alignment: .trailing)
        }
        .padding(.horizontal, 10)
        .frame(height: 38)
    }

    private func open(_ item: RemoteItem) {
        if item.isDirectory { Task { await store.open(item.path) } }
        else { download(item) }
    }

    private func download(_ item: RemoteItem) {
        Task { if let url = await store.download(item) { shareURL = url } }
    }

    private func icon(for item: RemoteItem) -> String {
        if item.isDirectory { return "folder.fill" }
        switch item.extension.lowercased() {
        case ".jpg", ".jpeg", ".png", ".heic", ".webp": return "photo"
        case ".mp4", ".mov", ".mkv", ".avi": return "film"
        case ".mp3", ".wav", ".flac", ".m4a": return "music.note"
        case ".zip", ".7z", ".rar", ".tar": return "archivebox"
        case ".pdf": return "doc.richtext"
        case ".exe", ".msi": return "shippingbox"
        default: return "doc"
        }
    }
}

private struct DetailsHeader: View {
    var body: some View {
        HStack(spacing: 10) {
            Text("Name").frame(width: 340, alignment: .leading)
            Text("Date modified").frame(width: 165, alignment: .leading)
            Text("Type").frame(width: 110, alignment: .leading)
            Text("Size").frame(width: 105, alignment: .trailing)
        }
        .font(.caption)
        .foregroundStyle(.secondary)
        .padding(.horizontal, 10)
        .frame(height: 32)
    }
}

struct DriveGrid: View {
    @EnvironmentObject var store: ExplorerStore
    private let columns = [GridItem(.adaptive(minimum: 250), spacing: 12)]

    var body: some View {
        ScrollView {
            LazyVGrid(columns: columns, spacing: 12) {
                ForEach(store.drives) { drive in
                    Button { Task { await store.open(drive.name) } } label: {
                        HStack(spacing: 14) {
                            Image(systemName: "internaldrive.fill").font(.system(size: 34))
                            VStack(alignment: .leading, spacing: 7) {
                                Text(drive.label.isEmpty ? drive.name : "\(drive.label) (\(drive.name))")
                                    .fontWeight(.medium)
                                ProgressView(value: Double(drive.total - drive.free), total: max(Double(drive.total), 1))
                                Text("\(ByteCountFormatter.string(fromByteCount: drive.free, countStyle: .file)) free of \(ByteCountFormatter.string(fromByteCount: drive.total, countStyle: .file))")
                                    .font(.caption)
                                    .foregroundStyle(.secondary)
                            }
                        }
                        .padding(14)
                        .background(Color(uiColor: .secondarySystemBackground))
                        .clipShape(RoundedRectangle(cornerRadius: 9))
                    }
                    .buttonStyle(.plain)
                }
            }
            .padding(18)
        }
    }
}

struct SettingsView: View {
    @EnvironmentObject var store: ExplorerStore
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            Form {
                Section("Embedded ZeroTier") {
                    TextField("Network ID (16 hex characters)", text: $store.networkID)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                    if !store.localNodeID.isEmpty {
                        HStack {
                            VStack(alignment: .leading, spacing: 3) {
                                Text("iPhone node ID").font(.caption).foregroundStyle(.secondary)
                                Text(store.localNodeID).font(.system(.body, design: .monospaced))
                            }
                            Spacer()
                            Button("Copy") { UIPasteboard.general.string = store.localNodeID }
                        }
                    }
                    Text("ZeroTier is built into WinBridge. You do not need the separate ZeroTier One app. On a private network, authorize this iPhone node ID and the Windows node ID once.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }

                Section("Windows PC") {
                    TextField("Windows ZeroTier IPv4", text: $store.pcAddress)
                        .textInputAutocapitalization(.never)
                        .keyboardType(.numbersAndPunctuation)
                        .autocorrectionDisabled()
                    SecureField("WinBridge access token", text: $store.token)
                    Text("Double-click the WinBridge tray icon on Windows to open pairing.txt. Copy the PC ZeroTier IPv4 and access token from there.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }

                Section("Status") {
                    Text(store.connectionStatus)
                    Button("Start ZeroTier / show my node ID") {
                        store.saveConnection()
                        Task { await store.prepareZeroTier() }
                    }
                    Button("Test connection to PC") {
                        Task { await store.testConnection() }
                    }
                    .disabled(!store.hasNetworkID || !store.hasPCPairing)
                }
            }
            .navigationTitle("Connection")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Close") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Save") {
                        store.saveConnection()
                        dismiss()
                        Task { await store.connectAndLoad() }
                    }
                }
            }
        }
    }
}

struct ShareFile: Identifiable {
    let id = UUID()
    let url: URL
}

struct ShareSheet: UIViewControllerRepresentable {
    let items: [Any]
    func makeUIViewController(context: Context) -> UIActivityViewController {
        UIActivityViewController(activityItems: items, applicationActivities: nil)
    }
    func updateUIViewController(_ uiViewController: UIActivityViewController, context: Context) {}
}
