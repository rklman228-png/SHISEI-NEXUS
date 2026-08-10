import SwiftUI
import UniformTypeIdentifiers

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
                ToolbarView(showImporter: $showImporter, showNewFolder: $showNewFolder)
                AddressBar()
                Divider()
                ExplorerContent(shareURL: $shareURL)
            }
            .background(Color(uiColor: .systemBackground))
        }
        .task {
            if store.isConfigured { await store.loadDrives() }
            else { showSettings = true }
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
        } message: { Text(store.errorMessage ?? "") }
    }
}

struct SidebarView: View {
    @EnvironmentObject var store: ExplorerStore
    @Binding var showSettings: Bool

    var body: some View {
        List {
            Section("Home") {
                Label("This PC", systemImage: "desktopcomputer")
                    .contentShape(Rectangle())
                    .onTapGesture { Task { await store.loadDrives() } }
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
            Section {
                Button { showSettings = true } label: { Label("Connection", systemImage: "network") }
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
                            Button { store.closeTab(index) } label: { Image(systemName: "xmark").font(.caption) }
                                .buttonStyle(.plain)
                        }
                    }
                    .padding(.horizontal, 12).padding(.vertical, 9)
                    .background(index == store.activeTab ? Color(uiColor: .secondarySystemBackground) : Color.clear)
                    .clipShape(RoundedRectangle(cornerRadius: 7, style: .continuous))
                    .onTapGesture { store.activateTab(index) }
                }
                Button { store.newTab() } label: { Image(systemName: "plus").padding(9) }
            }
            .padding(.horizontal, 8).padding(.top, 5)
        }
        .background(Color(uiColor: .systemGroupedBackground))
    }
}

struct ToolbarView: View {
    @EnvironmentObject var store: ExplorerStore
    @Binding var showImporter: Bool
    @Binding var showNewFolder: Bool

    var body: some View {
        HStack(spacing: 16) {
            Button { if let p = store.parentPath { Task { await store.open(p) } } } label: { Image(systemName: "arrow.left") }
                .disabled(store.currentPath.isEmpty || store.parentPath == nil)
            Button { if let p = store.parentPath { Task { await store.open(p) } } } label: { Image(systemName: "arrow.up") }
                .disabled(store.currentPath.isEmpty || store.parentPath == nil)
            Divider().frame(height: 24)
            Button { showImporter = true } label: { Label("Upload", systemImage: "square.and.arrow.up") }
                .disabled(store.currentPath.isEmpty)
            Button { showNewFolder = true } label: { Label("New", systemImage: "folder.badge.plus") }
                .disabled(store.currentPath.isEmpty)
            Spacer()
            if store.isLoading { ProgressView().controlSize(.small) }
        }
        .buttonStyle(.plain)
        .padding(.horizontal, 14).padding(.vertical, 10)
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
                    .onSubmit { Task { await store.open(address) } }
            }
            .padding(.horizontal, 10).padding(.vertical, 8)
            .background(Color(uiColor: .secondarySystemBackground))
            .clipShape(RoundedRectangle(cornerRadius: 6))

            HStack {
                Image(systemName: "magnifyingglass")
                TextField("Search", text: $store.searchText)
                    .onSubmit { Task { await store.search() } }
            }
            .frame(maxWidth: 260)
            .padding(.horizontal, 10).padding(.vertical, 8)
            .background(Color(uiColor: .secondarySystemBackground))
            .clipShape(RoundedRectangle(cornerRadius: 6))
        }
        .padding(.horizontal, 12).padding(.bottom, 10)
        .onAppear { address = store.currentPath }
        .onChange(of: store.currentPath) { _, new in address = new }
    }
}

struct ExplorerContent: View {
    @EnvironmentObject var store: ExplorerStore
    @Binding var shareURL: URL?

    var body: some View {
        if store.currentPath.isEmpty {
            DriveGrid()
        } else {
            List {
                HStack {
                    Text("Name").frame(maxWidth: .infinity, alignment: .leading)
                    Text("Date modified").frame(width: 150, alignment: .leading)
                    Text("Type").frame(width: 90, alignment: .leading)
                    Text("Size").frame(width: 90, alignment: .trailing)
                }
                .font(.caption).foregroundStyle(.secondary)

                ForEach(store.items) { item in
                    HStack(spacing: 10) {
                        Image(systemName: icon(for: item)).foregroundStyle(item.isDirectory ? .yellow : .blue)
                        Text(item.name).lineLimit(1).frame(maxWidth: .infinity, alignment: .leading)
                        Text(item.modified.formatted(date: .numeric, time: .shortened)).font(.caption).frame(width: 150, alignment: .leading)
                        Text(item.isDirectory ? "File folder" : (item.extension.isEmpty ? "File" : item.extension.uppercased())).font(.caption).frame(width: 90, alignment: .leading)
                        Text(item.isDirectory ? "" : ByteCountFormatter.string(fromByteCount: item.size ?? 0, countStyle: .file)).font(.caption).frame(width: 90, alignment: .trailing)
                    }
                    .contentShape(Rectangle())
                    .onTapGesture(count: 2) { open(item) }
                    .contextMenu {
                        Button("Open") { open(item) }
                        if !item.isDirectory { Button("Download / Share") { download(item) } }
                        Button("Delete", role: .destructive) { Task { await store.delete(item) } }
                    }
                }
            }
            .listStyle(.plain)
        }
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
        case ".mp4", ".mov", ".mkv": return "film"
        case ".mp3", ".wav", ".flac": return "music.note"
        case ".zip", ".7z", ".rar": return "archivebox"
        case ".pdf": return "doc.richtext"
        default: return "doc"
        }
    }
}

struct DriveGrid: View {
    @EnvironmentObject var store: ExplorerStore
    let columns = [GridItem(.adaptive(minimum: 250), spacing: 12)]

    var body: some View {
        ScrollView {
            LazyVGrid(columns: columns, spacing: 12) {
                ForEach(store.drives) { d in
                    Button { Task { await store.open(d.name) } } label: {
                        HStack(spacing: 14) {
                            Image(systemName: "internaldrive.fill").font(.system(size: 34))
                            VStack(alignment: .leading, spacing: 7) {
                                Text(d.label.isEmpty ? d.name : "\(d.label) (\(d.name))").fontWeight(.medium)
                                ProgressView(value: Double(d.total - d.free), total: Double(d.total))
                                Text("\(ByteCountFormatter.string(fromByteCount: d.free, countStyle: .file)) free of \(ByteCountFormatter.string(fromByteCount: d.total, countStyle: .file))")
                                    .font(.caption).foregroundStyle(.secondary)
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
    @Environment(\.dismiss) var dismiss
    @State private var isTesting = false
    @State private var testResult: String?

    var body: some View {
        NavigationStack {
            Form {
                Section("ZeroTier connection") {
                    TextField("PC ZeroTier IP", text: $store.serverURL)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                        .keyboardType(.URL)
                    SecureField("Access token", text: $store.token)

                    Text("Run WinBridge.exe on the PC. On first launch it opens pairing.txt. Copy the Server address and Access token from that file. The iPhone and PC must be joined to the same ZeroTier network.")
                        .font(.caption)
                        .foregroundStyle(.secondary)

                    Button {
                        store.saveConnection()
                        isTesting = true
                        testResult = nil
                        Task {
                            let ok = await store.testConnection()
                            testResult = ok ? "Connected to PC" : "Connection failed"
                            isTesting = false
                        }
                    } label: {
                        HStack {
                            Label("Test connection", systemImage: "antenna.radiowaves.left.and.right")
                            Spacer()
                            if isTesting { ProgressView().controlSize(.small) }
                        }
                    }
                    .disabled(store.serverURL.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)

                    if let testResult {
                        Text(testResult)
                            .font(.caption)
                            .foregroundStyle(testResult == "Connected to PC" ? .green : .red)
                    }
                }

                Section("How it works") {
                    Text("Browsing loads only names, paths, dates, types and sizes from the PC. Files themselves are not copied to the iPhone until you explicitly download them. Upload works the same way in reverse.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }
            }
            .navigationTitle("Connection")
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button("Save") {
                        store.saveConnection()
                        dismiss()
                        Task { await store.loadDrives() }
                    }
                    .disabled(!store.isConfigured)
                }
            }
        }
    }
}

struct ShareFile: Identifiable { let id = UUID(); let url: URL }

struct ShareSheet: UIViewControllerRepresentable {
    let items: [Any]
    func makeUIViewController(context: Context) -> UIActivityViewController { UIActivityViewController(activityItems: items, applicationActivities: nil) }
    func updateUIViewController(_ uiViewController: UIActivityViewController, context: Context) {}
}
