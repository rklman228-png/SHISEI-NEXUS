import SwiftUI

private struct UFJunk: Identifiable {
    let id:Int
    let name:String
    let kind:Int
    let x:CGFloat
    let y:CGFloat
    let rot:Double
}

struct FullGraphicGarageView: View {
    @EnvironmentObject private var game:GameState
    @State private var selected:Int? = nil
    @State private var bag:Set<Int> = []
    @State private var removed:Set<Int> = []
    @State private var showDialogue=true
    private let capacity=6
    private let items:[UFJunk] = [
        .init(id:0,name:"Разбитый контроллер",kind:0,x:0.22,y:0.47,rot:-12), .init(id:1,name:"Телефон-донор",kind:1,x:0.33,y:0.42,rot:8),
        .init(id:2,name:"Системная плата",kind:2,x:0.45,y:0.50,rot:-7), .init(id:3,name:"Видеокарта",kind:3,x:0.57,y:0.44,rot:10),
        .init(id:4,name:"Камера",kind:4,x:0.69,y:0.51,rot:-5), .init(id:5,name:"Наушники",kind:5,x:0.28,y:0.61,rot:12),
        .init(id:6,name:"Блок питания",kind:6,x:0.40,y:0.64,rot:-8), .init(id:7,name:"Мультиметр",kind:7,x:0.53,y:0.63,rot:6),
        .init(id:8,name:"Кейс наушников",kind:8,x:0.64,y:0.62,rot:-8), .init(id:9,name:"Часы",kind:9,x:0.74,y:0.60,rot:13),
        .init(id:10,name:"Медная катушка",kind:10,x:0.36,y:0.73,rot:3), .init(id:11,name:"Планка памяти",kind:11,x:0.60,y:0.73,rot:-5)
    ]

    var body: some View {
        GeometryReader { geo in
            ZStack {
                GarageBackdrop()
                GarageMissionCard(game:game).frame(maxWidth:.infinity,maxHeight:.infinity,alignment:.topLeading).padding(10)
                ForEach(items) { item in
                    if !bag.contains(item.id) && !removed.contains(item.id) {
                        JunkVisual(kind:item.kind,selected:selected==item.id)
                            .frame(width:92,height:72)
                            .rotationEffect(.degrees(item.rot))
                            .position(x:geo.size.width*item.x,y:geo.size.height*item.y)
                            .onTapGesture { withAnimation(.spring(response:0.22)){selected=item.id} }
                    }
                }
                GarageBottomHUD(items:items,bag:$bag,removed:$removed,selected:$selected,game:game,capacity:capacity)
                    .frame(maxWidth:.infinity,maxHeight:.infinity,alignment:.bottom).padding(10)
                if showDialogue && (game.currentTutorial?.id ?? 0)==0 {
                    LisaDialogue { showDialogue=false }
                        .frame(width:min(390,geo.size.width*0.42))
                        .position(x:geo.size.width*0.76,y:geo.size.height*0.27)
                }
            }
            .clipShape(RoundedRectangle(cornerRadius:18))
            .overlay(RoundedRectangle(cornerRadius:18).stroke(Color.white.opacity(0.10)))
        }
    }
}

private struct GarageMissionCard: View {
    @ObservedObject var game:GameState
    var body: some View {
        VStack(alignment:.leading,spacing:4) {
            Text("ОБУЧЕНИЕ  •  \((game.currentTutorial?.id ?? 0)+1)/18").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
            Text(title).font(.system(size:16,weight:.black,design:.rounded))
            Text(bodyText).font(.system(size:8,weight:.semibold)).foregroundStyle(.white.opacity(0.68)).lineLimit(2)
            if let step=game.currentTutorial { ProgressView(value:Double(game.tutorialProgress),total:Double(step.goal)).tint(.yellow).frame(width:210) }
        }
        .padding(12).frame(width:300,alignment:.leading)
        .background(.black.opacity(0.80),in:RoundedRectangle(cornerRadius:14))
        .overlay(RoundedRectangle(cornerRadius:14).stroke(.yellow.opacity(0.28)))
    }
    private var title:String { switch game.currentTutorial?.id { case 0:"Найди первую полезную вещь"; case 1:"Разбери три предмета"; case 2:"Отсортируй детали"; case 3:"Запусти диагностический стенд"; default:"Мастерская открыта" } }
    private var bodyText:String { switch game.currentTutorial?.id { case 0:"Нажми на отдельный предмет в завале — он подсветится."; case 1:"Возьми предмет в рюкзак, затем разбери его через нижнюю панель."; case 2:"Переработай извлечённые детали в материалы."; case 3:"Нажми зелёную кнопку запуска стенда."; default:"Работай с предметами по одному и освобождай ограниченный рюкзак." } }
}

private struct GarageBottomHUD: View {
    let items:[UFJunk]
    @Binding var bag:Set<Int>
    @Binding var removed:Set<Int>
    @Binding var selected:Int?
    @ObservedObject var game:GameState
    let capacity:Int

    var body: some View {
        HStack(alignment:.bottom,spacing:8) {
            backpack
            Spacer()
            action
        }
    }
    private var backpack: some View {
        VStack(alignment:.leading,spacing:5) {
            HStack { Text("РЮКЗАК").font(.system(size:7,weight:.black,design:.monospaced)); Spacer(); Text("\(bag.count)/\(capacity)").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(bag.count>=capacity ? .red:.cyan) }
            HStack(spacing:5) {
                ForEach(0..<capacity,id:\.self) { slot in
                    let ids=bag.sorted()
                    Button { if slot<ids.count { selected=ids[slot] } } label: {
                        ZStack {
                            RoundedRectangle(cornerRadius:8).fill(.black.opacity(0.66)).frame(width:50,height:48).overlay(RoundedRectangle(cornerRadius:8).stroke(.white.opacity(0.14)))
                            if slot<ids.count, let item=items.first(where:{$0.id==ids[slot]}) { JunkVisual(kind:item.kind,selected:selected==item.id).padding(4) }
                            else { Image(systemName:"plus").foregroundStyle(.white.opacity(0.22)) }
                        }
                    }.buttonStyle(.plain)
                }
            }
        }.padding(9).frame(width:345).background(.black.opacity(0.84),in:RoundedRectangle(cornerRadius:13))
    }
    @ViewBuilder private var action: some View {
        if game.currentTutorial?.id == 2 {
            UFAction(title:"СОРТИРОВАТЬ",icon:"square.grid.2x2.fill",accent:.cyan){game.sortScrap()}
        } else if game.currentTutorial?.id == 3 {
            UFAction(title:"ВКЛЮЧИТЬ СТЕНД",icon:"waveform.path.ecg",accent:.green){game.calibrateBench()}
        } else if let id=selected, bag.contains(id) {
            UFAction(title:"РАЗОБРАТЬ",icon:"wrench.and.screwdriver.fill",accent:.orange){bag.remove(id);removed.insert(id);selected=nil;game.salvage()}
        } else if let id=selected, !removed.contains(id) {
            UFAction(title:bag.count>=capacity ? "РЮКЗАК ПОЛОН":"ВЗЯТЬ",icon:"hand.grab.fill",accent:bag.count>=capacity ? .red:.yellow,disabled:bag.count>=capacity){if bag.count<capacity {bag.insert(id);if !game.inspected {game.inspectPile()}}}
        } else {
            Text("НАЖМИ НА ПРЕДМЕТ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.white.opacity(0.55)).padding(12).background(.black.opacity(0.78),in:RoundedRectangle(cornerRadius:10))
        }
    }
}

private struct LisaDialogue: View {
    let close:()->Void
    var body: some View {
        HStack(spacing:10) {
            ZStack { Circle().fill(LinearGradient(colors:[.orange,.brown],startPoint:.top,endPoint:.bottom)).frame(width:70,height:70); Image(systemName:"person.crop.circle.fill").font(.system(size:58)).foregroundStyle(.white.opacity(0.9)); Image(systemName:"eyeglasses").font(.system(size:22,weight:.black)).offset(y:-22) }
            VStack(alignment:.leading,spacing:5) {
                Text("ЛИСА").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
                Text("Не жми на всю кучу. Выбери одну вещь, положи её в рюкзак и разбери отдельно. Тут каждая железка может оказаться полезной.").font(.system(size:9,weight:.semibold)).foregroundStyle(.white.opacity(0.84)).fixedSize(horizontal:false,vertical:true)
                Button("ПОНЯТНО",action:close).font(.system(size:8,weight:.black)).buttonStyle(.borderedProminent).tint(.yellow).foregroundStyle(.black)
            }
        }.padding(12).background(.black.opacity(0.92),in:RoundedRectangle(cornerRadius:16)).overlay(RoundedRectangle(cornerRadius:16).stroke(.yellow.opacity(0.35)))
    }
}

private struct JunkVisual: View {
    let kind:Int
    let selected:Bool
    var body: some View {
        ZStack {
            visual
            if selected { RoundedRectangle(cornerRadius:10).stroke(.yellow,lineWidth:2).padding(-4).shadow(color:.yellow.opacity(0.55),radius:8) }
        }.shadow(color:.black.opacity(0.85),radius:8,y:5)
    }
    @ViewBuilder private var visual: some View {
        switch kind {
        case 0: controller
        case 1: phone
        case 2: board
        case 3: gpu
        case 4: camera
        case 5: headphones
        case 6: psu
        case 7: meter
        case 8: earbuds
        case 9: watch
        case 10: coil
        default: ram
        }
    }
    private var controller: some View { ZStack{Capsule().fill(LinearGradient(colors:[.gray.opacity(0.9),.black],startPoint:.top,endPoint:.bottom)).frame(width:86,height:48);Circle().fill(.black).frame(width:22).offset(x:-22);Circle().fill(.black).frame(width:18).offset(x:21,y:8);ForEach(0..<4,id:\.self){i in Circle().fill([Color.red,.blue,.green,.yellow][i]).frame(width:6).offset(x:CGFloat(18+(i%2)*9),y:CGFloat(-10+(i/2)*9))}} }
    private var phone: some View { RoundedRectangle(cornerRadius:10).fill(.black).frame(width:44,height:72).overlay(RoundedRectangle(cornerRadius:8).fill(LinearGradient(colors:[.blue.opacity(0.35),.black],startPoint:.top,endPoint:.bottom)).padding(4)).overlay(Path{p in p.move(to:.init(x:12,y:12));p.addLine(to:.init(x:30,y:55));p.move(to:.init(x:36,y:15));p.addLine(to:.init(x:9,y:44))}.stroke(.white.opacity(0.6),lineWidth:1)) }
    private var board: some View { ZStack{RoundedRectangle(cornerRadius:5).fill(Color.green.opacity(0.55)).frame(width:78,height:52);ForEach(0..<8,id:\.self){i in RoundedRectangle(cornerRadius:2).fill(i%3==0 ? .black:.yellow.opacity(0.6)).frame(width:12,height:9).offset(x:CGFloat((i%4)*18-27),y:CGFloat((i/4)*22-11))}} }
    private var gpu: some View { ZStack{RoundedRectangle(cornerRadius:6).fill(Color.gray.opacity(0.5)).frame(width:88,height:50);HStack(spacing:8){ForEach(0..<2,id:\.self){_ in ZStack{Circle().fill(.black).frame(width:33);ForEach(0..<6,id:\.self){i in Capsule().fill(.gray).frame(width:5,height:14).rotationEffect(.degrees(Double(i)*60)).offset(y:-8)}}}} }
    private var camera: some View { ZStack{RoundedRectangle(cornerRadius:7).fill(.black).frame(width:70,height:48);Circle().fill(.gray.opacity(0.5)).frame(width:36);Circle().fill(.black).frame(width:23);Circle().fill(.blue.opacity(0.35)).frame(width:13)} }
    private var headphones: some View { ZStack{Circle().trim(from:0.15,to:0.85).stroke(.gray,lineWidth:8).frame(width:58,height:58);RoundedRectangle(cornerRadius:8).fill(.black).frame(width:16,height:30).offset(x:-27,y:10);RoundedRectangle(cornerRadius:8).fill(.black).frame(width:16,height:30).offset(x:27,y:10)} }
    private var psu: some View { ZStack{RoundedRectangle(cornerRadius:5).fill(Color.gray.opacity(0.55)).frame(width:68,height:58);Circle().stroke(.black,lineWidth:5).frame(width:42);ForEach(0..<6,id:\.self){i in Capsule().fill(.black).frame(width:4,height:36).rotationEffect(.degrees(Double(i)*30))}} }
    private var meter: some View { ZStack{RoundedRectangle(cornerRadius:8).fill(.yellow).frame(width:46,height:72);RoundedRectangle(cornerRadius:3).fill(.black).frame(width:32,height:18).offset(y:-20);Circle().fill(.black).frame(width:22).offset(y:14);Circle().fill(.gray).frame(width:10).offset(y:14)} }
    private var earbuds: some View { RoundedRectangle(cornerRadius:14).fill(.white.opacity(0.85)).frame(width:52,height:42).overlay(HStack(spacing:7){Circle().fill(.gray).frame(width:9);Circle().fill(.gray).frame(width:9)}) }
    private var watch: some View { VStack(spacing:0){RoundedRectangle(cornerRadius:4).fill(.black).frame(width:20,height:20);RoundedRectangle(cornerRadius:6).fill(.black).frame(width:36,height:34).overlay(RoundedRectangle(cornerRadius:5).fill(.blue.opacity(0.25)).padding(4));RoundedRectangle(cornerRadius:4).fill(.black).frame(width:20,height:20)} }
    private var coil: some View { ZStack{ForEach(0..<5,id:\.self){i in Circle().stroke(.orange,lineWidth:3).frame(width:CGFloat(54-i*7),height:CGFloat(54-i*7))}} }
    private var ram: some View { ZStack{RoundedRectangle(cornerRadius:3).fill(Color.green.opacity(0.6)).frame(width:82,height:24);ForEach(0..<6,id:\.self){i in RoundedRectangle(cornerRadius:2).fill(.black).frame(width:9,height:13).offset(x:CGFloat(i*12-30))}} }
}

private struct GarageBackdrop: View {
    var body: some View {
        GeometryReader { g in
            ZStack {
                LinearGradient(colors:[Color(red:0.025,green:0.035,blue:0.055),Color(red:0.14,green:0.075,blue:0.03)],startPoint:.topLeading,endPoint:.bottomTrailing)
                brick
                door.frame(width:g.size.width*0.25,height:g.size.height*0.38).position(x:g.size.width*0.52,y:g.size.height*0.25)
                shelf.position(x:g.size.width*0.12,y:g.size.height*0.40)
                shelf.position(x:g.size.width*0.88,y:g.size.height*0.39)
                Text("UNDERFORGE").font(.system(size:18,weight:.black,design:.rounded)).italic().foregroundStyle(.cyan).shadow(color:.cyan,radius:9).position(x:g.size.width*0.22,y:g.size.height*0.15)
                RoundedRectangle(cornerRadius:9).fill(Color(red:0.20,green:0.12,blue:0.07)).frame(width:g.size.width*0.82,height:g.size.height*0.15).position(x:g.size.width*0.5,y:g.size.height*0.80)
                RadialGradient(colors:[.orange.opacity(0.24),.clear],center:.center,startRadius:0,endRadius:170).position(x:g.size.width*0.27,y:g.size.height*0.38)
                RadialGradient(colors:[.cyan.opacity(0.14),.clear],center:.center,startRadius:0,endRadius:160).position(x:g.size.width*0.78,y:g.size.height*0.30)
            }
        }
    }
    private var brick: some View { Canvas{c,s in var p=Path();let h:CGFloat=28;stride(from:CGFloat(0),through:s.height*0.66,by:h).forEach{y in p.move(to:.init(x:0,y:y));p.addLine(to:.init(x:s.width,y:y));let off=(Int(y/h)%2==0) ? CGFloat(0):CGFloat(38);stride(from:-off,through:s.width,by:76).forEach{x in p.move(to:.init(x:x,y:y));p.addLine(to:.init(x:x,y:y+h))}};c.stroke(p,with:.color(.white.opacity(0.035)),lineWidth:1)} }
    private var door: some View { VStack(spacing:0){Rectangle().fill(.black.opacity(0.75)).frame(height:10);ZStack{LinearGradient(colors:[Color.purple.opacity(0.45),Color.orange.opacity(0.9)],startPoint:.top,endPoint:.bottom);Path{p in p.move(to:.init(x:0,y:120));p.addLine(to:.init(x:240,y:90));p.addLine(to:.init(x:240,y:180));p.addLine(to:.init(x:0,y:180));p.closeSubpath()}.fill(.black.opacity(0.6))}}.overlay(Rectangle().stroke(.black,lineWidth:8)) }
    private var shelf: some View { VStack(spacing:4){ForEach(0..<4,id:\.self){i in HStack(spacing:5){ForEach(0..<3,id:\.self){j in RoundedRectangle(cornerRadius:3).fill((i+j)%3==0 ? Color.orange.opacity(0.45):Color.blue.opacity(0.30)).frame(width:34,height:21)}}.frame(width:120,height:26).background(.black.opacity(0.42))}}.padding(7).background(.black.opacity(0.56),in:RoundedRectangle(cornerRadius:5)).overlay(RoundedRectangle(cornerRadius:5).stroke(.white.opacity(0.08))) }
}

private struct UFAction: View {
    let title:String; let icon:String; let accent:Color; var disabled=false; let action:()->Void
    var body: some View { Button(action:action){HStack(spacing:7){Image(systemName:icon).font(.system(size:13,weight:.black));Text(title).font(.system(size:9,weight:.black,design:.rounded))}.foregroundStyle(disabled ? .white.opacity(0.35):.black).padding(.horizontal,15).padding(.vertical,11).background(LinearGradient(colors:[accent.opacity(0.95),accent.opacity(0.65)],startPoint:.top,endPoint:.bottom),in:RoundedRectangle(cornerRadius:10)).overlay(RoundedRectangle(cornerRadius:10).stroke(.white.opacity(0.2))).shadow(color:accent.opacity(0.28),radius:8,y:3)}.buttonStyle(.plain).disabled(disabled) }
}

struct FullGraphicBenchView: View {
    @EnvironmentObject private var game:GameState
    @State private var installed:Set<Int>=[]
    @State private var solder:Double=48
    @State private var tested=false
    var body: some View {
        ZStack {
            BenchBackdrop()
            HStack(spacing:10) {
                BenchParts(installed:$installed)
                BenchCenter(game:game,installed:$installed,solder:$solder,tested:$tested)
                BenchDiagnostics(installed:installed,solder:solder,tested:tested)
            }.padding(10)
        }
    }
}

private struct BenchParts: View {
    @Binding var installed:Set<Int>
    private let names=["Корпус","Плата","Катушка","Шлейф","Модуль"]
    private let icons=["rectangle.3.group.fill","cpu.fill","hurricane","cable.connector","square.stack.3d.up.fill"]
    var body: some View { VStack(spacing:7){Text("ДЕТАЛИ").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.cyan);ForEach(0..<5,id:\.self){i in Button{installed.insert(i)}label:{HStack{Image(systemName:icons[i]);Text(names[i]).font(.system(size:8,weight:.black));Spacer();Image(systemName:installed.contains(i) ? "checkmark.circle.fill":"plus.circle").foregroundStyle(installed.contains(i) ? .green:.white.opacity(0.4))}.padding(10).background(.black.opacity(0.70),in:RoundedRectangle(cornerRadius:9))}.buttonStyle(.plain)};Spacer()}.padding(10).frame(width:150).background(.black.opacity(0.72),in:RoundedRectangle(cornerRadius:14)) }
}

private struct BenchCenter: View {
    @ObservedObject var game:GameState
    @Binding var installed:Set<Int>
    @Binding var solder:Double
    @Binding var tested:Bool
    var body: some View { VStack(spacing:8){header;device;slider;actions}.padding(12) }
    private var header: some View { HStack{VStack(alignment:.leading){Text("WORKBENCH / LIVE").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.green);Text(game.selectedDevice.title).font(.system(size:19,weight:.black,design:.rounded))};Spacer();Text("\(installed.count)/5 УЗЛОВ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.yellow)} }
    private var device: some View { ZStack{RoundedRectangle(cornerRadius:18).fill(.black.opacity(0.66)).overlay(RoundedRectangle(cornerRadius:18).stroke(.cyan.opacity(0.26)));RoundedRectangle(cornerRadius:12).fill(Color(red:0.16,green:0.15,blue:0.12)).frame(width:300,height:170);if installed.contains(0){RoundedRectangle(cornerRadius:14).stroke(.gray,lineWidth:8).frame(width:260,height:145)};if installed.contains(1){RoundedRectangle(cornerRadius:7).fill(.green.opacity(0.36)).frame(width:125,height:78).overlay(Text("PCB").font(.system(size:13,weight:.black,design:.monospaced)).foregroundStyle(.green))};if installed.contains(2){CoilGraphic().offset(x:-92,y:25)};if installed.contains(3){Capsule().stroke(.red,lineWidth:5).frame(width:165,height:55).rotationEffect(.degrees(-8)).offset(y:25)};if installed.contains(4){RoundedRectangle(cornerRadius:5).fill(.black).frame(width:58,height:40).overlay(Text("UF-X").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.cyan)).offset(x:90,y:-45)};if installed.isEmpty{VStack(spacing:6){Image(systemName:"hand.tap.fill").font(.system(size:30)).foregroundStyle(.yellow);Text("ВЫБЕРИ ДЕТАЛЬ СЛЕВА").font(.system(size:9,weight:.black,design:.monospaced))}}}.frame(maxWidth:.infinity,maxHeight:.infinity) }
    private var slider: some View { HStack{Text("ПАЙКА").font(.system(size:7,weight:.black,design:.monospaced));Slider(value:$solder,in:0...100).tint(solder>40 && solder<65 ? .green:.orange);Text("\(Int(solder))°").font(.system(size:8,weight:.black,design:.monospaced)).frame(width:32)}.padding(9).background(.black.opacity(0.70),in:RoundedRectangle(cornerRadius:10)) }
    private var actions: some View { HStack{UFAction(title:"СБРОС",icon:"arrow.counterclockwise",accent:.gray){installed.removeAll();tested=false};UFAction(title:"СТЕНД-ТЕСТ",icon:"waveform.path.ecg",accent:.cyan,disabled:installed.count<5){tested=solder>40 && solder<65};UFAction(title:"ЗАВЕРШИТЬ",icon:"checkmark.seal.fill",accent:.green,disabled:!tested){game.craft(game.selectedDevice);installed.removeAll();tested=false}} }
}

private struct BenchDiagnostics: View {
    let installed:Set<Int>; let solder:Double; let tested:Bool
    private let names=["КОРПУС","ПЛАТА","КАТУШКА","ШЛЕЙФ","МОДУЛЬ"]
    var body: some View { VStack(alignment:.leading,spacing:8){Text("ДИАГНОСТИКА").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.cyan);Text(tested ? "Система готова":"Ожидаю тест").font(.system(size:15,weight:.black,design:.rounded));ForEach(0..<5,id:\.self){i in row(i)};Divider().overlay(.white.opacity(0.12));Text("Пайка 40–65°").font(.system(size:8,weight:.black)).foregroundStyle((solder>40 && solder<65) ? .green:.orange);Text(tested ? "Все игровые контуры прошли проверку.":"Собери пять узлов и выставь пайку в рабочий диапазон.").font(.system(size:8,weight:.medium)).foregroundStyle(.white.opacity(0.58));Spacer()}.padding(11).frame(width:170).background(.black.opacity(0.78),in:RoundedRectangle(cornerRadius:14)) }
    private func row(_ i:Int)->some View { HStack{Circle().fill(installed.contains(i) ? .green:.red).frame(width:6);Text(names[i]).font(.system(size:7,weight:.black,design:.monospaced));Spacer();Text(installed.contains(i) ? "OK":"OPEN").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(installed.contains(i) ? .green:.red)} }
}

private struct CoilGraphic: View { var body: some View { ZStack{ForEach(0..<5,id:\.self){i in Circle().stroke(.orange,lineWidth:3).frame(width:CGFloat(60-i*8),height:CGFloat(60-i*8))}} } }
private struct BenchBackdrop: View { var body: some View { ZStack{LinearGradient(colors:[Color(red:0.02,green:0.03,blue:0.04),Color(red:0.11,green:0.06,blue:0.03)],startPoint:.top,endPoint:.bottom);Canvas{c,s in var p=Path();stride(from:CGFloat(0),through:s.width,by:28).forEach{x in p.move(to:.init(x:x,y:0));p.addLine(to:.init(x:x,y:s.height))};stride(from:CGFloat(0),through:s.height,by:28).forEach{y in p.move(to:.init(x:0,y:y));p.addLine(to:.init(x:s.width,y:y))};c.stroke(p,with:.color(.white.opacity(0.025)),lineWidth:0.6)};VStack{HStack{Spacer();Text("FIX  BUILD  REPEAT").font(.system(size:12,weight:.black,design:.monospaced)).foregroundStyle(.cyan).shadow(color:.cyan,radius:8).padding(.trailing,36)};Spacer()}.padding(.top,18)}} }
