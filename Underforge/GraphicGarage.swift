import SwiftUI

private struct GItem: Identifiable {
    let id: Int
    let name: String
    let icon: String
    let x: CGFloat
    let y: CGFloat
    let rot: Double
}

struct FullGraphicGarageView: View {
    @EnvironmentObject private var game: GameState
    @State private var selected: Int? = nil
    @State private var bag: Set<Int> = []
    @State private var removed: Set<Int> = []
    @State private var showDialogue = true
    private let capacity = 6

    private let items: [GItem] = [
        .init(id:0,name:"Разбитый контроллер",icon:"gamecontroller.fill",x:0.20,y:0.48,rot:-12),
        .init(id:1,name:"Телефон-донор",icon:"iphone.gen3",x:0.31,y:0.42,rot:8),
        .init(id:2,name:"Системная плата",icon:"cpu.fill",x:0.43,y:0.51,rot:-7),
        .init(id:3,name:"Видеокарта",icon:"memorychip.fill",x:0.55,y:0.44,rot:10),
        .init(id:4,name:"Камера",icon:"camera.fill",x:0.68,y:0.51,rot:-5),
        .init(id:5,name:"Наушники",icon:"headphones",x:0.27,y:0.62,rot:12),
        .init(id:6,name:"Блок питания",icon:"powerplug.fill",x:0.39,y:0.65,rot:-8),
        .init(id:7,name:"Мультиметр",icon:"gauge.with.dots.needle.67percent",x:0.51,y:0.64,rot:6),
        .init(id:8,name:"Кейс наушников",icon:"airpodspro.chargingcase.wireless.fill",x:0.63,y:0.63,rot:-8),
        .init(id:9,name:"Часы",icon:"applewatch",x:0.74,y:0.61,rot:13),
        .init(id:10,name:"Медная катушка",icon:"hurricane",x:0.35,y:0.74,rot:3),
        .init(id:11,name:"Планка памяти",icon:"rectangle.3.group.fill",x:0.59,y:0.74,rot:-5)
    ]

    var body: some View {
        GeometryReader { geo in
            ZStack {
                generatedGarageBackground

                ForEach(items) { item in
                    if !bag.contains(item.id) && !removed.contains(item.id) {
                        JunkCard(item: item, selected: selected == item.id)
                            .frame(width: 92, height: 70)
                            .rotationEffect(.degrees(item.rot))
                            .position(x: geo.size.width * item.x, y: geo.size.height * item.y)
                            .onTapGesture { withAnimation(.spring(response:0.2)) { selected = item.id } }
                    }
                }

                VStack(spacing: 0) {
                    HStack(alignment: .top) {
                        missionCard
                        Spacer()
                        exactActionHint
                    }
                    Spacer()
                    bottomHUD
                }
                .padding(10)

                if showDialogue && (game.currentTutorial?.id ?? 0) == 0 {
                    dialogue
                        .frame(width: min(420, geo.size.width * 0.43))
                        .position(x: geo.size.width * 0.75, y: geo.size.height * 0.26)
                }
            }
            .clipShape(RoundedRectangle(cornerRadius: 18))
            .overlay(RoundedRectangle(cornerRadius:18).stroke(Color.white.opacity(0.10)))
        }
    }

    private var generatedGarageBackground: some View {
        ZStack {
            Image("garage_interior")
                .resizable()
                .scaledToFill()
                .ignoresSafeArea()
            LinearGradient(colors:[Color.black.opacity(0.18),Color.black.opacity(0.48)],startPoint:.top,endPoint:.bottom)
            RadialGradient(colors:[Color.orange.opacity(0.12),Color.clear],center:.center,startRadius:20,endRadius:380)
        }
    }

    private var missionCard: some View {
        VStack(alignment:.leading,spacing:4) {
            Text("ОБУЧЕНИЕ  •  \((game.currentTutorial?.id ?? 0)+1)/18")
                .font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
            Text(missionTitle).font(.system(size:16,weight:.black,design:.rounded))
            Text(missionBody).font(.system(size:8,weight:.semibold)).foregroundStyle(.white.opacity(0.75)).lineLimit(3)
            if let step = game.currentTutorial {
                ProgressView(value:Double(game.tutorialProgress),total:Double(step.goal)).tint(.yellow).frame(width:220)
            }
        }
        .padding(11).frame(width:315,alignment:.leading)
        .background(.black.opacity(0.82),in:RoundedRectangle(cornerRadius:14))
        .overlay(RoundedRectangle(cornerRadius:14).stroke(.yellow.opacity(0.3)))
    }

    private var exactActionHint: some View {
        HStack(spacing:7) {
            Image(systemName:"hand.point.right.fill").foregroundStyle(.black)
            Text(nextActionText).font(.system(size:9,weight:.black,design:.rounded)).foregroundStyle(.black)
        }
        .padding(.horizontal,12).padding(.vertical,9)
        .background(.yellow,in:Capsule())
        .shadow(color:.yellow.opacity(0.35),radius:8)
    }

    private var nextActionText: String {
        if game.currentTutorial?.id == 2 { return "ЖМИ «СОРТИРОВАТЬ» — 5 РАЗ" }
        if game.currentTutorial?.id == 3 { return "ЖМИ «ВКЛЮЧИТЬ СТЕНД»" }
        guard let id = selected else { return "1. НАЖМИ НА ЛЮБУЮ ВЕЩЬ" }
        if bag.contains(id) { return "3. ВЕЩЬ В РЮКЗАКЕ → РАЗОБРАТЬ" }
        return "2. ВЕЩЬ ВЫБРАНА → ВЗЯТЬ"
    }

    private var missionTitle: String {
        switch game.currentTutorial?.id {
        case 0: "Возьми первую вещь"
        case 1: "Разбери три предмета"
        case 2: "Отсортируй пять деталей"
        case 3: "Запусти диагностический стенд"
        default: "Разбор завала"
        }
    }

    private var missionBody: String {
        switch game.currentTutorial?.id {
        case 0: "Предмет нельзя разобрать прямо на полу. Сначала выбери его, затем нажми «ВЗЯТЬ» — он попадёт в рюкзак."
        case 1: "Выбирай вещь → ВЗЯТЬ → нажми на её слот в рюкзаке → РАЗОБРАТЬ. Нужны три разные вещи."
        case 2: "Из разобранных вещей получено сырьё. Нажми «СОРТИРОВАТЬ» пять раз."
        case 3: "Материалы готовы. Запусти стенд — после этого откроется настоящий верстак."
        default: "Каждая вещь занимает один из шести слотов. Освобождай место разбором."
        }
    }

    private var bottomHUD: some View {
        HStack(alignment:.bottom,spacing:8) {
            VStack(alignment:.leading,spacing:5) {
                HStack {
                    Text("РЮКЗАК — СНАЧАЛА ВЗЯТЬ, ПОТОМ РАЗОБРАТЬ").font(.system(size:7,weight:.black,design:.monospaced))
                    Spacer()
                    Text("\(bag.count)/\(capacity)").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(bag.count>=capacity ? .red:.cyan)
                }
                HStack(spacing:5) {
                    ForEach(0..<capacity,id:\.self) { slot in
                        let ids = bag.sorted()
                        Button {
                            if slot < ids.count { selected = ids[slot] }
                        } label: {
                            ZStack {
                                RoundedRectangle(cornerRadius:8).fill(.black.opacity(0.76)).frame(width:50,height:46)
                                    .overlay(RoundedRectangle(cornerRadius:8).stroke(slot < ids.count && selected == ids[slot] ? .orange : .white.opacity(0.16), lineWidth:2))
                                if slot < ids.count, let item = items.first(where:{$0.id == ids[slot]}) {
                                    Image(systemName:item.icon).font(.system(size:22,weight:.bold)).foregroundStyle(selected == item.id ? .orange : .cyan)
                                } else {
                                    Image(systemName:"plus").foregroundStyle(.white.opacity(0.2))
                                }
                            }
                        }.buttonStyle(.plain)
                    }
                }
            }
            .padding(9).frame(width:365)
            .background(.black.opacity(0.88),in:RoundedRectangle(cornerRadius:13))
            Spacer()
            actionPanel
        }
        .padding(.bottom, 8)
    }

    @ViewBuilder private var actionPanel: some View {
        if game.currentTutorial?.id == 2 {
            GAction(title:"СОРТИРОВАТЬ",icon:"square.grid.2x2.fill",accent:.cyan){ game.sortScrap() }
        } else if game.currentTutorial?.id == 3 {
            GAction(title:"ВКЛЮЧИТЬ СТЕНД",icon:"waveform.path.ecg",accent:.green){ game.calibrateBench() }
        } else if let id = selected, bag.contains(id) {
            GAction(title:"РАЗОБРАТЬ",icon:"wrench.and.screwdriver.fill",accent:.orange){
                bag.remove(id); removed.insert(id); selected = nil; game.salvage()
            }
        } else if let id = selected, !removed.contains(id) {
            GAction(title:bag.count>=capacity ? "РЮКЗАК ПОЛОН" : "ВЗЯТЬ",icon:"hand.grab.fill",accent:bag.count>=capacity ? .red:.yellow,disabled:bag.count>=capacity){
                if bag.count < capacity {
                    bag.insert(id)
                    if !game.inspected { game.inspectPile() }
                }
            }
        } else {
            Text("ВЫБЕРИ ВЕЩЬ НА СТОЛЕ")
                .font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.white.opacity(0.65))
                .padding(12).background(.black.opacity(0.82),in:RoundedRectangle(cornerRadius:10))
        }
    }

    private var dialogue: some View {
        HStack(spacing:10) {
            Image("dialog_lisa")
                .resizable().scaledToFill()
                .frame(width:88,height:88)
                .clipShape(RoundedRectangle(cornerRadius:12))
                .overlay(RoundedRectangle(cornerRadius:12).stroke(.yellow.opacity(0.35)))
            VStack(alignment:.leading,spacing:5) {
                Text("ЛИСА").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
                Text("Смотри на жёлтую подсказку справа. Сначала ВЗЯТЬ. Пока вещь не лежит в рюкзаке — разобрать её нельзя.")
                    .font(.system(size:9,weight:.semibold)).foregroundStyle(.white.opacity(0.88)).fixedSize(horizontal:false,vertical:true)
                Button("ПОНЯТНО") { showDialogue = false }
                    .font(.system(size:8,weight:.black)).buttonStyle(.borderedProminent).tint(.yellow).foregroundStyle(.black)
            }
        }
        .padding(12).background(.black.opacity(0.93),in:RoundedRectangle(cornerRadius:16))
        .overlay(RoundedRectangle(cornerRadius:16).stroke(.yellow.opacity(0.35)))
    }
}

private struct JunkCard: View {
    let item:GItem
    let selected:Bool
    var body: some View {
        ZStack {
            RoundedRectangle(cornerRadius:12)
                .fill(LinearGradient(colors:[Color.white.opacity(0.13),Color.black.opacity(0.72)],startPoint:.top,endPoint:.bottom))
                .overlay(RoundedRectangle(cornerRadius:12).stroke(selected ? .yellow:.white.opacity(0.14),lineWidth:selected ? 3:1))
            Image(systemName:item.icon).font(.system(size:31,weight:.bold)).foregroundStyle(selected ? .yellow:.white.opacity(0.9))
            if item.id % 3 == 0 { Circle().fill(.red.opacity(0.75)).frame(width:7).offset(x:31,y:-24) }
        }
        .shadow(color:selected ? .yellow.opacity(0.4):.black.opacity(0.8),radius:8,y:5)
    }
}

private struct GAction: View {
    let title:String; let icon:String; let accent:Color; var disabled=false; let action:()->Void
    var body: some View {
        Button(action:action) {
            HStack(spacing:7) {
                Image(systemName:icon).font(.system(size:13,weight:.black))
                Text(title).font(.system(size:10,weight:.black))
            }
            .foregroundStyle(disabled ? .white.opacity(0.35):.black)
            .padding(.horizontal,18).padding(.vertical,13)
            .background(LinearGradient(colors:[accent.opacity(0.98),accent.opacity(0.72)],startPoint:.top,endPoint:.bottom),in:RoundedRectangle(cornerRadius:11))
            .shadow(color:accent.opacity(0.35),radius:10,y:3)
        }
        .buttonStyle(.plain).disabled(disabled)
    }
}
