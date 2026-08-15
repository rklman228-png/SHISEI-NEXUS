import SwiftUI

@main
struct UnderworldWorkshopApp: App {
    @StateObject private var game = GameState()
    var body: some Scene {
        WindowGroup { RootView().environmentObject(game).preferredColorScheme(.dark) }
    }
}

final class GameState: ObservableObject {
    enum Screen { case style, menu, tutorial, market, settings }
    enum TutorialStep: Int { case intro, scavenge, sort, assemble, contact, sell, done }

    struct Theme: Identifiable, Equatable {
        let id: String; let name: String; let subtitle: String; let accent: Color; let dark: Color
    }
    struct Material: Identifiable {
        let id = UUID(); let name: String; let icon: String; var amount: Int; let quality: String
    }
    struct Module: Identifiable {
        let id = UUID(); let name: String; let icon: String; var fitted: Bool
    }

    let themes: [Theme] = [
        .init(id:"red", name:"BLOOD RED", subtitle:"black steel / deep red", accent:Color(red:0.82,green:0.10,blue:0.12), dark:Color(red:0.12,green:0.025,blue:0.03)),
        .init(id:"gold", name:"BLACK GOLD", subtitle:"charcoal / warm gold", accent:Color(red:0.95,green:0.60,blue:0.12), dark:Color(red:0.10,green:0.075,blue:0.025)),
        .init(id:"ice", name:"COLD STEEL", subtitle:"graphite / electric blue", accent:Color(red:0.18,green:0.62,blue:0.95), dark:Color(red:0.025,green:0.07,blue:0.12)),
        .init(id:"violet", name:"NIGHT VIOLET", subtitle:"black / ultraviolet", accent:Color(red:0.58,green:0.27,blue:0.95), dark:Color(red:0.07,green:0.025,blue:0.12))
    ]

    @Published var screen: Screen = .style
    @Published var selectedTheme: Theme? = nil
    @Published var styleLocked = false
    @Published var helperMode = true
    @Published var tutorial: TutorialStep = .intro
    @Published var cash = 32
    @Published var reputation = 0
    @Published var heat = 0
    @Published var scrapSearched = false
    @Published var sorted = false
    @Published var modules: [Module] = [
        .init(name:"Core shell",icon:"rectangle.3.group",fitted:false),
        .init(name:"Motion unit",icon:"waveform.path",fitted:false),
        .init(name:"Grip body",icon:"hand.raised",fitted:false),
        .init(name:"Feed block",icon:"square.stack.3d.down.right",fitted:false)
    ]
    @Published var materials: [Material] = [
        .init(name:"Scrap steel",icon:"square.stack.3d.up",amount:0,quality:"rough"),
        .init(name:"Polymer chunks",icon:"hexagon",amount:0,quality:"mixed"),
        .init(name:"Spring bundle",icon:"scribble.variable",amount:0,quality:"salvaged"),
        .init(name:"Fasteners",icon:"circle.grid.cross",amount:0,quality:"random")
    ]
    @Published var dialogueIndex = 0
    let dialogue = [
        "Milo: Found your number on a note taped under a bus stop.",
        "You: Then whoever wrote it has terrible handwriting.",
        "Milo: I need one cheap piece. Nothing fancy. Show me you can finish a job.",
        "You: Bring cash. I don't do favors on night one."
    ]

    var accent: Color { selectedTheme?.accent ?? .orange }
    var themeDark: Color { selectedTheme?.dark ?? Color(red:0.08,green:0.08,blue:0.09) }
    var buildProgress: Double { Double(modules.filter(\.fitted).count) / Double(modules.count) }
    var tutorialTitle: String {
        switch tutorial {
        case .intro: return "WAKE UP THE BENCH"
        case .scavenge: return "FIND SOMETHING USEFUL"
        case .sort: return "SORT THE JUNK"
        case .assemble: return "BUILD THE FIRST PROTOTYPE"
        case .contact: return "ANSWER THE BURNER"
        case .sell: return "CLOSE THE FIRST DEAL"
        case .done: return "TUTORIAL COMPLETE"
        }
    }
    var helperText: String {
        switch tutorial {
        case .intro: return "Read the note, then start with whatever is lying around."
        case .scavenge: return "Search the pile. Early game is hands-on: no waiting timers."
        case .sort: return "Separate usable fictional material categories before working at the bench."
        case .assemble: return "Fit the four abstract modules. Real-world construction details are intentionally omitted."
        case .contact: return "Take Milo's call. Contacts unlock work, suppliers and complications."
        case .sell: return "Deliver the prototype and take the first payment."
        case .done: return "The city is open. Your workshop style is permanently locked to this save."
        }
    }

    func lockStyle(_ theme: Theme) { selectedTheme = theme; styleLocked = true; screen = .tutorial }
    func begin() { if styleLocked { screen = tutorial == .done ? .menu : .tutorial } }
    func advanceIntro() { guard tutorial == .intro else { return }; tutorial = .scavenge }
    func scavenge() {
        guard tutorial == .scavenge else { return }
        scrapSearched = true
        for i in materials.indices { materials[i].amount = [4,3,2,5][i] }
        tutorial = .sort
    }
    func sortJunk() { guard tutorial == .sort else { return }; sorted = true; tutorial = .assemble }
    func fit(_ module: Module) {
        guard tutorial == .assemble, let i = modules.firstIndex(where:{$0.id == module.id}), !modules[i].fitted else { return }
        guard let m = materials.firstIndex(where:{$0.amount > 0}) else { return }
        materials[m].amount -= 1; modules[i].fitted = true
        if buildProgress >= 1 { tutorial = .contact }
    }
    func nextDialogue() {
        guard tutorial == .contact else { return }
        if dialogueIndex < dialogue.count - 1 { dialogueIndex += 1 } else { dialogueIndex = 0; tutorial = .sell }
    }
    func sellFirst() { guard tutorial == .sell else { return }; cash += 58; reputation += 1; heat += 1; tutorial = .done }
    func finishTutorial() { guard tutorial == .done else { return }; screen = .menu }
}

struct RootView: View {
    @EnvironmentObject var game: GameState
    var body: some View {
        ZStack {
            LinearGradient(colors:[Color(red:0.025,green:0.03,blue:0.04), game.themeDark], startPoint:.topLeading, endPoint:.bottomTrailing).ignoresSafeArea()
            switch game.screen {
            case .style: StylePickerView()
            case .menu: MainMenuView()
            case .tutorial: TutorialView()
            case .market: Placeholder(title:"BACK-ALLEY MARKET", text:"Unlocked after the tutorial. Suppliers, rotating stock and price pressure will live here.")
            case .settings: SettingsView()
            }
        }.fontDesign(.rounded)
    }
}

struct StylePickerView: View {
    @EnvironmentObject var game: GameState
    @State private var candidate: GameState.Theme?
    @State private var confirm = false
    var body: some View {
        HStack(spacing:28) {
            VStack(alignment:.leading,spacing:16) {
                Text("PICK YOUR SIGNATURE").font(.system(size:44,weight:.black))
                Text("This colors the workshop, UI accents and cosmetic weapon finishes for this save.").foregroundStyle(.secondary)
                Text("YOU CANNOT CHANGE IT LATER").font(.caption.monospaced().bold()).foregroundStyle(candidate?.accent ?? .secondary)
                Spacer()
                if let c = candidate {
                    WeaponPreview(accent:c.accent).frame(height:190)
                    Text(c.name).font(.title2.black()).foregroundStyle(c.accent)
                    Text(c.subtitle.uppercased()).font(.caption.monospaced()).foregroundStyle(.secondary)
                }
            }.frame(maxWidth:.infinity,alignment:.leading)
            VStack(spacing:11) {
                ForEach(game.themes) { theme in
                    Button { candidate = theme } label: {
                        HStack { Circle().fill(theme.accent).frame(width:18,height:18); VStack(alignment:.leading){Text(theme.name).font(.headline);Text(theme.subtitle).font(.caption).opacity(0.65)}; Spacer(); if candidate == theme { Image(systemName:"checkmark.circle.fill").foregroundStyle(theme.accent) } }.padding(15)
                    }.buttonStyle(CardButtonStyle())
                }
                Button("LOCK STYLE") { if candidate != nil { confirm = true } }.disabled(candidate == nil).buttonStyle(AccentButtonStyle(accent:candidate?.accent ?? .gray))
            }.frame(width:380)
        }.padding(34)
        .alert("Lock this style?", isPresented:$confirm) {
            Button("Cancel",role:.cancel){}
            Button("Lock forever",role:.destructive){ if let c = candidate { game.lockStyle(c) } }
        } message:{ Text("This choice is permanent for this save. Starting a new save is the only way to pick another style.") }
    }
}

struct TutorialView: View {
    @EnvironmentObject var game: GameState
    var body: some View {
        HStack(spacing:16) {
            VStack(spacing:14) {
                HStack { Text("NIGHT 01 / TUTORIAL").font(.caption.monospaced().bold()).foregroundStyle(game.accent); Spacer(); StatPill(text:"$\(game.cash)"); StatPill(text:"REP \(game.reputation)"); StatPill(text:"HEAT \(game.heat)") }
                VStack(alignment:.leading,spacing:12) {
                    Text(game.tutorialTitle).font(.title2.black())
                    WeaponPreview(accent:game.accent, progress:game.buildProgress).frame(maxWidth:.infinity,maxHeight:.infinity)
                    ProgressView(value:Double(game.tutorial.rawValue), total:Double(GameState.TutorialStep.done.rawValue)).tint(game.accent)
                }.padding(18).background(.white.opacity(0.045),in:RoundedRectangle(cornerRadius:22))
                if game.helperMode { HStack{Image(systemName:"lightbulb.fill").foregroundStyle(game.accent);Text(game.helperText).font(.footnote.weight(.semibold));Spacer()}.padding(12).background(.white.opacity(0.05),in:RoundedRectangle(cornerRadius:14)) }
            }
            VStack(spacing:12) {
                StepCard(title:"OBJECTIVE",accent:game.accent){ objective }
                StepCard(title:"MATERIALS",accent:game.accent){ materials }
            }.frame(width:360)
        }.padding(18)
    }

    @ViewBuilder var objective: some View {
        switch game.tutorial {
        case .intro: Button("READ NOTE & START"){game.advanceIntro()}.buttonStyle(AccentButtonStyle(accent:game.accent))
        case .scavenge: Button("SEARCH THE JUNK PILE"){game.scavenge()}.buttonStyle(AccentButtonStyle(accent:game.accent))
        case .sort: Button("SORT USABLE SCRAP"){game.sortJunk()}.buttonStyle(AccentButtonStyle(accent:game.accent))
        case .assemble:
            VStack(spacing:8){ForEach(game.modules){m in Button{game.fit(m)}label:{HStack{Image(systemName:m.fitted ? "checkmark.seal.fill":m.icon);Text(m.name);Spacer();Text(m.fitted ? "FIT":"BUILD").font(.caption.monospaced().bold())}.padding(10)}.buttonStyle(CardButtonStyle())}}
        case .contact:
            VStack(alignment:.leading,spacing:12){Text(game.dialogue[game.dialogueIndex]).font(.headline);Button(game.dialogueIndex == game.dialogue.count-1 ? "END CALL":"CONTINUE"){game.nextDialogue()}.buttonStyle(AccentButtonStyle(accent:game.accent))}
        case .sell: VStack(alignment:.leading,spacing:10){Text("MILO / FIRST ORDER").font(.caption.monospaced()).foregroundStyle(.secondary);Text("Offer: $58").font(.title2.black());Button("DELIVER & TAKE CASH"){game.sellFirst()}.buttonStyle(AccentButtonStyle(accent:game.accent))}
        case .done: VStack(alignment:.leading,spacing:10){Text("Milo paid. A supplier contact appeared on your burner. The city map and black market are now available.").foregroundStyle(.secondary);Button("ENTER THE UNDERWORLD"){game.finishTutorial()}.buttonStyle(AccentButtonStyle(accent:game.accent))}
        }
    }

    var materials: some View {
        VStack(spacing:7){ForEach(game.materials){m in HStack{Image(systemName:m.icon).foregroundStyle(game.accent).frame(width:24);VStack(alignment:.leading){Text(m.name).font(.subheadline.bold());Text(m.quality.uppercased()).font(.caption2.monospaced()).foregroundStyle(.secondary)};Spacer();Text("×\(m.amount)").font(.headline.monospaced())}.padding(7).background(.black.opacity(0.14),in:RoundedRectangle(cornerRadius:10))}}
    }
}

struct MainMenuView: View {
    @EnvironmentObject var game: GameState
    var body: some View {
        HStack(spacing:30){
            VStack(alignment:.leading,spacing:12){Text("UNDERWORLD").font(.system(size:52,weight:.black));Text("WORKSHOP").font(.title2.monospaced().bold()).foregroundStyle(game.accent).tracking(7);Text("The tutorial is complete. From here, progression opens into suppliers, jobs, neighborhoods and workshop upgrades.").foregroundStyle(.secondary);Spacer();HStack{StatPill(text:"$\(game.cash)");StatPill(text:"REP \(game.reputation)");StatPill(text:"HEAT \(game.heat)")}}
            VStack(spacing:11){MenuButton(title:"WORKSHOP",accent:game.accent){game.screen = .tutorial};MenuButton(title:"BLACK MARKET",accent:game.accent){game.screen = .market};MenuButton(title:"SETTINGS",accent:game.accent){game.screen = .settings}}.frame(width:350)
        }.padding(34)
    }
}

struct SettingsView: View {
    @EnvironmentObject var game: GameState
    var body: some View { VStack(alignment:.leading,spacing:20){Button("‹ BACK"){game.screen = .menu}.buttonStyle(.plain);Text("SETTINGS").font(.largeTitle.black());Toggle("Assembly helper",isOn:$game.helperMode).tint(game.accent);HStack{Text("SAVE STYLE");Spacer();Text(game.selectedTheme?.name ?? "UNSET").foregroundStyle(game.accent)}.padding().background(.white.opacity(0.05),in:RoundedRectangle(cornerRadius:14));Text("Style is locked for this save.").font(.caption).foregroundStyle(.secondary);Spacer()}.padding(34).frame(maxWidth:720,alignment:.leading) }
}

struct Placeholder: View {
    @EnvironmentObject var game: GameState; let title:String; let text:String
    var body: some View { VStack(spacing:16){Text(title).font(.largeTitle.black());Text(text).foregroundStyle(.secondary).multilineTextAlignment(.center).frame(maxWidth:560);Button("BACK"){game.screen = .menu}.buttonStyle(AccentButtonStyle(accent:game.accent))}.padding(40) }
}

struct WeaponPreview: View {
    let accent: Color; var progress: Double = 1
    var body: some View { GeometryReader{g in ZStack{RoundedRectangle(cornerRadius:24).fill(.black.opacity(0.23));GridPattern().opacity(0.16);ZStack(alignment:.leading){RoundedRectangle(cornerRadius:10).fill(Color.white.opacity(0.12)).frame(width:g.size.width*0.58,height:g.size.height*0.20).offset(x:g.size.width*0.18,y:g.size.height*0.23);RoundedRectangle(cornerRadius:8).fill(accent.opacity(progress > 0 ? 0.92:0.18)).frame(width:g.size.width*0.43,height:g.size.height*0.13).offset(x:g.size.width*0.22,y:g.size.height*0.265);RoundedRectangle(cornerRadius:7).fill(accent.opacity(progress > 0.25 ? 0.72:0.10)).frame(width:g.size.width*0.075,height:g.size.height*0.34).rotationEffect(.degrees(-8)).offset(x:g.size.width*0.53,y:g.size.height*0.39);RoundedRectangle(cornerRadius:7).fill(.white.opacity(progress > 0.5 ? 0.42:0.06)).frame(width:g.size.width*0.10,height:g.size.height*0.30).offset(x:g.size.width*0.40,y:g.size.height*0.39);Capsule().fill(accent.opacity(progress > 0.75 ? 0.85:0.08)).frame(width:g.size.width*0.20,height:g.size.height*0.07).offset(x:g.size.width*0.65,y:g.size.height*0.29)}}}.overlay(alignment:.bottomTrailing){Text("FICTIONAL VECTOR PROTOTYPE").font(.caption2.monospaced()).foregroundStyle(.secondary).padding(12)} }
}

struct GridPattern: View { var body: some View { Canvas{ctx,size in let step:CGFloat=24;var p=Path();for x in stride(from:0,through:size.width,by:step){p.move(to:CGPoint(x:x,y:0));p.addLine(to:CGPoint(x:x,y:size.height))};for y in stride(from:0,through:size.height,by:step){p.move(to:CGPoint(x:0,y:y));p.addLine(to:CGPoint(x:size.width,y:y))};ctx.stroke(p,with:.color(.white.opacity(0.15)),lineWidth:0.5)} } }
struct StatPill: View { let text:String; var body: some View{Text(text).font(.caption.monospaced().bold()).padding(.horizontal,10).padding(.vertical,7).background(.white.opacity(0.06),in:Capsule())} }
struct StepCard<Content:View>: View { let title:String; let accent:Color; @ViewBuilder let content:Content; init(title:String,accent:Color,@ViewBuilder content:()->Content){self.title=title;self.accent=accent;self.content=content()} var body: some View{VStack(alignment:.leading,spacing:10){Text(title).font(.caption.monospaced().bold()).foregroundStyle(accent);content}.padding(14).frame(maxWidth:.infinity,alignment:.leading).background(.white.opacity(0.045),in:RoundedRectangle(cornerRadius:18))} }
struct MenuButton: View { let title:String; let accent:Color; let action:()->Void; var body: some View{Button(action:action){HStack{Text(title).font(.headline);Spacer();Image(systemName:"chevron.right")}.padding(15)}.buttonStyle(CardButtonStyle(accent:accent))} }
struct CardButtonStyle: ButtonStyle { var accent:Color = .white; func makeBody(configuration:Configuration)->some View{configuration.label.foregroundStyle(.white).background(.white.opacity(configuration.isPressed ? 0.11:0.06),in:RoundedRectangle(cornerRadius:14)).overlay(RoundedRectangle(cornerRadius:14).stroke(accent.opacity(0.18)))} }
struct AccentButtonStyle: ButtonStyle { let accent:Color; func makeBody(configuration:Configuration)->some View{configuration.label.font(.headline).foregroundStyle(.black).frame(maxWidth:.infinity).padding(13).background(accent.opacity(configuration.isPressed ? 0.75:1),in:RoundedRectangle(cornerRadius:14)).scaleEffect(configuration.isPressed ? 0.985:1)} }
