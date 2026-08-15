import SwiftUI

@main
struct UnderworldWorkshopApp: App {
    @StateObject private var game = GameState()

    var body: some Scene {
        WindowGroup {
            RootView()
                .environmentObject(game)
                .preferredColorScheme(.dark)
        }
    }
}

final class GameState: ObservableObject {
    enum Screen { case menu, workshop, market, contacts, settings }

    struct Material: Identifiable {
        let id = UUID()
        let name: String
        let icon: String
        var amount: Int
        let grade: String
    }

    struct Part: Identifiable {
        let id = UUID()
        let name: String
        let icon: String
        var installed: Bool
    }

    @Published var screen: Screen = .menu
    @Published var cash = 84
    @Published var reputation = 0
    @Published var heat = 0
    @Published var helperMode = true
    @Published var dialogueVisible = false
    @Published var dialogueIndex = 0
    @Published var materials: [Material] = [
        .init(name: "Scrap steel", icon: "square.stack.3d.up", amount: 6, grade: "rough"),
        .init(name: "Bent spring", icon: "scribble.variable", amount: 2, grade: "salvaged"),
        .init(name: "Polymer chunk", icon: "hexagon", amount: 3, grade: "mixed"),
        .init(name: "Fastener pack", icon: "circle.grid.cross", amount: 4, grade: "random")
    ]
    @Published var parts: [Part] = [
        .init(name: "Frame block", icon: "rectangle.3.group", installed: false),
        .init(name: "Slide shell", icon: "rectangle.split.3x1", installed: false),
        .init(name: "Spring unit", icon: "waveform.path", installed: false),
        .init(name: "Grip shell", icon: "hand.raised", installed: false)
    ]

    let dialogue = [
        "Milo: You said you could make something that works.",
        "You: I said I could make something. 'Works' costs extra.",
        "Milo: Fine. Bring me the first piece and I'll introduce you to someone with better scrap."
    ]

    var buildProgress: Double {
        Double(parts.filter(\.installed).count) / Double(parts.count)
    }

    func install(_ part: Part) {
        guard let index = parts.firstIndex(where: { $0.id == part.id }), !parts[index].installed else { return }
        guard let materialIndex = materials.firstIndex(where: { $0.amount > 0 }) else { return }
        materials[materialIndex].amount -= 1
        parts[index].installed = true
        if buildProgress >= 1 {
            reputation += 1
            dialogueVisible = true
        }
    }

    func buyScrap() {
        guard cash >= 12 else { return }
        cash -= 12
        for i in materials.indices { materials[i].amount += Int.random(in: 0...2) }
    }
}

struct RootView: View {
    @EnvironmentObject var game: GameState

    var body: some View {
        ZStack {
            LinearGradient(colors: [Color(hex: 0x0B0D10), Color(hex: 0x15110D)], startPoint: .topLeading, endPoint: .bottomTrailing)
                .ignoresSafeArea()
            switch game.screen {
            case .menu: MainMenuView()
            case .workshop: WorkshopView()
            case .market: PlaceholderView(title: "BACK-ALLEY MARKET", subtitle: "Suppliers rotate. Prices shift. Better stock unlocks with reputation.", symbol: "shippingbox")
            case .contacts: PlaceholderView(title: "CONTACTS", subtitle: "Jobs, buyers, favors and people you probably shouldn't trust.", symbol: "person.2.crop.square.stack")
            case .settings: SettingsView()
            }
        }
        .fontDesign(.rounded)
    }
}

struct MainMenuView: View {
    @EnvironmentObject var game: GameState

    var body: some View {
        HStack(spacing: 28) {
            VStack(alignment: .leading, spacing: 14) {
                Text("UNDERWORLD")
                    .font(.system(size: 54, weight: .black, design: .rounded))
                    .tracking(2)
                Text("WORKSHOP")
                    .font(.system(size: 23, weight: .bold, design: .monospaced))
                    .foregroundStyle(.orange)
                    .tracking(8)
                Text("Build from junk. Earn trust. Grow the workshop.")
                    .foregroundStyle(.secondary)
                Spacer()
                HStack(spacing: 10) {
                    StatPill(symbol: "dollarsign", value: "$\(game.cash)")
                    StatPill(symbol: "star.fill", value: "REP \(game.reputation)")
                    StatPill(symbol: "flame.fill", value: "HEAT \(game.heat)")
                }
            }
            .padding(36)
            .frame(maxWidth: .infinity, alignment: .leading)

            VStack(spacing: 12) {
                MenuButton(title: "ENTER WORKSHOP", subtitle: "continue the night", symbol: "hammer.fill", primary: true) { game.screen = .workshop }
                MenuButton(title: "BLACK MARKET", subtitle: "parts & materials", symbol: "shippingbox.fill") { game.screen = .market }
                MenuButton(title: "CONTACTS", subtitle: "buyers & jobs", symbol: "person.2.fill") { game.screen = .contacts }
                MenuButton(title: "SETTINGS", subtitle: "controls & helper mode", symbol: "gearshape.fill") { game.screen = .settings }
            }
            .frame(width: 360)
            .padding(30)
        }
        .overlay(alignment: .topTrailing) {
            Text("NIGHT 01  •  02:17")
                .font(.caption.monospaced().weight(.bold))
                .foregroundStyle(.secondary)
                .padding(22)
        }
    }
}

struct WorkshopView: View {
    @EnvironmentObject var game: GameState

    var body: some View {
        HStack(spacing: 16) {
            VStack(spacing: 16) {
                HStack {
                    Button { game.screen = .menu } label: { Label("HIDEOUT", systemImage: "chevron.left") }
                    Spacer()
                    StatPill(symbol: "dollarsign", value: "$\(game.cash)")
                    StatPill(symbol: "star.fill", value: "\(game.reputation)")
                }
                .buttonStyle(.plain)

                WorkbenchCard()
                    .frame(maxWidth: .infinity, maxHeight: .infinity)

                if game.helperMode {
                    HStack(spacing: 10) {
                        Image(systemName: "lightbulb.fill").foregroundStyle(.orange)
                        Text("HELPER: use available scrap to complete the four fictional modules. The game intentionally abstracts real construction details.")
                            .font(.footnote.weight(.semibold))
                        Spacer()
                    }
                    .padding(12)
                    .background(.white.opacity(0.055), in: RoundedRectangle(cornerRadius: 14))
                }
            }

            VStack(spacing: 14) {
                MaterialsPanel()
                PartsPanel()
            }
            .frame(width: 330)
        }
        .padding(18)
        .overlay {
            if game.dialogueVisible { DialogueOverlay() }
        }
    }
}

struct WorkbenchCard: View {
    @EnvironmentObject var game: GameState

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            HStack {
                VStack(alignment: .leading, spacing: 3) {
                    Text("BENCH / PROJECT 001").font(.caption.monospaced().weight(.bold)).foregroundStyle(.orange)
                    Text("JUNKYARD COMPACT").font(.title2.bold())
                }
                Spacer()
                Text("\(Int(game.buildProgress * 100))%")
                    .font(.title2.monospaced().bold())
            }

            GeometryReader { geo in
                ZStack {
                    RoundedRectangle(cornerRadius: 24).fill(Color.black.opacity(0.24))
                    GridPattern().opacity(0.18)
                    FictionalWeaponSilhouette(progress: game.buildProgress)
                        .padding(42)
                }
                .overlay(alignment: .bottomLeading) {
                    Text("prototype / fictionalized assembly")
                        .font(.caption2.monospaced())
                        .foregroundStyle(.secondary)
                        .padding(14)
                }
            }

            ProgressView(value: game.buildProgress)
                .tint(.orange)
        }
        .padding(18)
        .background(.white.opacity(0.045), in: RoundedRectangle(cornerRadius: 22))
        .overlay(RoundedRectangle(cornerRadius: 22).stroke(.white.opacity(0.08)))
    }
}

struct MaterialsPanel: View {
    @EnvironmentObject var game: GameState
    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack { Text("MATERIALS").font(.headline); Spacer(); Text("SCRAP LOT").font(.caption.monospaced()).foregroundStyle(.secondary) }
            ForEach(game.materials) { item in
                HStack {
                    Image(systemName: item.icon).frame(width: 26).foregroundStyle(.orange)
                    VStack(alignment: .leading) { Text(item.name).font(.subheadline.bold()); Text(item.grade.uppercased()).font(.caption2.monospaced()).foregroundStyle(.secondary) }
                    Spacer(); Text("×\(item.amount)").font(.headline.monospaced())
                }
                .padding(8)
                .background(.black.opacity(0.16), in: RoundedRectangle(cornerRadius: 11))
            }
            Button(action: game.buyScrap) { Label("BUY RANDOM SCRAP  $12", systemImage: "cart.fill").frame(maxWidth: .infinity) }
                .buttonStyle(UnderworldButtonStyle(primary: false))
        }
        .padding(15)
        .background(.white.opacity(0.045), in: RoundedRectangle(cornerRadius: 20))
    }
}

struct PartsPanel: View {
    @EnvironmentObject var game: GameState
    var body: some View {
        VStack(alignment: .leading, spacing: 9) {
            Text("ASSEMBLY MODULES").font(.headline)
            ForEach(game.parts) { part in
                Button { game.install(part) } label: {
                    HStack {
                        Image(systemName: part.installed ? "checkmark.seal.fill" : part.icon).frame(width: 24)
                        Text(part.name).font(.subheadline.bold())
                        Spacer()
                        Text(part.installed ? "FIT" : "BUILD").font(.caption.monospaced().bold())
                    }
                    .foregroundStyle(part.installed ? .green : .primary)
                    .padding(10)
                    .background(.black.opacity(0.18), in: RoundedRectangle(cornerRadius: 11))
                }
                .buttonStyle(.plain)
            }
        }
        .padding(15)
        .frame(maxHeight: .infinity, alignment: .top)
        .background(.white.opacity(0.045), in: RoundedRectangle(cornerRadius: 20))
    }
}

struct SettingsView: View {
    @EnvironmentObject var game: GameState
    var body: some View {
        VStack(alignment: .leading, spacing: 22) {
            Button { game.screen = .menu } label: { Label("BACK", systemImage: "chevron.left") }.buttonStyle(.plain)
            Text("SETTINGS").font(.largeTitle.black())
            Toggle(isOn: $game.helperMode) {
                VStack(alignment: .leading) {
                    Text("Assembly helper").font(.headline)
                    Text("Adds highlighted next-actions and fictionalized explanations for players who don't know the systems.").foregroundStyle(.secondary)
                }
            }
            .tint(.orange)
            Divider()
            Text("Landscape-only UI • haptics and audio hooks come next.").foregroundStyle(.secondary)
            Spacer()
        }
        .padding(34)
        .frame(maxWidth: 700, alignment: .leading)
    }
}

struct DialogueOverlay: View {
    @EnvironmentObject var game: GameState
    var body: some View {
        ZStack {
            Color.black.opacity(0.55).ignoresSafeArea()
            VStack(alignment: .leading, spacing: 16) {
                Text("BURNER PHONE").font(.caption.monospaced().bold()).foregroundStyle(.orange)
                Text(game.dialogue[game.dialogueIndex]).font(.title3.weight(.semibold))
                HStack {
                    Spacer()
                    Button(game.dialogueIndex == game.dialogue.count - 1 ? "END CALL" : "CONTINUE") {
                        if game.dialogueIndex < game.dialogue.count - 1 { game.dialogueIndex += 1 } else { game.dialogueVisible = false; game.dialogueIndex = 0 }
                    }
                    .buttonStyle(UnderworldButtonStyle(primary: true))
                }
            }
            .padding(24)
            .frame(width: 560)
            .background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: 24))
            .overlay(RoundedRectangle(cornerRadius: 24).stroke(.orange.opacity(0.35)))
        }
    }
}

struct PlaceholderView: View {
    @EnvironmentObject var game: GameState
    let title: String; let subtitle: String; let symbol: String
    var body: some View {
        VStack(spacing: 18) {
            Image(systemName: symbol).font(.system(size: 52)).foregroundStyle(.orange)
            Text(title).font(.largeTitle.black())
            Text(subtitle).foregroundStyle(.secondary)
            Button("BACK TO HIDEOUT") { game.screen = .menu }.buttonStyle(UnderworldButtonStyle(primary: true))
        }
    }
}

struct MenuButton: View {
    let title: String; let subtitle: String; let symbol: String; var primary = false; let action: () -> Void
    var body: some View {
        Button(action: action) {
            HStack(spacing: 14) {
                Image(systemName: symbol).font(.title3).frame(width: 30)
                VStack(alignment: .leading, spacing: 2) { Text(title).font(.headline); Text(subtitle.uppercased()).font(.caption2.monospaced()).opacity(0.65) }
                Spacer(); Image(systemName: "chevron.right")
            }
            .padding(16)
        }
        .buttonStyle(UnderworldButtonStyle(primary: primary))
    }
}

struct UnderworldButtonStyle: ButtonStyle {
    var primary: Bool
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .foregroundStyle(primary ? Color.black : Color.white)
            .background(primary ? Color.orange : Color.white.opacity(configuration.isPressed ? 0.11 : 0.06), in: RoundedRectangle(cornerRadius: 14))
            .overlay(RoundedRectangle(cornerRadius: 14).stroke(primary ? Color.orange : Color.white.opacity(0.09)))
            .scaleEffect(configuration.isPressed ? 0.985 : 1)
    }
}

struct StatPill: View {
    let symbol: String; let value: String
    var body: some View { Label(value, systemImage: symbol).font(.caption.monospaced().bold()).padding(.horizontal, 10).padding(.vertical, 7).background(.white.opacity(0.06), in: Capsule()) }
}

struct FictionalWeaponSilhouette: View {
    let progress: Double
    var body: some View {
        GeometryReader { g in
            ZStack(alignment: .leading) {
                RoundedRectangle(cornerRadius: 12).fill(.white.opacity(0.06)).frame(width: g.size.width * 0.62, height: g.size.height * 0.22).offset(x: g.size.width * 0.16, y: g.size.height * 0.2)
                RoundedRectangle(cornerRadius: 8).fill(Color.orange.opacity(progress > 0 ? 0.85 : 0.12)).frame(width: g.size.width * 0.48, height: g.size.height * 0.16).offset(x: g.size.width * 0.2, y: g.size.height * 0.23)
                RoundedRectangle(cornerRadius: 7).fill(Color.white.opacity(progress > 0.25 ? 0.75 : 0.08)).frame(width: g.size.width * 0.08, height: g.size.height * 0.35).rotationEffect(.degrees(-8), anchor: .top).offset(x: g.size.width * 0.55, y: g.size.height * 0.38)
                Capsule().fill(Color.orange.opacity(progress > 0.5 ? 0.8 : 0.1)).frame(width: g.size.width * 0.24, height: g.size.height * 0.08).offset(x: g.size.width * 0.68, y: g.size.height * 0.27)
                RoundedRectangle(cornerRadius: 5).stroke(Color.white.opacity(progress > 0.75 ? 0.65 : 0.08), lineWidth: 7).frame(width: g.size.width * 0.17, height: g.size.height * 0.2).offset(x: g.size.width * 0.38, y: g.size.height * 0.39)
            }
        }
    }
}

struct GridPattern: View {
    var body: some View {
        Canvas { context, size in
            var path = Path()
            stride(from: 0.0, through: size.width, by: 28).forEach { x in path.move(to: .init(x: x, y: 0)); path.addLine(to: .init(x: x, y: size.height)) }
            stride(from: 0.0, through: size.height, by: 28).forEach { y in path.move(to: .init(x: 0, y: y)); path.addLine(to: .init(x: size.width, y: y)) }
            context.stroke(path, with: .color(.white.opacity(0.22)), lineWidth: 0.5)
        }
    }
}

extension Color {
    init(hex: UInt) { self.init(red: Double((hex >> 16) & 0xff) / 255, green: Double((hex >> 8) & 0xff) / 255, blue: Double(hex & 0xff) / 255) }
}
