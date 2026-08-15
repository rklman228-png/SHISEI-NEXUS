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
                NewGameShellView()
                    .transition(.opacity.combined(with: .scale(scale: 0.985)))
            } else {
                StartView()
                    .transition(.opacity)
            }
        }
        .animation(.easeInOut(duration: 0.28), value: game.inSession)
    }
}

struct NewGameShellView: View {
    @EnvironmentObject private var game: GameState

    var body: some View {
        GeometryReader { geo in
            VStack(spacing: 6) {
                HStack(spacing: 8) {
                    HStack(spacing: 7) {
                        Circle().fill(ForgePalette.acid).frame(width: 6,height: 6)
                        Text("UNDERFORGE").font(.system(size:12,weight:.black,design:.rounded)).tracking(1.2)
                        Text("// \(game.shiftClock)").font(.system(size:9,weight:.bold,design:.monospaced)).foregroundStyle(ForgePalette.muted)
                    }
                    Spacer()
                    compactStat("eurosign", "\(game.credits)", ForgePalette.acid)
                    compactStat("star.fill", "\(game.reputation)", ForgePalette.amber)
                    Menu {
                        Button("Мастерская") { game.section = .workshop }
                        Button("Заказы") { game.section = .orders }
                        Button("Рынок") { game.section = .market }
                        Button("Шкаф") { game.section = .locker }
                    } label: {
                        Image(systemName:"square.grid.2x2.fill").padding(9).background(ForgePalette.raised,in:RoundedRectangle(cornerRadius:9))
                    }
                    Button { game.leaveToMenu() } label: {
                        Image(systemName:"rectangle.portrait.and.arrow.right").padding(9).background(ForgePalette.raised,in:RoundedRectangle(cornerRadius:9))
                    }.buttonStyle(.plain)
                }
                .padding(.horizontal,12)
                .frame(height:42)
                .background(LinearGradient(colors:[Color.black.opacity(0.94),Color(red:0.035,green:0.055,blue:0.075).opacity(0.94)],startPoint:.leading,endPoint:.trailing),in:RoundedRectangle(cornerRadius:14))
                .overlay(RoundedRectangle(cornerRadius:14).stroke(Color.cyan.opacity(0.12)))

                Group {
                    if game.section == .workshop {
                        if game.benchOnline { FullGraphicBenchView() } else { FullGraphicGarageView() }
                    } else {
                        HStack(spacing:8) {
                            VStack(spacing:6) {
                                ForEach(GameSection.allCases) { s in
                                    Button { game.section=s } label: {
                                        HStack { Image(systemName:s.icon); Text(s.rawValue).font(.system(size:9,weight:.bold)); Spacer() }
                                            .padding(10)
                                            .background(game.section==s ? ForgePalette.raised:Color.clear,in:RoundedRectangle(cornerRadius:9))
                                    }.buttonStyle(.plain)
                                }
                                Spacer()
                            }
                            .frame(width:130)
                            .padding(8)
                            .background(ForgePalette.panel.opacity(0.94),in:RoundedRectangle(cornerRadius:14))
                            Group {
                                switch game.section {
                                case .orders: OrdersView()
                                case .market: MarketView()
                                case .locker: LockerView()
                                case .workshop: EmptyView()
                                }
                            }
                            .frame(maxWidth:.infinity,maxHeight:.infinity)
                        }
                    }
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .clipped()
            }
            .padding(.horizontal, 8)
            .padding(.top, 6)
            .padding(.bottom, max(6, geo.safeAreaInsets.bottom + 2))
        }
    }

    private func compactStat(_ icon:String,_ value:String,_ tint:Color)->some View {
        HStack(spacing:5){Image(systemName:icon).foregroundStyle(tint);Text(value).font(.system(size:11,weight:.black,design:.monospaced))}
            .padding(.horizontal,9).padding(.vertical,7)
            .background(ForgePalette.raised,in:RoundedRectangle(cornerRadius:9))
    }
}
