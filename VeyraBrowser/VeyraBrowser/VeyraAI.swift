import SwiftUI
import UIKit

struct AIMessage: Identifiable, Equatable {
    enum Role { case user, assistant }
    let id = UUID()
    let role: Role
    let text: String
}

enum ChatGPTShortcutBridge {
    static let shortcutName = "Veyra AI"

    static func run(prompt: String) {
        var components = URLComponents()
        components.scheme = "shortcuts"
        components.host = "x-callback-url"
        components.path = "/run-shortcut"
        components.queryItems = [
            URLQueryItem(name: "name", value: shortcutName),
            URLQueryItem(name: "input", value: "text"),
            URLQueryItem(name: "text", value: prompt),
            URLQueryItem(name: "x-success", value: "veyra://ai-success"),
            URLQueryItem(name: "x-cancel", value: "veyra://ai-cancel"),
            URLQueryItem(name: "x-error", value: "veyra://ai-error")
        ]
        guard let url = components.url else { return }
        DispatchQueue.main.async { UIApplication.shared.open(url) }
    }

    static func openShortcuts() {
        guard let url = URL(string: "shortcuts://") else { return }
        UIApplication.shared.open(url)
    }
}

struct VeyraAIView: View {
    @EnvironmentObject private var store: BrowserStore
    @Environment(\.dismiss) private var dismiss
    @State private var draft = ""

    var body: some View {
        NavigationStack {
            VStack(spacing: 0) {
                AIStatusBar(
                    waiting: store.aiWaiting,
                    useContext: $store.aiUsePageContext,
                    openShortcuts: ChatGPTShortcutBridge.openShortcuts
                )
                .padding(.horizontal, 14)
                .padding(.vertical, 8)

                AIMessageList(
                    messages: store.aiMessages,
                    waiting: store.aiWaiting,
                    quickAction: { prompt in store.askAI(prompt, forcePageContext: true) }
                )

                AIComposer(
                    draft: $draft,
                    waiting: store.aiWaiting,
                    contextText: contextLabel,
                    useContext: $store.aiUsePageContext,
                    send: send
                )
            }
            .background(Color.veyraBackground.ignoresSafeArea())
            .navigationTitle("Veyra AI")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .topBarLeading) {
                    HStack(spacing: 7) {
                        VeyraMark(size: 27)
                        Text("AI").font(.caption.weight(.black)).foregroundStyle(Color.veyraAccent)
                    }
                }
                ToolbarItem(placement: .topBarTrailing) {
                    Button("Готово") { dismiss() }
                }
            }
        }
    }

    private var contextLabel: String {
        guard let tab = store.selectedTab else { return "Без контекста" }
        switch tab.surface {
        case .home: return "Стартовая страница"
        case .search: return "Поиск: \(tab.searchQuery)"
        case .web: return tab.url?.host ?? tab.title
        }
    }

    private func send() {
        let clean = draft.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !clean.isEmpty else { return }
        draft = ""
        store.askAI(clean)
    }
}

private struct AIStatusBar: View {
    let waiting: Bool
    @Binding var useContext: Bool
    let openShortcuts: () -> Void

    var body: some View {
        HStack(spacing: 10) {
            Circle()
                .fill(waiting ? Color.orange : Color.green)
                .frame(width: 8, height: 8)
                .padding(8)
                .background((waiting ? Color.orange : Color.green).opacity(0.12), in: Circle())
            VStack(alignment: .leading, spacing: 1) {
                Text("ChatGPT Bridge").font(.caption.weight(.bold))
                Text("iOS Shortcuts • без API-ключа")
                    .font(.caption2)
                    .foregroundStyle(Color.veyraTextMuted)
            }
            Spacer()
            Menu {
                Toggle("Контекст страницы", isOn: $useContext)
                Button("Открыть Быстрые команды", action: openShortcuts)
            } label: {
                Image(systemName: "slider.horizontal.3")
                    .font(.system(size: 14, weight: .semibold))
                    .frame(width: 34, height: 34)
                    .background(Color.white.opacity(0.05), in: Circle())
            }
        }
        .padding(11)
        .background(Color.white.opacity(0.035), in: RoundedRectangle(cornerRadius: 18, style: .continuous))
        .overlay(RoundedRectangle(cornerRadius: 18, style: .continuous).stroke(Color.white.opacity(0.055)))
    }
}

private struct AIMessageList: View {
    let messages: [AIMessage]
    let waiting: Bool
    let quickAction: (String) -> Void

    var body: some View {
        ScrollViewReader { proxy in
            ScrollView {
                LazyVStack(spacing: 12) {
                    if messages.count <= 1 {
                        AISuggestions(action: quickAction)
                    }
                    ForEach(messages) { message in
                        AIMessageBubble(message: message).id(message.id)
                    }
                    if waiting {
                        AIWaitingRow().id("waiting")
                    }
                }
                .padding(.horizontal, 14)
                .padding(.vertical, 8)
            }
            .onChange(of: messages.count) { _, _ in
                if let id = messages.last?.id {
                    withAnimation(.easeOut(duration: 0.2)) { proxy.scrollTo(id, anchor: .bottom) }
                }
            }
            .onChange(of: waiting) { _, newValue in
                if newValue {
                    withAnimation(.easeOut(duration: 0.2)) { proxy.scrollTo("waiting", anchor: .bottom) }
                }
            }
        }
    }
}

private struct AISuggestions: View {
    let action: (String) -> Void
    private let items: [(String, String, String)] = [
        ("Сжать страницу", "text.alignleft", "Кратко перескажи текущую страницу: только главное, без воды."),
        ("Объяснить", "lightbulb.fill", "Объясни текущую страницу простыми словами и выдели то, что легко понять неправильно."),
        ("Что важно?", "scope", "Найди на текущей странице самое важное и объясни почему."),
        ("Проверить факты", "checkmark.seal.fill", "Перечисли утверждения текущей страницы, которые выглядят сомнительно или требуют проверки.")
    ]

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                VStack(alignment: .leading, spacing: 3) {
                    Text("Что сделать с этой страницей?").font(.headline)
                    Text("Veyra передаст нужный контекст в ChatGPT")
                        .font(.caption)
                        .foregroundStyle(Color.veyraTextMuted)
                }
                Spacer()
                Image(systemName: "sparkles").foregroundStyle(Color.veyraAccent)
            }
            LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 9) {
                ForEach(items, id: \.0) { item in
                    Button { action(item.2) } label: {
                        HStack(spacing: 7) {
                            Image(systemName: item.1).foregroundStyle(Color.veyraAccent)
                            Text(item.0).font(.caption.weight(.semibold)).foregroundStyle(Color.white).lineLimit(1)
                            Spacer(minLength: 0)
                        }
                        .padding(.horizontal, 11)
                        .frame(height: 44)
                        .background(Color.white.opacity(0.045), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
                    }
                    .buttonStyle(.plain)
                }
            }
            AISetupHint()
        }
        .padding(16)
        .background(Color.white.opacity(0.035), in: RoundedRectangle(cornerRadius: 24, style: .continuous))
        .overlay(RoundedRectangle(cornerRadius: 24, style: .continuous).stroke(Color.white.opacity(0.055)))
    }
}

private struct AISetupHint: View {
    var body: some View {
        DisclosureGroup {
            VStack(alignment: .leading, spacing: 7) {
                Text("1. Создай в «Быстрых командах» команду **Veyra AI**.")
                Text("2. Добавь действие ChatGPT **Ask ChatGPT / Спросить ChatGPT** и передай «Входные данные быстрой команды».")
                Text("3. Оставь текст ответа ChatGPT выходным результатом команды.")
                Button("Открыть Быстрые команды") { ChatGPTShortcutBridge.openShortcuts() }
                    .font(.caption.weight(.bold))
            }
            .font(.caption)
            .foregroundStyle(Color.white.opacity(0.64))
            .padding(.top, 8)
        } label: {
            Label("Первое подключение — один раз", systemImage: "link.badge.plus")
                .font(.caption.weight(.semibold))
                .foregroundStyle(Color.veyraTextMuted)
        }
    }
}

private struct AIMessageBubble: View {
    let message: AIMessage

    var body: some View {
        HStack {
            if message.role == .user { Spacer(minLength: 44) }
            VStack(alignment: .leading, spacing: 7) {
                if message.role == .assistant {
                    HStack(spacing: 6) {
                        VeyraMark(size: 20)
                        Text("Veyra AI").font(.caption2.weight(.bold)).foregroundStyle(Color.veyraTextMuted)
                    }
                }
                messageText
            }
            .padding(.horizontal, 14)
            .padding(.vertical, 12)
            .background(bubbleColor, in: RoundedRectangle(cornerRadius: 20, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 20, style: .continuous).stroke(Color.white.opacity(0.06)))
            if message.role == .assistant { Spacer(minLength: 24) }
        }
    }

    private var bubbleColor: Color {
        message.role == .user ? Color.veyraAccent2.opacity(0.28) : Color.white.opacity(0.045)
    }

    @ViewBuilder
    private var messageText: some View {
        if let attributed = try? AttributedString(markdown: message.text) {
            Text(attributed).font(.system(size: 15.5)).foregroundStyle(Color.white).textSelection(.enabled)
        } else {
            Text(message.text).font(.system(size: 15.5)).foregroundStyle(Color.white).textSelection(.enabled)
        }
    }
}

private struct AIWaitingRow: View {
    var body: some View {
        HStack(spacing: 8) {
            ProgressView().controlSize(.small)
            Text("ChatGPT думает…").font(.subheadline).foregroundStyle(Color.veyraTextMuted)
            Spacer()
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 12)
        .background(Color.white.opacity(0.04), in: RoundedRectangle(cornerRadius: 18, style: .continuous))
    }
}

private struct AIComposer: View {
    @Binding var draft: String
    let waiting: Bool
    let contextText: String
    @Binding var useContext: Bool
    let send: () -> Void

    var body: some View {
        VStack(spacing: 8) {
            if useContext {
                HStack(spacing: 6) {
                    Image(systemName: "doc.text.magnifyingglass")
                    Text("Контекст: \(contextText)").lineLimit(1)
                    Spacer()
                    Button { useContext = false } label: { Image(systemName: "xmark") }
                }
                .font(.caption)
                .foregroundStyle(Color.veyraTextMuted)
                .padding(.horizontal, 17)
            }

            HStack(alignment: .bottom, spacing: 9) {
                TextField("Спроси что угодно", text: $draft, axis: .vertical)
                    .lineLimit(1...5)
                    .padding(.horizontal, 15)
                    .padding(.vertical, 12)
                    .background(Color.white.opacity(0.055), in: RoundedRectangle(cornerRadius: 18, style: .continuous))
                Button(action: send) {
                    Image(systemName: waiting ? "hourglass" : "arrow.up")
                        .font(.system(size: 16, weight: .black))
                        .foregroundStyle(Color.black)
                        .frame(width: 44, height: 44)
                        .background(Color.veyraAccent, in: Circle())
                }
                .disabled(draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty || waiting)
                .opacity(draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? 0.45 : 1)
            }
            .padding(.horizontal, 14)
        }
        .padding(.top, 8)
        .padding(.bottom, 10)
        .background(.ultraThinMaterial)
    }
}
