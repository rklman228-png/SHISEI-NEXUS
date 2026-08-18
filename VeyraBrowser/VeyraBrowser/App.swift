import SwiftUI

@main
struct VeyraBrowserApp: App {
    @StateObject private var store = BrowserStore()

    var body: some Scene {
        WindowGroup {
            BrowserView()
                .environmentObject(store)
                .preferredColorScheme(.dark)
                .tint(.veyraAccent)
                .onOpenURL { url in
                    store.handleIncomingURL(url)
                }
        }
    }
}

extension Color {
    static let veyraBackground = Color(red: 0.018, green: 0.021, blue: 0.027)
    static let veyraElevated = Color(red: 0.052, green: 0.058, blue: 0.071)
    static let veyraAccent = Color(red: 0.38, green: 0.77, blue: 1.0)
    static let veyraAccent2 = Color(red: 0.47, green: 0.42, blue: 1.0)
    static let veyraTextMuted = Color.white.opacity(0.52)
}

extension View {
    func veyraCard(cornerRadius: CGFloat = 24) -> some View {
        self
            .background(
                RoundedRectangle(cornerRadius: cornerRadius, style: .continuous)
                    .fill(.ultraThinMaterial)
                    .overlay(
                        RoundedRectangle(cornerRadius: cornerRadius, style: .continuous)
                            .stroke(Color.white.opacity(0.075), lineWidth: 1)
                    )
            )
    }
}
