import SwiftUI

@main
struct UnderforgeApp: App {
    @StateObject private var game = GameState()

    var body: some Scene {
        WindowGroup {
            RootView()
                .environmentObject(game)
                .preferredColorScheme(.dark)
        }
    }
}

struct RootView: View {
    @EnvironmentObject private var game: GameState

    var body: some View {
        ZStack {
            ForgeBackground()
            if game.inSession {
                GameShellView()
                    .transition(.opacity.combined(with: .scale(scale: 0.985)))
            } else {
                StartView()
                    .transition(.opacity)
            }
        }
        .animation(.easeInOut(duration: 0.28), value: game.inSession)
    }
}
