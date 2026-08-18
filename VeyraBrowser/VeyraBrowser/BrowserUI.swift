import SwiftUI

struct VeyraMark: View {
    let size: CGFloat
    var body: some View {
        ZStack {
            RoundedRectangle(cornerRadius: size * 0.32, style: .continuous)
                .fill(LinearGradient(colors: [.veyraAccent2, .veyraAccent], startPoint: .topLeading, endPoint: .bottomTrailing))
                .shadow(color: .veyraAccent.opacity(0.22), radius: size * 0.22, y: size * 0.06)
            Path { path in
                path.move(to: CGPoint(x: size * 0.27, y: size * 0.27))
                path.addLine(to: CGPoint(x: size * 0.5, y: size * 0.74))
                path.addLine(to: CGPoint(x: size * 0.73, y: size * 0.27))
            }
            .stroke(.black.opacity(0.78), style: StrokeStyle(lineWidth: max(2, size * 0.09), lineCap: .round, lineJoin: .round))
        }
        .frame(width: size, height: size)
    }
}

struct BrowserView: View {
    @EnvironmentObject private var store: BrowserStore

    var body: some View {
        ZStack {
            Color.veyraBackground.ignoresSafeArea()
            if let tab = store.selectedTab {
                BrowserPage(tab: tab)
                    .safeAreaInset(edge: .bottom, spacing: 0) {
                        BrowserToolbar(tab: tab).environmentObject(store)
                    }
            }
            if let toast = store.toast {
                VStack {
                    Spacer()
                    Text(toast)
                        .font(.footnote.weight(.semibold))
                        .lineLimit(2)
                        .padding(.horizontal, 16)
                        .padding(.vertical, 11)
                        .background(.ultraThinMaterial, in: Capsule())
                        .overlay(Capsule().stroke(Color.white.opacity(0.08)))
                        .padding(.bottom, 136)
                }
                .transition(.move(edge: .bottom).combined(with: .opacity))
            }
        }
        .animation(.snappy(duration: 0.22), value: store.toast)
        .sheet(isPresented: $store.showTabs) {
            TabSwitcherView().environmentObject(store)
                .presentationDetents([.medium, .large])
                .presentationBackground(Color.veyraBackground)
        }
        .sheet(isPresented: $store.showSettings) {
            SettingsView().environmentObject(store)
                .presentationDetents([.medium, .large])
                .presentationBackground(Color.veyraBackground)
        }
        .sheet(isPresented: $store.showAI) {
            VeyraAIView().environmentObject(store)
                .presentationDetents([.large])
                .presentationDragIndicator(.visible)
                .presentationBackground(Color.veyraBackground)
        }
    }
}

struct BrowserPage: View {
    @ObservedObject var tab: BrowserTab
    var body: some View {
        ZStack(alignment: .top) {
            switch tab.surface {
            case .home:
                HomeView(privateTab: tab.isPrivate)
            case .search:
                VeyraSearchView(query: tab.searchQuery).id(tab.searchQuery)
            case .web:
                BrowserWebView(tab: tab).ignoresSafeArea(edges: .top)
            }

            if tab.isLoading {
                GeometryReader { geo in
                    Capsule()
                        .fill(LinearGradient(colors: [.veyraAccent2, .veyraAccent], startPoint: .leading, endPoint: .trailing))
                        .frame(width: max(12, geo.size.width * tab.progress), height: 2.5)
                        .shadow(color: .veyraAccent.opacity(0.75), radius: 5)
                }
                .frame(height: 3)
            }
        }
    }
}

struct HomeView: View {
    @EnvironmentObject private var store: BrowserStore
    let privateTab: Bool
    @State private var query = ""

    private let quickLinks: [(String, String, String)] = [
        ("YouTube", "play.fill", "https://youtube.com"),
        ("GitHub", "chevron.left.forwardslash.chevron.right", "https://github.com"),
        ("Reddit", "bubble.left.and.bubble.right.fill", "https://reddit.com"),
        ("Wikipedia", "book.closed.fill", "https://wikipedia.org")
    ]

    var body: some View {
        ScrollView {
            VStack(spacing: 24) {
                Spacer(minLength: 62)
                HStack(spacing: 14) {
                    VeyraMark(size: 58)
                    VStack(alignment: .leading, spacing: 2) {
                        Text("VEYRA")
                            .font(.system(size: 31, weight: .black, design: .rounded))
                            .tracking(2.6)
                        Text(privateTab ? "приватная вкладка" : "быстрее к нужному")
                            .font(.subheadline)
                            .foregroundStyle(.veyraTextMuted)
                    }
                    Spacer()
                    if privateTab {
                        Image(systemName: "eye.slash.fill")
                            .foregroundStyle(.veyraAccent)
                            .frame(width: 42, height: 42)
                            .background(Color.veyraAccent.opacity(0.1), in: Circle())
                    }
                }

                VStack(alignment: .leading, spacing: 12) {
                    HStack(spacing: 12) {
                        Image(systemName: "magnifyingglass").foregroundStyle(.veyraTextMuted)
                        TextField("Искать в Veyra или открыть URL", text: $query)
                            .textInputAutocapitalization(.never)
                            .autocorrectionDisabled()
                            .keyboardType(.webSearch)
                            .submitLabel(.go)
                            .onSubmit { submit() }
                        Button(action: submit) {
                            Image(systemName: "arrow.up.right")
                                .font(.system(size: 15, weight: .black))
                                .foregroundStyle(.black)
                                .frame(width: 38, height: 38)
                                .background(Color.veyraAccent, in: Circle())
                        }
                        .opacity(query.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? 0.4 : 1)
                    }
                    .padding(.leading, 18)
                    .padding(.trailing, 9)
                    .frame(height: 62)
                    .background(
                        RoundedRectangle(cornerRadius: 22, style: .continuous)
                            .fill(Color.white.opacity(0.065))
                            .overlay(RoundedRectangle(cornerRadius: 22).stroke(Color.white.opacity(0.09)))
                            .shadow(color: .black.opacity(0.22), radius: 18, y: 9)
                    )
                    HStack(spacing: 7) {
                        Image(systemName: "sparkles").foregroundStyle(.veyraAccent)
                        Text("Veyra Search").fontWeight(.semibold)
                        Text("свои результаты, без страницы Google").foregroundStyle(.veyraTextMuted)
                    }
                    .font(.caption)
                    .padding(.leading, 4)
                }

                Button { store.showAI = true } label: {
                    HStack(spacing: 14) {
                        ZStack {
                            RoundedRectangle(cornerRadius: 18, style: .continuous)
                                .fill(LinearGradient(colors: [.veyraAccent2.opacity(0.92), .veyraAccent.opacity(0.86)], startPoint: .topLeading, endPoint: .bottomTrailing))
                            Image(systemName: "sparkles")
                                .font(.system(size: 20, weight: .black))
                                .foregroundStyle(.black.opacity(0.8))
                        }
                        .frame(width: 54, height: 54)
                        VStack(alignment: .leading, spacing: 4) {
                            HStack(spacing: 7) {
                                Text("Veyra AI").font(.headline)
                                Text("ChatGPT")
                                    .font(.caption2.weight(.black))
                                    .foregroundStyle(.veyraAccent)
                                    .padding(.horizontal, 7)
                                    .padding(.vertical, 3)
                                    .background(Color.veyraAccent.opacity(0.11), in: Capsule())
                            }
                            Text("спросить, разобрать страницу, проверить факты")
                                .font(.subheadline)
                                .foregroundStyle(Color.white.opacity(0.58))
                        }
                        Spacer()
                        Image(systemName: "chevron.right").foregroundStyle(.veyraTextMuted)
                    }
                    .padding(14)
                    .background(
                        RoundedRectangle(cornerRadius: 24, style: .continuous)
                            .fill(Color.white.opacity(0.04))
                            .overlay(RoundedRectangle(cornerRadius: 24).stroke(Color.veyraAccent.opacity(0.15)))
                    )
                }
                .buttonStyle(.plain)

                VStack(alignment: .leading, spacing: 12) {
                    HStack {
                        Text("Быстро открыть").font(.subheadline.weight(.bold))
                        Spacer()
                        Text("4 сайта").font(.caption).foregroundStyle(.veyraTextMuted)
                    }
                    HStack(spacing: 9) {
                        ForEach(quickLinks, id: \.0) { item in
                            Button {
                                if let url = URL(string: item.2) { store.open(url) }
                            } label: {
                                VStack(spacing: 8) {
                                    Image(systemName: item.1)
                                        .foregroundStyle(.veyraAccent)
                                        .frame(width: 39, height: 39)
                                        .background(Color.white.opacity(0.05), in: RoundedRectangle(cornerRadius: 13))
                                    Text(item.0)
                                        .font(.caption2.weight(.semibold))
                                        .foregroundStyle(Color.white.opacity(0.72))
                                        .lineLimit(1)
                                }
                                .frame(maxWidth: .infinity)
                                .padding(.vertical, 12)
                                .background(Color.white.opacity(0.025), in: RoundedRectangle(cornerRadius: 18))
                            }
                            .buttonStyle(.plain)
                        }
                    }
                }

                HStack(spacing: 10) {
                    Image(systemName: store.blockerEnabled ? "shield.lefthalf.filled" : "shield.slash")
                        .foregroundStyle(store.blockerEnabled ? .veyraAccent : .veyraTextMuted)
                    Text(store.blockerEnabled ? "Блокировка трекеров включена" : "Блокировка трекеров выключена")
                        .font(.caption.weight(.semibold))
                    Spacer()
                    Text(privateTab ? "PRIVATE" : "VEYRA")
                        .font(.caption2.weight(.black)).tracking(1).foregroundStyle(.veyraTextMuted)
                }
                .padding(14)
                .background(Color.white.opacity(0.025), in: RoundedRectangle(cornerRadius: 17))

                Spacer(minLength: 150)
            }
            .padding(.horizontal, 18)
        }
        .background {
            ZStack {
                Color.veyraBackground
                Circle().fill(Color.veyraAccent2.opacity(0.17)).frame(width: 310, height: 310).blur(radius: 80).offset(x: 145, y: -220)
                Circle().fill(Color.veyraAccent.opacity(0.11)).frame(width: 260, height: 260).blur(radius: 90).offset(x: -165, y: 180)
            }
            .ignoresSafeArea()
        }
    }

    private func submit() {
        let clean = query.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !clean.isEmpty else { return }
        store.navigate(clean)
        query = ""
    }
}

struct BrowserToolbar: View {
    @EnvironmentObject private var store: BrowserStore
    @ObservedObject var tab: BrowserTab
    @State private var address = ""
    @FocusState private var addressFocused: Bool

    var body: some View {
        VStack(spacing: 8) {
            HStack(spacing: 10) {
                Button { tab.showHome() } label: { VeyraMark(size: 30) }.buttonStyle(.plain)
                if addressFocused {
                    TextField("Поиск или адрес", text: $address)
                        .focused($addressFocused)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                        .keyboardType(.webSearch)
                        .submitLabel(.go)
                        .onSubmit { submitAddress() }
                } else {
                    Button {
                        address = displayAddress
                        addressFocused = true
                    } label: {
                        VStack(alignment: .leading, spacing: 1) {
                            Text(displayTitle).font(.subheadline.weight(.semibold)).foregroundStyle(.white).lineLimit(1)
                            Text(displaySubtitle).font(.caption2).foregroundStyle(.veyraTextMuted).lineLimit(1)
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                }
                Button {
                    if tab.isLoading { tab.stop() } else if tab.surface == .web { tab.reload() }
                } label: {
                    Image(systemName: tab.isLoading ? "xmark" : "arrow.clockwise")
                        .font(.system(size: 14, weight: .bold))
                        .foregroundStyle(.veyraAccent)
                        .frame(width: 34, height: 34)
                        .background(Color.white.opacity(0.045), in: Circle())
                }
                .opacity(tab.surface == .web ? 1 : 0.35)
            }
            .padding(.horizontal, 10)
            .frame(height: 58)
            .background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: 21, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 21).stroke(Color.white.opacity(addressFocused ? 0.14 : 0.07)))
            .shadow(color: .black.opacity(0.26), radius: 18, y: 8)

            HStack(spacing: 4) {
                dockButton("chevron.left", disabled: !(tab.canGoBack || tab.surface == .search)) { tab.back() }
                dockButton("chevron.right", disabled: !tab.canGoForward) { tab.forward() }
                dockButton("house.fill") { tab.showHome() }
                Button { store.showAI = true } label: {
                    HStack(spacing: 6) {
                        Image(systemName: "sparkles")
                        Text("AI").font(.caption.weight(.black))
                    }
                    .foregroundStyle(.black.opacity(0.8))
                    .padding(.horizontal, 15)
                    .frame(height: 38)
                    .background(LinearGradient(colors: [.veyraAccent2, .veyraAccent], startPoint: .leading, endPoint: .trailing), in: Capsule())
                }
                .buttonStyle(.plain)
                dockButton("plus") { store.newTab() }
                dockButton("square.on.square") { store.showTabs = true }
                    .overlay(alignment: .topTrailing) {
                        Text("\(store.tabs.count)")
                            .font(.system(size: 9, weight: .black))
                            .foregroundStyle(.black)
                            .frame(width: 16, height: 16)
                            .background(Color.veyraAccent, in: Circle())
                    }
                dockButton("ellipsis") { store.showSettings = true }
            }
            .padding(.horizontal, 8)
            .frame(height: 48)
            .background(Color.veyraElevated.opacity(0.92), in: Capsule())
            .overlay(Capsule().stroke(Color.white.opacity(0.055)))
            .shadow(color: .black.opacity(0.2), radius: 14, y: 7)
        }
        .padding(.horizontal, 12)
        .padding(.top, 8)
        .padding(.bottom, 7)
        .background(LinearGradient(colors: [Color.veyraBackground.opacity(0.08), Color.veyraBackground.opacity(0.9)], startPoint: .top, endPoint: .bottom).ignoresSafeArea())
        .onAppear { syncAddress() }
        .onChange(of: tab.url) { _, _ in if !addressFocused { syncAddress() } }
        .onChange(of: tab.searchQuery) { _, _ in if !addressFocused { syncAddress() } }
        .onChange(of: tab.surface) { _, _ in if !addressFocused { syncAddress() } }
    }

    private func dockButton(_ icon: String, disabled: Bool = false, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Image(systemName: icon)
                .font(.system(size: 16, weight: .bold))
                .foregroundStyle(disabled ? Color.white.opacity(0.18) : Color.white.opacity(0.78))
                .frame(maxWidth: .infinity, minHeight: 38)
        }
        .buttonStyle(.plain)
        .disabled(disabled)
    }

    private var displayTitle: String {
        switch tab.surface {
        case .home: return "Veyra"
        case .search: return tab.searchQuery
        case .web: return tab.url?.host?.replacingOccurrences(of: "www.", with: "") ?? tab.title
        }
    }
    private var displaySubtitle: String {
        switch tab.surface {
        case .home: return tab.isPrivate ? "Приватная вкладка" : "Новая вкладка"
        case .search: return "Veyra Search"
        case .web: return tab.url?.absoluteString ?? "Web"
        }
    }
    private var displayAddress: String {
        switch tab.surface {
        case .home: return ""
        case .search: return tab.searchQuery
        case .web: return tab.url?.absoluteString ?? ""
        }
    }
    private func syncAddress() { address = displayAddress }
    private func submitAddress() {
        let value = address
        addressFocused = false
        store.navigate(value)
    }
}
