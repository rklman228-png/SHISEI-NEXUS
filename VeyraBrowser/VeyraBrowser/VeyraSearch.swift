import SwiftUI
import UIKit

struct VeyraSearchResult: Identifiable, Hashable {
    let id = UUID()
    let title: String
    let url: URL
    let snippet: String

    var host: String {
        url.host?.replacingOccurrences(of: "www.", with: "") ?? url.absoluteString
    }
}

enum VeyraSearchError: LocalizedError {
    case invalidQuery
    case noResults

    var errorDescription: String? {
        switch self {
        case .invalidQuery: return "Пустой поисковый запрос"
        case .noResults: return "Veyra Search не получил результаты"
        }
    }
}

struct VeyraSearchService {
    func search(_ query: String) async throws -> [VeyraSearchResult] {
        let clean = query.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !clean.isEmpty else { throw VeyraSearchError.invalidQuery }

        var components = URLComponents(string: "https://html.duckduckgo.com/html/")!
        components.queryItems = [URLQueryItem(name: "q", value: clean)]
        guard let url = components.url else { throw VeyraSearchError.invalidQuery }

        var request = URLRequest(url: url)
        request.timeoutInterval = 18
        request.setValue("Mozilla/5.0 (iPhone; CPU iPhone OS 17_0 like Mac OS X) AppleWebKit/605.1.15 Mobile/15E148 Veyra/0.2", forHTTPHeaderField: "User-Agent")
        request.setValue("ru-RU,ru;q=0.9,en;q=0.7", forHTTPHeaderField: "Accept-Language")

        let (data, _) = try await URLSession.shared.data(for: request)
        guard let html = String(data: data, encoding: .utf8) else { throw VeyraSearchError.noResults }

        let links = matches(
            pattern: #"<a[^>]+class=\"[^\"]*result__a[^\"]*\"[^>]+href=\"([^\"]+)\"[^>]*>(.*?)</a>"#,
            in: html
        )
        let snippets = matches(
            pattern: #"<(?:a|div)[^>]+class=\"[^\"]*result__snippet[^\"]*\"[^>]*>(.*?)</(?:a|div)>"#,
            in: html
        ).map { $0.last ?? "" }

        var output: [VeyraSearchResult] = []
        for (index, match) in links.enumerated() {
            guard match.count >= 3 else { continue }
            let rawURL = decodeHTML(match[1])
            let title = cleanHTML(match[2])
            guard !title.isEmpty, let target = normalizeResultURL(rawURL) else { continue }
            let snippet = index < snippets.count ? cleanHTML(snippets[index]) : ""
            output.append(VeyraSearchResult(title: title, url: target, snippet: snippet))
            if output.count >= 18 { break }
        }

        guard !output.isEmpty else { throw VeyraSearchError.noResults }
        return output
    }

    private func matches(pattern: String, in text: String) -> [[String]] {
        guard let regex = try? NSRegularExpression(pattern: pattern, options: [.caseInsensitive, .dotMatchesLineSeparators]) else { return [] }
        let range = NSRange(text.startIndex..<text.endIndex, in: text)
        return regex.matches(in: text, range: range).map { result in
            (0..<result.numberOfRanges).map { idx in
                let r = result.range(at: idx)
                guard r.location != NSNotFound, let swiftRange = Range(r, in: text) else { return "" }
                return String(text[swiftRange])
            }
        }
    }

    private func normalizeResultURL(_ value: String) -> URL? {
        var text = value
        if text.hasPrefix("//") { text = "https:" + text }
        guard let candidate = URL(string: text) else { return nil }

        if candidate.host?.contains("duckduckgo.com") == true,
           let components = URLComponents(url: candidate, resolvingAgainstBaseURL: false),
           let redirected = components.queryItems?.first(where: { $0.name == "uddg" })?.value,
           let direct = URL(string: redirected) {
            return direct
        }
        return candidate
    }

    private func cleanHTML(_ value: String) -> String {
        let withoutTags = value.replacingOccurrences(of: #"<[^>]+>"#, with: "", options: .regularExpression)
        return decodeHTML(withoutTags)
            .replacingOccurrences(of: "\n", with: " ")
            .replacingOccurrences(of: #"\s+"#, with: " ", options: .regularExpression)
            .trimmingCharacters(in: .whitespacesAndNewlines)
    }

    private func decodeHTML(_ value: String) -> String {
        guard let data = value.data(using: .utf8),
              let attributed = try? NSAttributedString(
                data: data,
                options: [
                    .documentType: NSAttributedString.DocumentType.html,
                    .characterEncoding: String.Encoding.utf8.rawValue
                ],
                documentAttributes: nil
              ) else {
            return value
        }
        return attributed.string
    }
}

@MainActor
final class VeyraSearchModel: ObservableObject {
    @Published var results: [VeyraSearchResult] = []
    @Published var isLoading = false
    @Published var error: String?

    private let service = VeyraSearchService()

    func load(_ query: String) async {
        isLoading = true
        error = nil
        do {
            results = try await service.search(query)
        } catch {
            results = []
            self.error = error.localizedDescription
        }
        isLoading = false
    }
}

struct VeyraSearchView: View {
    @EnvironmentObject private var store: BrowserStore
    let query: String
    @StateObject private var model = VeyraSearchModel()
    @State private var refinedQuery = ""

    var body: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 0) {
                header
                    .padding(.horizontal, 18)
                    .padding(.top, 54)
                    .padding(.bottom, 18)

                if model.isLoading {
                    loadingView
                } else if let error = model.error {
                    errorView(error)
                } else {
                    resultList
                }
            }
            .padding(.bottom, 150)
        }
        .background(Color.veyraBackground)
        .task(id: query) {
            refinedQuery = query
            await model.load(query)
        }
    }

    private var header: some View {
        VStack(alignment: .leading, spacing: 16) {
            HStack(spacing: 10) {
                VeyraMark(size: 34)
                VStack(alignment: .leading, spacing: 1) {
                    Text("VEYRA SEARCH")
                        .font(.system(size: 13, weight: .black, design: .rounded))
                        .tracking(1.7)
                    Text("быстрый поиск без чужого интерфейса")
                        .font(.caption)
                        .foregroundStyle(.veyraTextMuted)
                }
                Spacer()
                Button {
                    store.showAI = true
                } label: {
                    Image(systemName: "sparkles")
                        .font(.system(size: 16, weight: .bold))
                        .frame(width: 38, height: 38)
                        .background(Color.veyraAccent.opacity(0.12), in: Circle())
                }
            }

            HStack(spacing: 10) {
                Image(systemName: "magnifyingglass")
                    .foregroundStyle(.veyraTextMuted)
                TextField("Поиск в Veyra", text: $refinedQuery)
                    .textInputAutocapitalization(.never)
                    .autocorrectionDisabled()
                    .submitLabel(.search)
                    .onSubmit {
                        let clean = refinedQuery.trimmingCharacters(in: .whitespacesAndNewlines)
                        if !clean.isEmpty { store.openSearch(clean) }
                    }
                if refinedQuery != query {
                    Button {
                        let clean = refinedQuery.trimmingCharacters(in: .whitespacesAndNewlines)
                        if !clean.isEmpty { store.openSearch(clean) }
                    } label: {
                        Image(systemName: "arrow.up.right")
                            .font(.system(size: 14, weight: .bold))
                            .foregroundStyle(.black)
                            .frame(width: 34, height: 34)
                            .background(Color.veyraAccent, in: Circle())
                    }
                }
            }
            .padding(.leading, 16)
            .padding(.trailing, 8)
            .frame(height: 54)
            .veyraCard(cornerRadius: 19)

            HStack(spacing: 8) {
                Label("Web", systemImage: "globe")
                Text("•")
                Text("\(model.results.count) результатов")
                Spacer()
                Button("Спросить AI") {
                    store.showAI = true
                }
                .font(.caption.weight(.semibold))
                .foregroundStyle(.veyraAccent)
            }
            .font(.caption)
            .foregroundStyle(.veyraTextMuted)
        }
    }

    private var loadingView: some View {
        VStack(spacing: 14) {
            ForEach(0..<6, id: \.self) { _ in
                RoundedRectangle(cornerRadius: 20, style: .continuous)
                    .fill(Color.white.opacity(0.045))
                    .frame(height: 112)
                    .overlay(alignment: .leading) {
                        VStack(alignment: .leading, spacing: 9) {
                            RoundedRectangle(cornerRadius: 4).fill(Color.white.opacity(0.08)).frame(width: 120, height: 9)
                            RoundedRectangle(cornerRadius: 5).fill(Color.white.opacity(0.1)).frame(width: 240, height: 14)
                            RoundedRectangle(cornerRadius: 4).fill(Color.white.opacity(0.06)).frame(height: 9)
                        }
                        .padding(18)
                    }
            }
        }
        .padding(.horizontal, 18)
        .redacted(reason: .placeholder)
    }

    private var resultList: some View {
        LazyVStack(spacing: 10) {
            ForEach(model.results) { result in
                Button {
                    store.open(result.url)
                } label: {
                    VStack(alignment: .leading, spacing: 9) {
                        HStack(spacing: 9) {
                            ZStack {
                                RoundedRectangle(cornerRadius: 9, style: .continuous)
                                    .fill(Color.white.opacity(0.06))
                                Text(String(result.host.prefix(1)).uppercased())
                                    .font(.caption2.weight(.black))
                                    .foregroundStyle(.veyraAccent)
                            }
                            .frame(width: 30, height: 30)
                            VStack(alignment: .leading, spacing: 1) {
                                Text(result.host)
                                    .font(.caption.weight(.semibold))
                                    .foregroundStyle(Color.white.opacity(0.72))
                                Text(result.url.absoluteString)
                                    .font(.caption2)
                                    .foregroundStyle(.veyraTextMuted)
                                    .lineLimit(1)
                            }
                            Spacer()
                            Image(systemName: "arrow.up.right")
                                .font(.caption.weight(.bold))
                                .foregroundStyle(.veyraTextMuted)
                        }

                        Text(result.title)
                            .font(.system(size: 18, weight: .semibold))
                            .foregroundStyle(.white)
                            .multilineTextAlignment(.leading)
                            .lineLimit(2)

                        if !result.snippet.isEmpty {
                            Text(result.snippet)
                                .font(.subheadline)
                                .foregroundStyle(Color.white.opacity(0.58))
                                .multilineTextAlignment(.leading)
                                .lineLimit(3)
                        }
                    }
                    .padding(16)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .background(
                        RoundedRectangle(cornerRadius: 22, style: .continuous)
                            .fill(Color.white.opacity(0.035))
                            .overlay(
                                RoundedRectangle(cornerRadius: 22, style: .continuous)
                                    .stroke(Color.white.opacity(0.055), lineWidth: 1)
                            )
                    )
                }
                .buttonStyle(.plain)
            }
        }
        .padding(.horizontal, 18)
    }

    private func errorView(_ message: String) -> some View {
        VStack(spacing: 16) {
            Image(systemName: "antenna.radiowaves.left.and.right.slash")
                .font(.system(size: 28, weight: .semibold))
                .foregroundStyle(.veyraTextMuted)
            Text("Поиск не ответил")
                .font(.headline)
            Text(message)
                .font(.subheadline)
                .foregroundStyle(.veyraTextMuted)
                .multilineTextAlignment(.center)
            Button("Повторить") {
                Task { await model.load(query) }
            }
            .buttonStyle(.borderedProminent)
            .tint(.veyraAccent)
        }
        .frame(maxWidth: .infinity)
        .padding(.top, 70)
        .padding(.horizontal, 34)
    }
}
