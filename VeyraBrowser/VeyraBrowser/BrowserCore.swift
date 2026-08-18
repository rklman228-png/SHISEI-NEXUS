import SwiftUI
@preconcurrency import WebKit
import UIKit

// MARK: - Content blocker

final class ContentBlocker {
    static let shared = ContentBlocker()
    private var cached: WKContentRuleList?
    private var compiling = false
    private var waiting: [WKUserContentController] = []

    private let rules = #"""
    [
      {"trigger":{"url-filter":".*(doubleclick[.]net|googlesyndication[.]com|google-analytics[.]com|connect[.]facebook[.]net|adsystem[.]com|adservice[.]google[.]com).*","resource-type":["script","image","style-sheet","raw"]},"action":{"type":"block"}},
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
            forIdentifier: "VeyraBlocker-v2",
            encodedContentRuleList: rules
        ) { [weak self] list, _ in
            guard let self else { return }
            DispatchQueue.main.async {
                self.compiling = false
                self.cached = list
                if let list { self.waiting.forEach { $0.add(list) } }
                self.waiting.removeAll()
            }
        }
    }
}

// MARK: - Browser tab

enum BrowserSurface: Equatable {
    case home
    case search
    case web
}

final class BrowserTab: NSObject, ObservableObject, Identifiable {
    let id = UUID()
    let isPrivate: Bool
    let webView: WKWebView

    @Published var title = "Новая вкладка"
    @Published var url: URL?
    @Published var surface: BrowserSurface = .home
    @Published var searchQuery = ""
    @Published var isLoading = false
    @Published var progress = 0.0
    @Published var canGoBack = false
    @Published var canGoForward = false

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

        if blockerEnabled { ContentBlocker.shared.apply(to: config.userContentController) }

        webView = WKWebView(frame: .zero, configuration: config)
        super.init()

        webView.navigationDelegate = self
        webView.uiDelegate = self
        webView.allowsBackForwardNavigationGestures = true
        webView.scrollView.keyboardDismissMode = .interactive
        webView.isOpaque = false
        webView.backgroundColor = UIColor.black
        webView.scrollView.backgroundColor = UIColor.black
        bind()
    }

    deinit { observations.forEach { $0.invalidate() } }

    func load(_ target: URL) {
        surface = .web
        searchQuery = ""
        url = target
        webView.load(URLRequest(url: target, cachePolicy: .useProtocolCachePolicy, timeoutInterval: 35))
    }

    func showHome() {
        webView.stopLoading()
        surface = .home
        searchQuery = ""
        title = "Новая вкладка"
        url = nil
    }

    func showSearch(_ query: String) {
        webView.stopLoading()
        surface = .search
        searchQuery = query
        title = query
        url = nil
    }

    func back() {
        if surface == .web, webView.canGoBack {
            webView.goBack()
        } else if surface == .search {
            showHome()
        }
    }

    func forward() { if webView.canGoForward { webView.goForward() } }
    func reload() { if surface == .web { webView.reload() } }
    func stop() { webView.stopLoading() }

    func readableContext(limit: Int = 8500, completion: @escaping (String) -> Void) {
        guard surface == .web else {
            let fallback = surface == .search ? "Поисковый запрос: \(searchQuery)" : "Стартовая страница Veyra"
            completion(fallback)
            return
        }

        let js = """
        (() => {
          const clone = document.body ? document.body.cloneNode(true) : null;
          if (!clone) return '';
          clone.querySelectorAll('script,style,noscript,svg,canvas').forEach(e => e.remove());
          return (clone.innerText || '').replace(/\\n{3,}/g,'\\n\\n').slice(0, \(limit));
        })();
        """
        webView.evaluateJavaScript(js) { [weak self] value, _ in
            let body = (value as? String)?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
            let heading = "URL: \(self?.webView.url?.absoluteString ?? "неизвестно")\nЗаголовок: \(self?.webView.title ?? "без названия")"
            completion(body.isEmpty ? heading : "\(heading)\n\nТекст страницы:\n\(body)")
        }
    }

    private func bind() {
        observations.append(webView.observe(\.title, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async {
                guard let self, self.surface == .web else { return }
                let clean = webView.title?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
                self.title = clean.isEmpty ? (webView.url?.host ?? "Страница") : clean
            }
        })
        observations.append(webView.observe(\.url, options: [.new, .initial]) { [weak self] webView, _ in
            DispatchQueue.main.async {
                guard let self, self.surface == .web else { return }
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

extension BrowserTab: WKNavigationDelegate {
    func webView(_ webView: WKWebView, didStartProvisionalNavigation navigation: WKNavigation!) {
        DispatchQueue.main.async { self.isLoading = true }
    }

    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        DispatchQueue.main.async {
            self.isLoading = false
            self.surface = .web
        }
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
        guard let target = navigationAction.request.url else {
            decisionHandler(.cancel)
            return
        }
        let scheme = target.scheme?.lowercased() ?? ""
        if ["http", "https", "about", "file", "data", "blob"].contains(scheme) {
            decisionHandler(.allow)
        } else {
            if UIApplication.shared.canOpenURL(target) { UIApplication.shared.open(target) }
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
        if navigationAction.targetFrame == nil, let target = navigationAction.request.url { onNewTab?(target) }
        return nil
    }
}

// MARK: - Store / command bus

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
        case openAI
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
        case .closeCurrent:
            if let id = store.selectedID { store.close(id) }
        case .back: store.selectedTab?.back()
        case .forward: store.selectedTab?.forward()
        case .reload: store.selectedTab?.reload()
        case .home: store.selectedTab?.showHome()
        case .openAI: store.showAI = true
        }
    }
}

@MainActor
final class BrowserStore: ObservableObject {
    @Published private(set) var tabs: [BrowserTab] = []
    @Published var selectedID: UUID?
    @Published var showTabs = false
    @Published var showSettings = false
    @Published var showAI = false
    @Published var privateMode = false
    @Published var blockerEnabled = true
    @Published var toast: String?
    @Published var aiMessages: [AIMessage] = [
        AIMessage(role: .assistant, text: "Я Veyra AI. Могу разобрать текущую страницу, объяснить кусок текста или просто ответить на вопрос. Подключение идёт через системную команду Veyra AI и приложение ChatGPT — без API-ключа.")
    ]
    @Published var aiWaiting = false
    @Published var aiUsePageContext = true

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
        tab.onNewTab = { [weak self] target in
            Task { @MainActor in self?.newTab(url: target, privateTab: usePrivate) }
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

        if let direct = directURL(from: value) {
            tab.load(direct)
        } else {
            tab.showSearch(value)
        }
    }

    func open(_ url: URL) { selectedTab?.load(url) }

    func openSearch(_ query: String) {
        selectedTab?.showSearch(query.trimmingCharacters(in: .whitespacesAndNewlines))
    }

    func askAI(_ text: String, forcePageContext: Bool? = nil) {
        let clean = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !clean.isEmpty, !aiWaiting else { return }

        aiMessages.append(AIMessage(role: .user, text: clean))
        aiWaiting = true
        let shouldUsePage = forcePageContext ?? aiUsePageContext

        let send: (String) -> Void = { [weak self] context in
            guard let self else { return }
            let prompt: String
            if shouldUsePage, !context.isEmpty {
                prompt = """
                Ты отвечаешь пользователю внутри браузера Veyra. Отвечай по делу и учитывай контекст текущей страницы, если он полезен.

                КОНТЕКСТ СТРАНИЦЫ:
                \(context)

                ВОПРОС ПОЛЬЗОВАТЕЛЯ:
                \(clean)
                """
            } else {
                prompt = clean
            }
            ChatGPTShortcutBridge.run(prompt: prompt)
        }

        if shouldUsePage, let tab = selectedTab {
            tab.readableContext { context in
                DispatchQueue.main.async { send(context) }
            }
        } else {
            send("")
        }
    }

    func handleIncomingURL(_ url: URL) {
        guard url.scheme?.lowercased() == "veyra" else { return }
        let host = url.host?.lowercased() ?? ""
        let components = URLComponents(url: url, resolvingAgainstBaseURL: false)

        if host == "ai-success" {
            let result = components?.queryItems?.first(where: { $0.name == "result" })?.value ?? ""
            aiWaiting = false
            if result.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
                aiMessages.append(AIMessage(role: .assistant, text: "ChatGPT вернул пустой ответ. Проверь, что команда `Veyra AI` заканчивается результатом действия Ask ChatGPT."))
            } else {
                aiMessages.append(AIMessage(role: .assistant, text: result))
            }
            showAI = true
        } else if host == "ai-error" {
            aiWaiting = false
            let message = components?.queryItems?.first(where: { $0.name == "errorMessage" })?.value ?? "Не удалось выполнить Veyra AI"
            aiMessages.append(AIMessage(role: .assistant, text: "Ошибка моста: \(message)"))
            showAI = true
        } else if host == "ai-cancel" {
            aiWaiting = false
            showAI = true
        }
    }

    func showToast(_ message: String) {
        toast = message
        Task {
            try? await Task.sleep(for: .seconds(2.2))
            if toast == message { toast = nil }
        }
    }

    private func directURL(from value: String) -> URL? {
        if let url = URL(string: value), let scheme = url.scheme?.lowercased(), ["http", "https"].contains(scheme) {
            return url
        }
        if !value.contains(" "), value.contains("."), let url = URL(string: "https://\(value)") {
            return url
        }
        return nil
    }
}

struct BrowserWebView: UIViewRepresentable {
    let tab: BrowserTab
    func makeUIView(context: Context) -> WKWebView { tab.webView }
    func updateUIView(_ uiView: WKWebView, context: Context) {}
}
