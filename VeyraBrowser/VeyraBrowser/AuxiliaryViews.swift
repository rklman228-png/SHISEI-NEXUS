import SwiftUI

struct TabSwitcherView: View {
    @EnvironmentObject private var store: BrowserStore
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            tabList
                .background(Color.veyraBackground)
                .navigationTitle("Вкладки")
                .toolbar { toolbarContent }
        }
    }

    private var tabList: some View {
        ScrollView {
            LazyVStack(spacing: 10) {
                ForEach(store.tabs) { tab in
                    TabRow(
                        tab: tab,
                        selected: tab.id == store.selectedID,
                        select: {
                            store.select(tab.id)
                            dismiss()
                        },
                        close: { store.close(tab.id) }
                    )
                }
            }
            .padding(14)
        }
    }

    @ToolbarContentBuilder
    private var toolbarContent: some ToolbarContent {
        ToolbarItem(placement: .topBarLeading) {
            Button { store.privateMode.toggle() } label: {
                Image(systemName: store.privateMode ? "eye.slash.fill" : "eye")
                    .foregroundStyle(store.privateMode ? Color.veyraAccent : Color.veyraTextMuted)
            }
        }
        ToolbarItem(placement: .topBarTrailing) {
            Button {
                store.newTab()
                dismiss()
            } label: {
                Image(systemName: "plus")
            }
        }
    }
}

private struct TabRow: View {
    @ObservedObject var tab: BrowserTab
    let selected: Bool
    let select: () -> Void
    let close: () -> Void

    var body: some View {
        HStack(spacing: 13) {
            Button(action: select) {
                HStack(spacing: 13) {
                    iconBox
                    labels
                    Spacer()
                }
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)

            Button(action: close) {
                Image(systemName: "xmark")
                    .font(.system(size: 12, weight: .bold))
                    .foregroundStyle(Color.veyraTextMuted)
                    .frame(width: 34, height: 34)
                    .background(Color.white.opacity(0.035), in: Circle())
            }
            .buttonStyle(.plain)
        }
        .padding(12)
        .background(Color.white.opacity(0.028), in: RoundedRectangle(cornerRadius: 20, style: .continuous))
        .overlay(RoundedRectangle(cornerRadius: 20, style: .continuous).stroke(selected ? Color.veyraAccent.opacity(0.16) : Color.white.opacity(0.045)))
    }

    private var iconBox: some View {
        ZStack {
            RoundedRectangle(cornerRadius: 15, style: .continuous)
                .fill(selected ? Color.veyraAccent.opacity(0.13) : Color.white.opacity(0.04))
            Image(systemName: iconName)
                .foregroundStyle(selected ? Color.veyraAccent : Color.veyraTextMuted)
        }
        .frame(width: 48, height: 48)
    }

    private var labels: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack(spacing: 6) {
                Text(tab.title)
                    .font(.subheadline.weight(.semibold))
                    .foregroundStyle(Color.white)
                    .lineLimit(1)
                if tab.isPrivate {
                    Image(systemName: "eye.slash.fill")
                        .font(.caption2)
                        .foregroundStyle(Color.veyraAccent)
                }
            }
            Text(subtitle)
                .font(.caption)
                .foregroundStyle(Color.veyraTextMuted)
                .lineLimit(1)
        }
    }

    private var iconName: String {
        switch tab.surface {
        case .home: return "v.circle.fill"
        case .search: return "magnifyingglass"
        case .web: return "globe"
        }
    }

    private var subtitle: String {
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
                privacySection
                aiSection
                searchSection
                aboutSection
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

    private var privacySection: some View {
        Section("Приватность") {
            Toggle(isOn: $store.blockerEnabled) {
                Label("Блокировать рекламу и трекеры", systemImage: "shield.lefthalf.filled")
            }
            Toggle(isOn: $store.privateMode) {
                Label("Новые вкладки приватные", systemImage: "eye.slash.fill")
            }
        }
    }

    private var aiSection: some View {
        Section("Veyra AI") {
            Toggle(isOn: $store.aiUsePageContext) {
                Label("Контекст текущей страницы", systemImage: "doc.text.magnifyingglass")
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
    }

    private var searchSection: some View {
        Section("Поиск") {
            HStack {
                Label("Поисковик", systemImage: "magnifyingglass")
                Spacer()
                Text("Veyra Search").foregroundStyle(Color.veyraTextMuted)
            }
            Text("Результаты рисует сам браузер Veyra. Чужая поисковая страница больше не открывается.")
                .font(.caption)
                .foregroundStyle(Color.secondary)
        }
    }

    private var aboutSection: some View {
        Section("О Veyra") {
            HStack {
                Text("Версия")
                Spacer()
                Text("0.2.0").foregroundStyle(Color.secondary)
            }
            Text("WebKit отвечает за отображение сайтов; интерфейс, поиск и AI-слой принадлежат Veyra.")
                .font(.caption)
                .foregroundStyle(Color.secondary)
        }
    }
}
