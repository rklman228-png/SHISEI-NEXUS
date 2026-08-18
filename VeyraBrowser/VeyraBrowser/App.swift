import SwiftUI
@preconcurrency import WebKit
import UIKit

// MARK: - Search

enum SearchEngine: String, CaseIterable, Identifiable {
    case google = "Google"
    case duckDuckGo = "DuckDuckGo"
    case brave = "Brave"

    var id: String { rawValue }

    func url(for query: String) -> URL? {
        var allowed = CharacterSet.urlQueryAllowed
        allowed.remove(charactersIn: "&+=?#")
        let q = query.addingPercentEncoding(withAllowedCharacters: allowed) ?? query
        switch self {
        case .google: return URL(string: "https://www.google.com/search?q=\(q)")
        case .duckDuckGo: return URL(string: "https://duckduckgo.com/?q=\(q)")
        case .brave: return URL(string: "https://search.brave.com/search?q=\(q)")
        }
    }
}

// MARK: - Content blocker

final class ContentBlocker {
    static let shared = ContentBlocker()
    private var cached: WKContentRuleList?
    private var compiling = false
    private var waiting: [WKUserContentController] = []

    private let rules = #"""
    [
      {"trigger":{"url-filter":".*(doubleclick[.]net|googlesyndication[.]com|google-analytics[.]com|connect[.]facebook[.]net|adsystem[.]com).*","resource-type":["script","image","style-sheet","raw"]},"action":{"type":"block"}},
      {"trigger":{"url-filter":".*","resource-type":["popup"]},"action":{"type":"block"}}
    ]
    """#

    func apply(to controller: WKUserContentController) {
        if let cached {
            controller.add(cached)
            return
        }
        waiting.append(controller)
        guard !compiling else { return }
        compiling = true
        WKContentRuleListStore.default().compileContentRuleList(
            forIdentifier: "VeyraBasicBlocker",
            encodedContentRuleList: rules
        ) { [weak self] list, _ in
            guard let self else { return }
            DispatchQueue.main.async {
                self.compiling = false
                self.cached = list
                if let list {
                    self.waiting.forEach { $0.add(list) }
                }
                self.waiting.removeAll()
            }
        }
    }
}

// MARK: - Tab

final class BrowserTab: NSObject, ObservableObject, Identifiable {
    let id = UUID()
    let isPrivate: Bool
    let webView: WKWebView

    @Published var title = "New Tab"
    @Published var url: URL?
    @Published var isLoading = false
    @Published var progress = 0.0
    @Published var canGoBack = false
    @Published var canGoForward = false
    @Published var isHome = true

    var onNewTab: ((URL) -> Void)?
    var onMessage: ((String) -> Void)?

    private var observations: [NSKeyValueObservation] = []

    init(isPrivate: Bool, blockerEnabled: Bool) {
        self.isPrivate = isPrivate

        let config = WKWebViewConfiguration()
        config.websiteDataStore = isPrivate ? .nonPersistent() : .default()
        config.allowsInlineMediaPlayback = true
        config.mediaTypesRequiringUserActionForPlayback = []
        config.defaultWebpagePreferences.allowsContentJavaScript = true
        config.preferences.javaScriptCanOpenWindowsAutomatically = true

        if blockerEnabled {
            ContentBlocker.shared.apply(to: config.userContentController)
        }

        webView = WKWebView(frame: .zero, configuration: config)
        super.init()

        webView.navigationDelegate = self
        webView.uiDelegate = self
        webView.allowsBackForwardNavigationGestures = true
        webView.scrollView.keyboardDismissMode = .onDrag
        webView.isOpaque = false
        webView.backgroundColor = .black
        webView.scrollView.backgroundColor = .black
        bind()
    }

    deinit { observations.forEach { $0.invalidate() } }

    func load(_ url: URL) {
        isHome = false
        webView.load(URLRequest(url: url, cachePolicy: .useProtocolCachePolicy, timeoutInterval: 30))
    }

    func showHome() {
        webView.stopLoading()
        isHome = true
        title = "New Tab"
        url = nil
    }

    func back() { if webView.canGoBack { webView.goBack() } }
    func forward() { if webView.canGoForward { webView.goForward() } }
    func reload() { webView.reload() }
    func stop() { webView.stopLoading() }

    private func bind() {
        observations.append(webView.observe(\.title, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async {
                guard let self, !self.isHome else { return }
                self.title = webView.title?.trimmingCharacters(in: .whitespacesAndNewlines).nonEmpty
                    ?? webView.url?.host
                    ?? "Page"
            }
        })
        observations.append(webView.observe(\.url, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async {
                guard let self, !self.isHome else { return }
                self.url = webView.url
            }
        })
        observations.append(webView.observe(\.isLoading, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async { self?.isLoading = webView.isLoading }
        })
        observations.append(webView.observe(\.estimatedProgress, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async { self?.progress = webView.estimatedProgress }
        })
        observations.append(webView.observe(\.canGoBack, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async { self?.canGoBack = webView.canGoBack }
        })
        observations.append(webView.observe(\.canGoForward, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async { self?.canGoForward = webView.canGoForward }
        })
    }
}

private extension String {
    var nonEmpty: String? { isEmpty ? nil : self }
}

extension BrowserTab: WKNavigationDelegate {
    func webView(_ webView: WKWebView, didStartProvisionalNavigation navigation: WKNavigation!) {
        DispatchQueue.main.async { self.isLoading = true }
    }

    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        DispatchQueue.main.async { self.isLoading = false }
    }

    func webView(_ webView: WKWebView, didFail navigation: WKNavigation!, withError error: Error) {
        DispatchQueue.main.async {
            self.isLoading = false
            self.onMessage?(error.localizedDescription)
        }
    }

    func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) {
        guard (error as NSError).code != NSURLErrorCancelled else { return }
        DispatchQueue.main.async {
            self.isLoading = false
            self.onMessage?(error.localizedDescription)
        }
    }

    func webView(
        _ webView: WKWebView,
        decidePolicyFor navigationAction: WKNavigationAction,
        decisionHandler: @escaping (WKNavigationActionPolicy) -> Void
    ) {
        guard let url = navigationAction.request.url else {
            decisionHandler(.cancel)
            return
        }
        let scheme = url.scheme?.lowercased() ?? ""
        if ["http", "https", "about", "file", "data", "blob"].contains(scheme) {
            decisionHandler(.allow)
        } else {
            if UIApplication.shared.canOpenURL(url) { UIApplication.shared.open(url) }
            decisionHandler(.cancel)
        }
    }
}

extension BrowserTab: WKUIDelegate {
    func webView(
        _ webView: WKWebView,
        createWebViewWith configuration: WKWebViewConfiguration,
        for navigationAction: WKNavigationAction,
        windowFeatures: WKWindowFeatures
    ) -> WKWebView? {
        if navigationAction.targetFrame == nil, let url = navigationAction.request.url {
            onNewTab?(url)
        }
        return nil
    }
}

// MARK: - Runtime / store

@MainActor
final class CommandBus {
    enum Command {
        case open(String)
        case newTab(String?)
        case closeCurrent
        case back
        case forward
        case reload
        case home
    }

    weak var store: BrowserStore?

    func attach(_ store: BrowserStore) { self.store = store }

    func execute(_ command: Command) {
        guard let store else { return }
        switch command {
        case .open(let value): store.navigate(value)
        case .newTab(let value):
            store.newTab()
            if let value { store.navigate(value) }
        case .closeCurrent: if let id = store.selectedID { store.close(id) }
        case .back: store.selectedTab?.back()
        case .forward: store.selectedTab?.forward()
        case .reload: store.selectedTab?.reload()
        case .home: store.selectedTab?.showHome()
        }
    }
}

@MainActor
final class BrowserStore: ObservableObject {
    @Published private(set) var tabs: [BrowserTab] = []
    @Published var selectedID: UUID?
    @Published var showTabs = false
    @Published var showSettings = false
    @Published var privateMode = false
    @Published var blockerEnabled = true
    @Published var searchEngine: SearchEngine = .google
    @Published var toast: String?

    let commands = CommandBus()

    var selectedTab: BrowserTab? {
        tabs.first(where: { $0.id == selectedID }) ?? tabs.first
    }

    init() {
        commands.attach(self)
        newTab()
    }

    func newTab(url: URL? = nil, privateTab: Bool? = nil) {
        let usePrivate = privateTab ?? privateMode
        let tab = BrowserTab(isPrivate: usePrivate, blockerEnabled: blockerEnabled)
        tab.onNewTab = { [weak self] url in
            Task { @MainActor in self?.newTab(url: url, privateTab: usePrivate) }
        }
        tab.onMessage = { [weak self] message in
            Task { @MainActor in self?.showToast(message) }
        }
        tabs.append(tab)
        selectedID = tab.id
        if let url { tab.load(url) }
    }

    func select(_ id: UUID) {
        selectedID = id
        showTabs = false
    }

    func close(_ id: UUID) {
        guard let index = tabs.firstIndex(where: { $0.id == id }) else { return }
        let wasSelected = selectedID == id
        tabs.remove(at: index)
        if tabs.isEmpty {
            newTab()
        } else if wasSelected {
            selectedID = tabs[min(index, tabs.count - 1)].id
        }
    }

    func navigate(_ raw: String) {
        let value = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !value.isEmpty, let tab = selectedTab else { return }

        if let url = resolvedURL(value) {
            tab.load(url)
        }
    }

    func open(_ url: URL) { selectedTab?.load(url) }

    private func resolvedURL(_ value: String) -> URL? {
        if let explicit = URL(string: value), let scheme = explicit.scheme,
           ["http", "https"].contains(scheme.lowercased()) {
            return explicit
        }
        if !value.contains(" "), value.contains("."),
           let direct = URL(string: "https://\(value)") {
            return direct
        }
        return searchEngine.url(for: value)
    }

    private func showToast(_ message: String) {
        toast = message
        Task {
            try? await Task.sleep(for: .seconds(2.4))
            if toast == message { toast = nil }
        }
    }
}

// MARK: - WebView

struct BrowserWebView: UIViewRepresentable {
    let tab: BrowserTab
    func makeUIView(context: Context) -> WKWebView { tab.webView }
    func updateUIView(_ uiView: WKWebView, context: Context) {}
}

// MARK: - App

@main
struct VeyraBrowserApp: App {
    @StateObject private var store = BrowserStore()

    var body: some Scene {
        WindowGroup {
            BrowserView()
                .environmentObject(store)
                .preferredColorScheme(.dark)
                .tint(.cyan)
        }
    }
}

struct BrowserView: View {
    @EnvironmentObject private var store: BrowserStore

    var body: some View {
        ZStack {
            Color.black.ignoresSafeArea()

            if let tab = store.selectedTab {
                BrowserPage(tab: tab)
                    .safeAreaInset(edge: .bottom, spacing: 0) {
                        BrowserToolbar(tab: tab)
                            .environmentObject(store)
                    }
            }

            if let toast = store.toast {
                VStack {
                    Spacer()
                    Text(toast)
                        .font(.footnote.weight(.medium))
                        .lineLimit(2)
                        .padding(.horizontal, 16)
                        .padding(.vertical, 11)
                        .background(.ultraThinMaterial, in: Capsule())
                        .padding(.bottom, 154)
                }
                .transition(.move(edge: .bottom).combined(with: .opacity))
            }
        }
        .animation(.snappy(duration: 0.22), value: store.toast)
        .sheet(isPresented: $store.showTabs) {
            TabSwitcherView().environmentObject(store)
                .presentationDetents([.medium, .large])
                .presentationBackground(.ultraThinMaterial)
        }
        .sheet(isPresented: $store.showSettings) {
            SettingsView().environmentObject(store)
                .presentationDetents([.medium, .large])
                .presentationBackground(.ultraThinMaterial)
        }
    }
}

struct BrowserPage: View {
    @ObservedObject var tab: BrowserTab

    var body: some View {
        ZStack(alignment: .top) {
            if tab.isHome {
                HomeView(privateTab: tab.isPrivate)
            } else {
                BrowserWebView(tab: tab)
                    .ignoresSafeArea(edges: .top)
            }

            if tab.isLoading {
                GeometryReader { geo in
                    Rectangle()
                        .fill(Color.cyan)
                        .frame(width: max(2, geo.size.width * tab.progress), height: 2)
                        .shadow(color: .cyan.opacity(0.8), radius: 5)
                }
                .frame(height: 2)
                .transition(.opacity)
            }
        }
    }
}

// MARK: - Home

struct HomeView: View {
    @EnvironmentObject private var store: BrowserStore
    let privateTab: Bool
    @State private var query = ""

    private let links: [(String, String, String)] = [
        ("ChatGPT", "sparkles", "https://chatgpt.com"),
        ("GitHub", "chevron.left.forwardslash.chevron.right", "https://github.com"),
        ("YouTube", "play.rectangle.fill", "https://youtube.com"),
        ("Reddit", "bubble.left.and.bubble.right.fill", "https://reddit.com")
    ]

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 28) {
                Spacer(minLength: 72)

                HStack(alignment: .center) {
                    VStack(alignment: .leading, spacing: 4) {
                        Text("VEYRA")
                            .font(.system(size: 34, weight: .black, design: .rounded))
                            .tracking(3)
                        Text(privateTab ? "Private space" : "Your web, without the noise")
                            .foregroundStyle(.secondary)
                    }
                    Spacer()
                    ZStack {
                        Circle().fill(Color.cyan.opacity(0.16)).frame(width: 54, height: 54)
                        Image(systemName: privateTab ? "eye.slash.fill" : "v.circle.fill")
                            .font(.system(size: 27, weight: .semibold))
                            .foregroundStyle(.cyan)
                    }
                }

                HStack(spacing: 12) {
                    Image(systemName: "magnifyingglass")
                        .foregroundStyle(.secondary)
                    TextField("Search or enter address", text: $query)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                        .keyboardType(.webSearch)
                        .submitLabel(.go)
                        .onSubmit {
                            store.navigate(query)
                            query = ""
                        }
                    if !query.isEmpty {
                        Button { query = "" } label: {
                            Image(systemName: "xmark.circle.fill").foregroundStyle(.secondary)
                        }
                    }
                }
                .padding(.horizontal, 16)
                .frame(height: 56)
                .glass(corner: 20)

                VStack(alignment: .leading, spacing: 14) {
                    Text("QUICK ACCESS")
                        .font(.caption2.weight(.bold))
                        .tracking(1.5)
                        .foregroundStyle(.secondary)

                    LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 12) {
                        ForEach(links, id: \.0) { item in
                            Button {
                                if let url = URL(string: item.2) { store.open(url) }
                            } label: {
                                HStack(spacing: 12) {
                                    Image(systemName: item.1)
                                        .font(.system(size: 19, weight: .semibold))
                                        .frame(width: 24)
                                    Text(item.0).font(.subheadline.weight(.semibold))
                                    Spacer(minLength: 0)
                                }
                                .foregroundStyle(.primary)
                                .padding(16)
                                .frame(maxWidth: .infinity, minHeight: 64)
                                .glass(corner: 18)
                            }
                            .buttonStyle(.plain)
                        }
                    }
                }

                HStack(spacing: 8) {
                    Image(systemName: store.blockerEnabled ? "shield.lefthalf.filled" : "shield.slash")
                    Text(store.blockerEnabled ? "Basic tracker blocking is on" : "Tracker blocking is off")
                    Spacer()
                    Text(store.searchEngine.rawValue)
                }
                .font(.caption)
                .foregroundStyle(.secondary)
                .padding(.top, 4)
            }
            .padding(.horizontal, 20)
            .padding(.bottom, 60)
        }
        .background(
            ZStack {
                Color.black
                RadialGradient(colors: [Color.cyan.opacity(0.13), .clear], center: .topTrailing, startRadius: 0, endRadius: 430)
                RadialGradient(colors: [Color.blue.opacity(0.10), .clear], center: .bottomLeading, startRadius: 0, endRadius: 500)
            }
            .ignoresSafeArea()
        )
    }
}

// MARK: - Toolbar

struct BrowserToolbar: View {
    @EnvironmentObject private var store: BrowserStore
    @ObservedObject var tab: BrowserTab
    @State private var address = ""
    @FocusState private var addressFocused: Bool

    var body: some View {
        VStack(spacing: 9) {
            HStack(spacing: 10) {
                Image(systemName: tab.isPrivate ? "eye.slash.fill" : securityIcon)
                    .font(.caption.weight(.bold))
                    .foregroundStyle(tab.isPrivate ? .purple : .secondary)

                TextField(tab.isHome ? "Search or enter address" : "Address", text: $address)
                    .textInputAutocapitalization(.never)
                    .autocorrectionDisabled()
                    .keyboardType(.URL)
                    .submitLabel(.go)
                    .focused($addressFocused)
                    .onSubmit { commitAddress() }

                if addressFocused && !address.isEmpty {
                    Button { address = "" } label: {
                        Image(systemName: "xmark.circle.fill").foregroundStyle(.secondary)
                    }
                } else if tab.isLoading {
                    Button { tab.stop() } label: {
                        Image(systemName: "xmark").foregroundStyle(.secondary)
                    }
                } else if !tab.isHome {
                    Button { tab.reload() } label: {
                        Image(systemName: "arrow.clockwise").foregroundStyle(.secondary)
                    }
                }
            }
            .padding(.horizontal, 14)
            .frame(height: 46)
            .background(Color.white.opacity(0.055), in: RoundedRectangle(cornerRadius: 15, style: .continuous))

            HStack(spacing: 4) {
                navButton("chevron.left", enabled: tab.canGoBack) { tab.back() }
                navButton("chevron.right", enabled: tab.canGoForward) { tab.forward() }
                navButton("house", enabled: !tab.isHome) { tab.showHome() }

                Spacer()

                Button { store.newTab() } label: { toolbarIcon("plus") }
                Button { store.showTabs = true } label: {
                    ZStack {
                        toolbarIcon("square.on.square")
                        Text("\(store.tabs.count)")
                            .font(.system(size: 8, weight: .black, design: .rounded))
                            .foregroundStyle(.black)
                            .frame(width: 14, height: 14)
                            .background(.cyan, in: Circle())
                            .offset(x: 12, y: -11)
                    }
                }
                Button { store.showSettings = true } label: { toolbarIcon("ellipsis") }
            }
            .buttonStyle(.plain)
        }
        .padding(.horizontal, 11)
        .padding(.top, 10)
        .padding(.bottom, 7)
        .background(.ultraThinMaterial)
        .overlay(alignment: .top) { Rectangle().fill(Color.white.opacity(0.08)).frame(height: 0.5) }
        .onAppear { syncAddress() }
        .onChange(of: tab.url) { _, _ in if !addressFocused { syncAddress() } }
        .onChange(of: tab.isHome) { _, _ in if !addressFocused { syncAddress() } }
    }

    private var securityIcon: String {
        tab.url?.scheme?.lowercased() == "https" ? "lock.fill" : "globe"
    }

    private func syncAddress() { address = tab.isHome ? "" : (tab.url?.absoluteString ?? "") }

    private func commitAddress() {
        let value = address
        addressFocused = false
        store.navigate(value)
    }

    private func navButton(_ systemName: String, enabled: Bool, action: @escaping () -> Void) -> some View {
        Button(action: action) { toolbarIcon(systemName) }
            .disabled(!enabled)
            .opacity(enabled ? 1 : 0.28)
    }

    private func toolbarIcon(_ name: String) -> some View {
        Image(systemName: name)
            .font(.system(size: 16, weight: .semibold))
            .foregroundStyle(.primary)
            .frame(width: 43, height: 38)
            .contentShape(Rectangle())
    }
}

// MARK: - Tabs

struct TabSwitcherView: View {
    @EnvironmentObject private var store: BrowserStore
    private let columns = [GridItem(.flexible()), GridItem(.flexible())]

    var body: some View {
        NavigationStack {
            ScrollView {
                LazyVGrid(columns: columns, spacing: 12) {
                    ForEach(store.tabs) { tab in
                        TabCard(tab: tab, selected: tab.id == store.selectedID)
                            .environmentObject(store)
                    }
                }
                .padding(16)
            }
            .navigationTitle("Tabs")
            .toolbar {
                ToolbarItem(placement: .topBarLeading) {
                    Button(store.privateMode ? "Private On" : "Private Off") { store.privateMode.toggle() }
                        .font(.caption.weight(.semibold))
                }
                ToolbarItem(placement: .topBarTrailing) {
                    Button { store.newTab() } label: { Image(systemName: "plus") }
                }
            }
        }
    }
}

struct TabCard: View {
    @EnvironmentObject private var store: BrowserStore
    @ObservedObject var tab: BrowserTab
    let selected: Bool

    var body: some View {
        ZStack(alignment: .topTrailing) {
            VStack(alignment: .leading, spacing: 10) {
                HStack {
                    Image(systemName: tab.isPrivate ? "eye.slash.fill" : "globe")
                        .foregroundStyle(tab.isPrivate ? .purple : .cyan)
                    Spacer()
                }
                Spacer()
                Text(tab.title)
                    .font(.subheadline.weight(.semibold))
                    .lineLimit(2)
                Text(tab.url?.host ?? (tab.isPrivate ? "Private new tab" : "New tab"))
                    .font(.caption2)
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
            }
            .padding(14)
            .frame(maxWidth: .infinity, minHeight: 150, alignment: .leading)
            .background(
                LinearGradient(
                    colors: [Color.white.opacity(selected ? 0.13 : 0.07), Color.white.opacity(0.025)],
                    startPoint: .topLeading,
                    endPoint: .bottomTrailing
                ),
                in: RoundedRectangle(cornerRadius: 22, style: .continuous)
            )
            .overlay(
                RoundedRectangle(cornerRadius: 22, style: .continuous)
                    .stroke(selected ? Color.cyan.opacity(0.75) : Color.white.opacity(0.08), lineWidth: selected ? 1.2 : 0.7)
            )
            .contentShape(RoundedRectangle(cornerRadius: 22, style: .continuous))
            .onTapGesture { store.select(tab.id) }

            Button { store.close(tab.id) } label: {
                Image(systemName: "xmark")
                    .font(.caption.bold())
                    .frame(width: 29, height: 29)
                    .background(.thinMaterial, in: Circle())
            }
            .buttonStyle(.plain)
            .padding(9)
        }
    }
}

// MARK: - Settings

struct SettingsView: View {
    @EnvironmentObject private var store: BrowserStore

    var body: some View {
        NavigationStack {
            Form {
                Section("Browsing") {
                    Picker("Search engine", selection: $store.searchEngine) {
                        ForEach(SearchEngine.allCases) { engine in Text(engine.rawValue).tag(engine) }
                    }
                    Toggle("Block basic ads & trackers", isOn: $store.blockerEnabled)
                    Toggle("New tabs are private", isOn: $store.privateMode)
                }

                Section("AI Runtime") {
                    LabeledContent("Command bus", value: "Ready")
                    Text("Browser commands are isolated behind an allow-listed runtime layer for a future ChatGPT bridge.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }

                Section("Privacy") {
                    Button("Clear website data", role: .destructive) {
                        let types = WKWebsiteDataStore.allWebsiteDataTypes()
                        WKWebsiteDataStore.default().removeData(ofTypes: types, modifiedSince: .distantPast) {}
                    }
                }

                Section {
                    LabeledContent("Version", value: "0.1.0")
                    LabeledContent("Engine", value: "WebKit")
                }
            }
            .navigationTitle("Veyra")
        }
    }
}

// MARK: - Glass style

private extension View {
    func glass(corner: CGFloat) -> some View {
        background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: corner, style: .continuous))
            .overlay(
                RoundedRectangle(cornerRadius: corner, style: .continuous)
                    .stroke(Color.white.opacity(0.10), lineWidth: 0.7)
            )
    }
}
