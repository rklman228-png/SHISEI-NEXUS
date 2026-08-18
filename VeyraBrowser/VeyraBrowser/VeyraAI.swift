import SwiftUI
import UIKit

struct AIMessage: Identifiable, Equatable {
    enum Role {
        case user
        case assistant
    }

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
        DispatchQueue.main.async {
            UIApplication.shared.open(url)
        }
    }

    static func openShortcuts() {
        if let url = URL(string: "shortcuts://") {
            UIApplication.shared.open(url)
        }
    }
}

struct VeyraAIView: View {
    @EnvironmentObject private var store: BrowserStore
    @Environment(\.dismiss) private var dismiss
    @State private var draft = ""
    @FocusState private var focused: Bool

    private let suggestions: [(String, String)] = [
        ("Сжать страницу", "Кратко перескажи текущую страницу: только главное, без воды."),
        ("Объяснить", "Объясни текущую страницу простыми словами и выдели то, что легко понять неправильно."),
        ("Что важно?", "Найди на текущей странице самое важное для меня и объясни почему."),
        ("Проверить факты", "Посмотри на утверждения текущей страницы и перечисли, что выглядит сомнительно или требует проверки.")
    ]

    var body: some View {
        NavigationStack {
            ZStack {
                Color.veyraBackground.ignoresSafeArea()

                VStack(spacing: 0) {
                    bridgeStatus
                        .padding(.horizontal, 16)
                        .padding(.top, 6)
                        .padding(.bottom, 10)

                    ScrollViewReader { proxy in
                        ScrollView {
                            LazyVStack(spacing: 12) {
                                if store.aiMessages.count <= 1 {
                                    suggestionGrid
                                        .padding(.bottom, 6)
                                }

                                ForEach(store.aiMessages) { message in
                                    messageBubble(message)
                                        .id(message.id)
                                }

                                if store.aiWaiting {
                                    HStack(spacing: 8) {
                                        ProgressView()
                                            .controlSize(.small)
                                        Text("ChatGPT думает…")
                                            .font(.subheadline)
                                            .foregroundStyle(.veyraTextMuted)
                                        Spacer()
                                    }
                                    .padding(.horizontal, 16)
                                    .padding(.vertical, 12)
                                    .veyraCard(cornerRadius: 18)
                                    .id("waiting")
                                }
                            }
                            .padding(.horizontal, 14)
                            .padding(.vertical, 10)
                        }
                        .onChange(of: store.aiMessages.count) { _, _ in
                            if let id = store.aiMessages.last?.id {
                                withAnimation(.easeOut(duration: 0.2)) { proxy.scrollTo(id, anchor: .bottom) }
                            }
                        }
                        .onChange(of: store.aiWaiting) { _, waiting in
                            if waiting {
                                withAnimation(.easeOut(duration: 0.2)) { proxy.scrollTo("waiting", anchor: .bottom) }
                            }
                        }
                    }

                    composer
                }
            }
            .navigationTitle("Veyra AI")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .topBarLeading) {
                    HStack(spacing: 7) {
                        VeyraMark(size: 28)
                        Text("AI")
                            .font(.caption.weight(.black))
                            .foregroundStyle(.veyraAccent)
                    }
                }
                ToolbarItem(placement: .topBarTrailing) {
                    Button("Готово") { dismiss() }
                }
            }
        }
        .presentationBackground(Color.veyraBackground)
    }

    private var bridgeStatus: some View {
        HStack(spacing: 10) {
            ZStack {
                Circle()
                    .fill(store.aiWaiting ? Color.orange.opacity(0.18) : Color.green.opacity(0.15))
                Circle()
                    .fill(store.aiWaiting ? Color.orange : Color.green)
                    .frame(width: 7, height: 7)
            }
            .frame(width: 24, height: 24)

            VStack(alignment: .leading, spacing: 1) {
                Text("ChatGPT Bridge")
                    .font(.caption.weight(.bold))
                Text("через iOS Shortcuts • без API-ключа")
                    .font(.caption2)
                    .foregroundStyle(.veyraTextMuted)
            }

            Spacer()

            Menu {
                Toggle("Добавлять текущую страницу", isOn: $store.aiUsePageContext)
                Button("Открыть Быстрые команды") { ChatGPTShortcutBridge.openShortcuts() }
            } label: {
                Image(systemName: "slider.horizontal.3")
                    .font(.system(size: 14, weight: .semibold))
                    .frame(width: 34, height: 34)
                    .background(Color.white.opacity(0.05), in: Circle())
            }
        }
        .padding(12)
        .background(
            RoundedRectangle(cornerRadius: 18, style: .continuous)
                .fill(Color.white.opacity(0.035))
                .overlay(
                    RoundedRectangle(cornerRadius: 18, style: .continuous)
                        .stroke(Color.white.opacity(0.055), lineWidth: 1)
                )
        )
    }

    private var suggestionGrid: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                VStack(alignment: .leading, spacing: 3) {
                    Text("Что сделать с этой страницей?")
                        .font(.headline)
                    Text("Veyra передаст только нужный контекст")
                        .font(.caption)
                        .foregroundStyle(.veyraTextMuted)
                }
                Spacer()
                Image(systemName: "sparkles")
                    .font(.system(size: 21, weight: .bold))
                    .foregroundStyle(.veyraAccent)
            }

            LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 9) {
                ForEach(suggestions, id: \.0) { item in
                    Button {
                        store.askAI(item.1, forcePageContext: true)
                    } label: {
                        HStack(spacing: 8) {
                            Image(systemName: icon(for: item.0))
                                .font(.system(size: 13, weight: .bold))
                                .foregroundStyle(.veyraAccent)
                            Text(item.0)
                                .font(.caption.weight(.semibold))
                                .foregroundStyle(.white)
                                .lineLimit(1)
                            Spacer(minLength: 0)
                        }
                        .padding(.horizontal, 12)
                        .frame(height: 44)
                        .background(Color.white.opacity(0.045), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
                    }
                    .buttonStyle(.plain)
                }
            }

            setupHint
        }
        .padding(16)
        .veyraCard(cornerRadius: 24)
    }

    private var setupHint: some View {
        DisclosureGroup {
            VStack(alignment: .leading, spacing: 8) {
                Text("1. Открой «Быстрые команды» и создай команду с именем **Veyra AI**.")
                Text("2. Добавь действие ChatGPT **Ask ChatGPT / Спросить ChatGPT** и передай в него «Входные данные быстрой команды».")
                Text("3. Последним результатом команды должен остаться текст ответа ChatGPT. После этого Veyra получает его обратно автоматически.")
                Button("Открыть Быстрые команды") { ChatGPTShortcutBridge.openShortcuts() }
                    .font(.caption.weight(.bold))
                    .padding(.top, 4)
            }
            .font(.caption)
            .foregroundStyle(Color.white.opacity(0.64))
            .padding(.top, 8)
        } label: {
            Label("Первое подключение — один раз", systemImage: "link.badge.plus")
                .font(.caption.weight(.semibold))
                .foregroundStyle(.veyraTextMuted)
        }
    }

    private func messageBubble(_ message: AIMessage) -> some View {
        HStack {
            if message.role == .user { Spacer(minLength: 44) }

            VStack(alignment: .leading, spacing: 7) {
                if message.role == .assistant {
                    HStack(spacing: 6) {
                        VeyraMark(size: 20)
                        Text("Veyra AI")
                            .font(.caption2.weight(.bold))
                            .foregroundStyle(.veyraTextMuted)
                    }
                }

                markdownText(message.text)
                    .font(.system(size: 15.5))
                    .foregroundStyle(.white)
                    .textSelection(.enabled)
            }
            .padding(.horizontal, 14)
            .padding(.vertical, 12)
            .background(
                message.role == .user
                ? AnyShapeStyle(LinearGradient(colors: [.veyraAccent2.opacity(0.42), .veyraAccent.opacity(0.24)], startPoint: .topLeading, endPoint: .bottomTrailing))
                : AnyShapeStyle(Color.white.opacity(0.045)),
                in: RoundedRectangle(cornerRadius: 20, style: .continuous)
            )
            .overlay(
                RoundedRectangle(cornerRadius: 20, style: .continuous)
                    .stroke(Color.white.opacity(message.role == .user ? 0.09 : 0.045), lineWidth: 1)
            )

            if message.role == .assistant { Spacer(minLength: 24) }
        }
    }

    private func markdownText(_ text: String) -> Text {
        if let attributed = try? AttributedString(markdown: text) {
            return Text(attributed)
        }
        return Text(text)
    }

    private var composer: some View {
        VStack(spacing: 8) {
            if store.aiUsePageContext {
                HStack(spacing: 6) {
                    Image(systemName: "doc.text.magnifyingglass")
                    Text(contextLabel)
                        .lineLimit(1)
                    Spacer()
                    Button {
                        store.aiUsePageContext = false
                    } label: {
                        Image(systemName: "xmark")
                    }
                }
                .font(.caption)
                .foregroundStyle(.veyraTextMuted)
                .padding(.horizontal, 17)
            }

            HStack(alignment: .bottom, spacing: 9) {
                TextField("Спроси что угодно", text: $draft, axis: .vertical)
                    .focused($focused)
                    .lineLimit(1...5)
                    .textInputAutocapitalization(.sentences)
                    .padding(.horizontal, 15)
                    .padding(.vertical, 12)
                    .background(Color.white.opacity(0.055), in: RoundedRectangle(cornerRadius: 18, style: .continuous))

                Button {
                    send()
                } label: {
                    Image(systemName: store.aiWaiting ? "hourglass" : "arrow.up")
                        .font(.system(size: 16, weight: .black))
                        .foregroundStyle(.black)
                        .frame(width: 44, height: 44)
                        .background(Color.veyraAccent, in: Circle())
                }
                .disabled(draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty || store.aiWaiting)
                .opacity(draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? 0.45 : 1)
            }
            .padding(.horizontal, 14)
        }
        .padding(.top, 8)
        .padding(.bottom, 10)
        .background(.ultraThinMaterial)
    }

    private var contextLabel: String {
        guard let tab = store.selectedTab else { return "Без контекста" }
        switch tab.surface {
        case .home: return "Контекст: стартовая страница"
        case .search: return "Контекст: поиск «\(tab.searchQuery)»"
        case .web: return "Контекст: \(tab.url?.host ?? tab.title)"
        }
    }

    private func send() {
        let text = draft
        draft = ""
        focused = false
        store.askAI(text)
    }

    private func icon(for title: String) -> String {
        switch title {
        case "Сжать страницу": return "text.alignleft"
        case "Объяснить": return "lightbulb.fill"
        case "Проверить факты": return "checkmark.seal.fill"
        default: return "scope"
        }
    }
}
