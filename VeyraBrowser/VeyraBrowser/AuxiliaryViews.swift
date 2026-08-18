import SwiftUI

struct TabSwitcherView: View {
    @EnvironmentObject private var store: BrowserStore
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            ScrollView {
                LazyVStack(spacing: 10) {
                    ForEach(store.tabs) { tab in
                        Button {
                            store.select(tab.id)
                            dismiss()
                        } label: {
                            HStack(spacing: 13) {
                                ZStack {
                                    RoundedRectangle(cornerRadius: 15, style: .continuous)
                                        .fill(tab.id == store.selectedID ? Color.veyraAccent.opacity(0.13) : Color.white.opacity(0.04))
                                    Image(systemName: icon(for: tab))
                                        .foregroundStyle(tab.id == store.selectedID ? .veyraAccent : .veyraTextMuted)
                                }
                                .frame(width: 48, height: 48)

                                VStack(alignment: .leading, spacing: 4) {
                                    HStack(spacing: 6) {
                                        Text(tab.title)
                                            .font(.subheadline.weight(.semibold))
                                            .foregroundStyle(.white)
                                            .lineLimit(1)
                                        if tab.isPrivate {
                                            Image(systemName: "eye.slash.fill")
                                                .font(.caption2)
                                                .foregroundStyle(.veyraAccent)
                                        }
                                    }
                                    Text(subtitle(for: tab))
                                        .font(.caption)
                                        .foregroundStyle(.veyraTextMuted)
                                        .lineLimit(1)
                                }
                                Spacer()
                                Button { store.close(tab.id) } label: {
                                    Image(systemName: "xmark")
                                        .font(.system(size: 12, weight: .bold))
                                        .foregroundStyle(.veyraTextMuted)
                                        .frame(width: 34, height: 34)
                                        .background(Color.white.opacity(0.035), in: Circle())
                                }
                                .buttonStyle(.plain)
                            }
                            .padding(12)
                            .background(Color.white.opacity(0.028), in: RoundedRectangle(cornerRadius: 20, style: .continuous))
                            .overlay(
                                RoundedRectangle(cornerRadius: 20, style: .continuous)
                                    .stroke(tab.id == store.selectedID ? Color.veyraAccent.opacity(0.16) : Color.white.opacity(0.045), lineWidth: 1)
                            )
                        }
                        .buttonStyle(.plain)
                    }
                }
                .padding(14)
            }
            .background(Color.veyraBackground)
            .navigationTitle("Вкладки")
            .toolbar {
                ToolbarItem(placement: .topBarLeading) {
                    Button { store.privateMode.toggle() } label: {
                        Image(systemName: store.privateMode ? "eye.slash.fill" : "eye")
                            .foregroundStyle(store.privateMode ? .veyraAccent : .veyraTextMuted)
                    }
                }
                ToolbarItem(placement: .topBarTrailing) {
                    Button {
                        store.newTab()
                        dismiss()
                    } label: { Image(systemName: "plus") }
                }
            }
        }
    }

    private func icon(for tab: BrowserTab) -> String {
        switch tab.surface {
        case .home: return "v.circle.fill"
        case .search: return "magnifyingglass"
        case .web: return "globe"
        }
    }

    private func subtitle(for tab: BrowserTab) -> String {
        switch tab.surface {
        case .home: return "Veyra Home"
        case .search: return "Поиск: \(tab.searchQuery)"
        case .web: return tab.url?.host ?? "Web"
        }
    }
}

struct SettingsView: View {
    @EnvironmentObject private var store: BrowserStore
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            List {
                Section("Приватность") {
                    Toggle(isOn: $store.blockerEnabled) {
                        Label("Блокировать рекламу и трекеры", systemImage: "shield.lefthalf.filled")
                    }
                    Toggle(isOn: $store.privateMode) {
                        Label("Новые вкладки приватные", systemImage: "eye.slash.fill")
                    }
                }

                Section("Veyra AI") {
                    HStack {
                        Label("Контекст текущей страницы", systemImage: "doc.text.magnifyingglass")
                        Spacer()
                        Toggle("", isOn: $store.aiUsePageContext).labelsHidden()
                    }
                    Button {
                        store.showSettings = false
                        DispatchQueue.main.asyncAfter(deadline: .now() + 0.2) { store.showAI = true }
                    } label: {
                        Label("Открыть Veyra AI", systemImage: "sparkles")
                    }
                    Button { ChatGPTShortcutBridge.openShortcuts() } label: {
                        Label("Настроить Veyra AI Bridge", systemImage: "link")
                    }
                }

                Section("Поиск") {
                    HStack {
                        Label("Поисковик", systemImage: "magnifyingglass")
                        Spacer()
                        Text("Veyra Search").foregroundStyle(.veyraTextMuted)
                    }
                    Text("Результаты рисует сам браузер Veyra. Чужая поисковая страница больше не открывается.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }

                Section("О Veyra") {
                    HStack {
                        Text("Версия")
                        Spacer()
                        Text("0.2.0").foregroundStyle(.secondary)
                    }
                    Text("WebKit отвечает только за отображение сайтов; интерфейс, поиск и AI-слой принадлежат Veyra.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }
            }
            .scrollContentBackground(.hidden)
            .background(Color.veyraBackground)
            .navigationTitle("Veyra")
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Button("Готово") { dismiss() }
                }
            }
        }
    }
}
