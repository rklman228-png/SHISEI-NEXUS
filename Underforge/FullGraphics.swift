import SwiftUI
import UIKit

private enum UFGfx {
    enum Junk: CaseIterable { case controller, phone, board, gpu, camera, headphones, psu, meter, earbuds, watch, coil, ram }
    static let rects: [Junk:CGRect] = [
        .controller:.init(x:0.00,y:0.25,width:0.29,height:0.34), .phone:.init(x:0.30,y:0.19,width:0.22,height:0.55),
        .board:.init(x:0.46,y:0.12,width:0.26,height:0.46), .gpu:.init(x:0.57,y:0.31,width:0.29,height:0.42),
        .camera:.init(x:0.72,y:0.05,width:0.24,height:0.36), .headphones:.init(x:0.44,y:0.00,width:0.30,height:0.34),
        .psu:.init(x:0.20,y:0.00,width:0.27,height:0.28), .meter:.init(x:0.80,y:0.30,width:0.20,height:0.38),
        .earbuds:.init(x:0.37,y:0.58,width:0.19,height:0.31), .watch:.init(x:0.52,y:0.57,width:0.16,height:0.38),
        .coil:.init(x:0.25,y:0.67,width:0.16,height:0.29), .ram:.init(x:0.40,y:0.45,width:0.23,height:0.28)
    ]
    static func junk(_ kind:Junk)->UIImage {
        guard let source=UIImage(named:"junk_atlas") ?? UIImage(named:"junk_atlas2"), let cg=source.cgImage, let r=rects[kind] else { return UIImage(systemName:"cpu.fill")! }
        let p=CGRect(x:r.minX*CGFloat(cg.width),y:r.minY*CGFloat(cg.height),width:r.width*CGFloat(cg.width),height:r.height*CGFloat(cg.height)).integral
        return cg.cropping(to:p).map{UIImage(cgImage:$0)} ?? source
    }
}

private struct UFJunkItem: Identifiable {
    let id:Int; let name:String; let art:UFGfx.Junk; let x:CGFloat; let y:CGFloat; let scale:CGFloat; let rot:Double
}

struct FullGraphicGarageView: View {
    @EnvironmentObject private var game: GameState
    @State private var selected:Int? = nil
    @State private var bag:Set<Int> = []
    @State private var removed:Set<Int> = []
    @State private var showDialogue = true
    @State private var hint = false
    private let capacity=6
    private let junk:[UFJunkItem] = [
        .init(id:0,name:"Разбитый контроллер",art:.controller,x:0.23,y:0.48,scale:1.0,rot:-12),
        .init(id:1,name:"Телефон-донор",art:.phone,x:0.34,y:0.42,scale:0.78,rot:8),
        .init(id:2,name:"Системная плата",art:.board,x:0.45,y:0.50,scale:1.0,rot:-7),
        .init(id:3,name:"Видеокарта",art:.gpu,x:0.57,y:0.44,scale:1.0,rot:10),
        .init(id:4,name:"Камера",art:.camera,x:0.69,y:0.51,scale:0.78,rot:-5),
        .init(id:5,name:"Наушники",art:.headphones,x:0.28,y:0.63,scale:0.80,rot:12),
        .init(id:6,name:"Блок питания",art:.psu,x:0.40,y:0.65,scale:0.86,rot:-8),
        .init(id:7,name:"Мультиметр",art:.meter,x:0.53,y:0.64,scale:0.76,rot:6),
        .init(id:8,name:"Кейс наушников",art:.earbuds,x:0.64,y:0.63,scale:0.68,rot:-8),
        .init(id:9,name:"Часы",art:.watch,x:0.74,y:0.61,scale:0.62,rot:13),
        .init(id:10,name:"Медная катушка",art:.coil,x:0.36,y:0.74,scale:0.65,rot:3),
        .init(id:11,name:"Планка памяти",art:.ram,x:0.60,y:0.74,scale:0.68,rot:-5)
    ]

    var body: some View {
        GeometryReader { geo in
            ZStack {
                GarageEnvironment()
                VStack(spacing:0) {
                    topMission
                    Spacer(minLength:0)
                    bottomHUD
                }.padding(10)
                junkLayer(size:geo.size)
                if showDialogue && (game.currentTutorial?.id ?? 0) == 0 { dialogueCard(size:geo.size) }
            }
            .clipShape(RoundedRectangle(cornerRadius:18))
            .overlay(RoundedRectangle(cornerRadius:18).stroke(Color.white.opacity(0.10)))
        }
    }

    private var topMission: some View {
        HStack(alignment:.top,spacing:10) {
            VStack(alignment:.leading,spacing:4) {
                Text("ОБУЧЕНИЕ  •  \((game.currentTutorial?.id ?? 0)+1)/18").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
                Text(instruction.0).font(.system(size:16,weight:.black,design:.rounded))
                Text(instruction.1).font(.system(size:8,weight:.semibold)).foregroundStyle(.white.opacity(0.68)).lineLimit(2)
                if let step=game.currentTutorial { ProgressView(value:Double(game.tutorialProgress),total:Double(step.goal)).tint(.yellow).frame(width:210) }
            }
            .padding(12).background(.black.opacity(0.78),in:RoundedRectangle(cornerRadius:14)).overlay(RoundedRectangle(cornerRadius:14).stroke(.yellow.opacity(0.26)))
            Spacer()
            Button { hint.toggle() } label: {
                HStack(spacing:6){Image(systemName:"lightbulb.fill");Text("ПОДСКАЗКА").font(.system(size:8,weight:.black))}.padding(.horizontal,12).padding(.vertical,9).background(.yellow.opacity(0.92),in:RoundedRectangle(cornerRadius:10)).foregroundStyle(.black)
            }.buttonStyle(.plain)
        }
    }

    private var instruction:(String,String) {
        switch game.currentTutorial?.id {
        case 0: return ("Найди первую полезную вещь","Нажми на любой предмет в завале. Выбранная вещь получит жёлтый контур.")
        case 1: return ("Разбери три предмета","Сначала положи вещь в рюкзак, затем выбери её внизу и нажми «РАЗОБРАТЬ».")
        case 2: return ("Отсортируй детали","Разобранные вещи дают сырьё. Нажимай «СОРТИРОВАТЬ», пока не соберёшь материалы.")
        case 3: return ("Запусти диагностический стенд","Когда материалы готовы, включи стенд большой зелёной кнопкой справа.")
        default: return ("Мастерская открыта","Осматривай хлам, освобождай рюкзак и собирай материалы без ожидания.")
        }
    }

    @ViewBuilder private func junkLayer(size:CGSize)->some View {
        ForEach(junk) { item in
            if !bag.contains(item.id) && !removed.contains(item.id) {
                Button { withAnimation(.spring(response:0.22)){ selected=item.id } } label: {
                    Image(uiImage:UFGfx.junk(item.art)).resizable().scaledToFit()
                        .frame(width:96*item.scale,height:74*item.scale).rotationEffect(.degrees(item.rot))
                        .shadow(color:.black.opacity(0.9),radius:8,y:6)
                        .overlay { if selected==item.id { RoundedRectangle(cornerRadius:10).stroke(.yellow,lineWidth:2).padding(-6).shadow(color:.yellow.opacity(0.55),radius:10) } }
                }.buttonStyle(.plain)
                .position(x:size.width*item.x,y:size.height*item.y)
            }
        }
    }

    private var bottomHUD: some View {
        HStack(alignment:.bottom,spacing:8) {
            VStack(alignment:.leading,spacing:5) {
                HStack { Text("РЮКЗАК").font(.system(size:7,weight:.black,design:.monospaced)); Spacer(); Text("\(bag.count)/\(capacity)").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(bag.count>=capacity ? .red:.cyan) }
                HStack(spacing:5) {
                    ForEach(0..<capacity,id:\.self) { slot in
                        let ids=bag.sorted()
                        Button { if slot<ids.count { selected=ids[slot] } } label: {
                            ZStack { RoundedRectangle(cornerRadius:8).fill(.black.opacity(0.62)).frame(width:50,height:48).overlay(RoundedRectangle(cornerRadius:8).stroke(.white.opacity(0.12))); if slot<ids.count, let it=junk.first(where:{$0.id==ids[slot]}) { Image(uiImage:UFGfx.junk(it.art)).resizable().scaledToFit().padding(4) } else { Image(systemName:"plus").foregroundStyle(.white.opacity(0.22)) } }
                        }.buttonStyle(.plain)
                    }
                }
            }.padding(9).frame(width:345).background(.black.opacity(0.82),in:RoundedRectangle(cornerRadius:13))
            Spacer()
            actionPanel
        }
    }

    private var actionPanel: some View {
        VStack(alignment:.trailing,spacing:6) {
            if game.currentTutorial?.id == 2 {
                GraphicAction(title:"СОРТИРОВАТЬ",icon:"square.grid.2x2.fill",accent:.cyan) { game.sortScrap() }
            } else if game.currentTutorial?.id == 3 {
                GraphicAction(title:"ВКЛЮЧИТЬ СТЕНД",icon:"waveform.path.ecg",accent:.green) { game.calibrateBench() }
            } else if let id=selected, bag.contains(id) {
                GraphicAction(title:"РАЗОБРАТЬ",icon:"wrench.and.screwdriver.fill",accent:.orange) { bag.remove(id); removed.insert(id); selected=nil; game.salvage() }
            } else if let id=selected, !removed.contains(id) {
                GraphicAction(title:bag.count>=capacity ? "РЮКЗАК ПОЛОН":"ВЗЯТЬ",icon:"hand.grab.fill",accent:bag.count>=capacity ? .red:.yellow,disabled:bag.count>=capacity) { if bag.count<capacity { bag.insert(id); if !game.inspected { game.inspectPile() } } }
            } else {
                Text("НАЖМИ НА ПРЕДМЕТ В ЗАВАЛЕ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.white.opacity(0.5)).padding(11).background(.black.opacity(0.72),in:RoundedRectangle(cornerRadius:10))
            }
        }
    }

    private func dialogueCard(size:CGSize)->some View {
        HStack(spacing:10) {
            ZStack {
                Circle().fill(LinearGradient(colors:[.orange,.brown],startPoint:.top,endPoint:.bottom)).frame(width:70,height:70)
                Image(systemName:"person.crop.circle.fill").font(.system(size:58)).foregroundStyle(.white.opacity(0.86))
                Image(systemName:"eyeglasses").font(.system(size:22,weight:.black)).offset(y:-22)
            }
            VStack(alignment:.leading,spacing:5) {
                Text("ЛИСА").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
                Text("Сначала не пытайся разобрать всё сразу. Выбери одну вещь из завала — посмотрим, что в ней ещё живое.").font(.system(size:9,weight:.semibold)).foregroundStyle(.white.opacity(0.84)).fixedSize(horizontal:false,vertical:true)
                Button("ПОНЯТНО") { withAnimation { showDialogue=false } }.font(.system(size:8,weight:.black)).buttonStyle(.borderedProminent).tint(.yellow).foregroundStyle(.black)
            }
        }
        .padding(12).frame(width:min(390,size.width*0.42)).background(.black.opacity(0.91),in:RoundedRectangle(cornerRadius:16)).overlay(RoundedRectangle(cornerRadius:16).stroke(.yellow.opacity(0.35)))
        .position(x:size.width*0.74,y:size.height*0.28)
    }
}

private struct GarageEnvironment: View {
    var body: some View {
        GeometryReader { g in
            ZStack {
                LinearGradient(colors:[Color(red:0.035,green:0.045,blue:0.06),Color(red:0.12,green:0.075,blue:0.035)],startPoint:.topLeading,endPoint:.bottomTrailing)
                // brick wall
                Canvas { c,s in
                    var p=Path(); let h:CGFloat=28
                    stride(from:CGFloat(0),through:s.height*0.66,by:h).forEach { y in
                        p.move(to:.init(x:0,y:y));p.addLine(to:.init(x:s.width,y:y))
                        let off=(Int(y/h)%2==0) ? CGFloat(0):CGFloat(38)
                        stride(from:-off,through:s.width,by:76).forEach{x in p.move(to:.init(x:x,y:y));p.addLine(to:.init(x:x,y:y+h))}
                    }
                    c.stroke(p,with:.color(.white.opacity(0.035)),lineWidth:1)
                }
                // open garage door
                VStack(spacing:0){Rectangle().fill(Color.black.opacity(0.7)).frame(height:12);ZStack{LinearGradient(colors:[Color(red:0.23,green:0.16,blue:0.28),Color(red:0.9,green:0.32,blue:0.12)],startPoint:.top,endPoint:.bottom);Path{p in p.move(to:.init(x:0,y:150));p.addLine(to:.init(x:250,y:110));p.addLine(to:.init(x:250,y:200));p.addLine(to:.init(x:0,y:200));p.closeSubpath()}.fill(.black.opacity(0.65))}}.frame(width:g.size.width*0.24,height:g.size.height*0.38).overlay(Rectangle().stroke(.black,lineWidth:10)).position(x:g.size.width*0.51,y:g.size.height*0.24)
                // neon
                Text("UNDERFORGE").font(.system(size:18,weight:.black,design:.rounded)).italic().foregroundStyle(.cyan).shadow(color:.cyan,radius:9).position(x:g.size.width*0.22,y:g.size.height*0.15)
                // shelves
                shelf.position(x:g.size.width*0.12,y:g.size.height*0.43)
                shelf.position(x:g.size.width*0.87,y:g.size.height*0.39)
                // workbench strip
                RoundedRectangle(cornerRadius:8).fill(Color(red:0.20,green:0.12,blue:0.07)).frame(width:g.size.width*0.82,height:g.size.height*0.14).overlay(RoundedRectangle(cornerRadius:8).stroke(.orange.opacity(0.2))).position(x:g.size.width*0.50,y:g.size.height*0.79)
                // warm pools
                RadialGradient(colors:[.orange.opacity(0.26),.clear],center:.center,startRadius:0,endRadius:180).position(x:g.size.width*0.25,y:g.size.height*0.38)
                RadialGradient(colors:[.cyan.opacity(0.14),.clear],center:.center,startRadius:0,endRadius:160).position(x:g.size.width*0.78,y:g.size.height*0.30)
            }
        }
    }
    private var shelf: some View { VStack(spacing:4){ForEach(0..<4,id:\.self){i in HStack(spacing:5){ForEach(0..<3,id:\.self){j in RoundedRectangle(cornerRadius:3).fill((i+j)%3==0 ? Color.orange.opacity(0.45):Color.blue.opacity(0.30)).frame(width:34,height:21)} }.frame(width:120,height:26).background(Color.black.opacity(0.42)) }}.padding(7).background(Color.black.opacity(0.56),in:RoundedRectangle(cornerRadius:5)).overlay(RoundedRectangle(cornerRadius:5).stroke(.white.opacity(0.08))) }
}

private struct GraphicAction: View {
    let title:String; let icon:String; let accent:Color; var disabled=false; let action:()->Void
    var body: some View { Button(action:action){HStack(spacing:7){Image(systemName:icon).font(.system(size:13,weight:.black));Text(title).font(.system(size:9,weight:.black,design:.rounded))}.foregroundStyle(disabled ? .white.opacity(0.35):.black).padding(.horizontal,15).padding(.vertical,11).background(LinearGradient(colors:[accent.opacity(0.95),accent.opacity(0.65)],startPoint:.top,endPoint:.bottom),in:RoundedRectangle(cornerRadius:10)).overlay(RoundedRectangle(cornerRadius:10).stroke(.white.opacity(0.2))).shadow(color:accent.opacity(0.28),radius:8,y:3)}.buttonStyle(.plain).disabled(disabled) }
}

struct FullGraphicBenchView: View {
    @EnvironmentObject private var game:GameState
    @State private var installed:Set<Int>=[]
    @State private var solder:Double=48
    @State private var tested=false
    private let names=["Корпус","Плата","Катушка","Шлейф","Модуль"]
    var body: some View {
        GeometryReader { geo in
            ZStack {
                BenchEnvironment()
                HStack(spacing:10) {
                    VStack(spacing:7) {
                        Text("ДЕТАЛИ").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.cyan)
                        ForEach(0..<5,id:\.self){i in Button{withAnimation(.spring(response:0.25)){installed.insert(i)}}label:{HStack{Image(systemName:["rectangle.3.group.fill","cpu.fill","hurricane","cable.connector","square.stack.3d.up.fill"][i]);Text(names[i]).font(.system(size:8,weight:.black));Spacer();Image(systemName:installed.contains(i) ? "checkmark.circle.fill":"plus.circle").foregroundStyle(installed.contains(i) ? .green:.white.opacity(0.4))}.padding(10).background(.black.opacity(0.70),in:RoundedRectangle(cornerRadius:9)).overlay(RoundedRectangle(cornerRadius:9).stroke(installed.contains(i) ? .green.opacity(0.45):.white.opacity(0.08)))}.buttonStyle(.plain)}
                        Spacer()
                    }.padding(10).frame(width:150).background(.black.opacity(0.72),in:RoundedRectangle(cornerRadius:14))
                    VStack(spacing:8) {
                        HStack{VStack(alignment:.leading){Text("WORKBENCH / LIVE").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.green);Text(game.selectedDevice.title).font(.system(size:19,weight:.black,design:.rounded))};Spacer();Text("\(installed.count)/5 УЗЛОВ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.yellow)}
                        ZStack {
                            RoundedRectangle(cornerRadius:18).fill(.black.opacity(0.66)).overlay(RoundedRectangle(cornerRadius:18).stroke(.cyan.opacity(0.26)))
                            RoundedRectangle(cornerRadius:12).fill(Color(red:0.16,green:0.15,blue:0.12)).frame(width:300,height:170).overlay(RoundedRectangle(cornerRadius:12).stroke(.white.opacity(0.13)))
                            if installed.contains(0){RoundedRectangle(cornerRadius:14).stroke(.gray,lineWidth:8).frame(width:260,height:145)}
                            if installed.contains(1){RoundedRectangle(cornerRadius:7).fill(Color.green.opacity(0.36)).frame(width:125,height:78).overlay(Text("PCB").font(.system(size:13,weight:.black,design:.monospaced)).foregroundStyle(.green))}
                            if installed.contains(2){ForEach(0..<5,id:\.self){i in Circle().stroke(.orange,lineWidth:3).frame(width:CGFloat(60-i*8),height:CGFloat(60-i*8))}.offset(x:-92,y:25)}
                            if installed.contains(3){Capsule().stroke(.red,lineWidth:5).frame(width:165,height:55).rotationEffect(.degrees(-8)).offset(y:25)}
                            if installed.contains(4){RoundedRectangle(cornerRadius:5).fill(.black).frame(width:58,height:40).overlay(Text("UF-X").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.cyan)).offset(x:90,y:-45)}
                            if installed.isEmpty { VStack(spacing:6){Image(systemName:"hand.tap.fill").font(.system(size:30)).foregroundStyle(.yellow);Text("ВЫБЕРИ ДЕТАЛЬ СЛЕВА").font(.system(size:9,weight:.black,design:.monospaced))} }
                        }
                        HStack{Text("ПАЙКА").font(.system(size:7,weight:.black,design:.monospaced));Slider(value:$solder,in:0...100).tint(solder>40 && solder<65 ? .green:.orange);Text("\(Int(solder))°").font(.system(size:8,weight:.black,design:.monospaced)).frame(width:32)}.padding(9).background(.black.opacity(0.70),in:RoundedRectangle(cornerRadius:10))
                        HStack{GraphicAction(title:"СБРОС",icon:"arrow.counterclockwise",accent:.gray){installed.removeAll();tested=false};GraphicAction(title:"СТЕНД-ТЕСТ",icon:"waveform.path.ecg",accent:.cyan,disabled:installed.count<5){tested = solder>40 && solder<65};GraphicAction(title:"ЗАВЕРШИТЬ",icon:"checkmark.seal.fill",accent:.green,disabled:!tested){game.craft(game.selectedDevice);installed.removeAll();tested=false}}
                    }.padding(12)
                    VStack(alignment:.leading,spacing:8){Text("ДИАГНОСТИКА").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.cyan);Text(tested ? "Система готова":"Ожидаю тест").font(.system(size:15,weight:.black,design:.rounded));ForEach(0..<5,id:\.self){i in HStack{Circle().fill(installed.contains(i) ? .green:.red).frame(width:6);Text(names[i].uppercased()).font(.system(size:7,weight:.black,design:.monospaced));Spacer();Text(installed.contains(i) ? "OK":"OPEN").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(installed.contains(i) ? .green:.red)}};Divider().overlay(.white.opacity(0.12));Text("Пайка 40–65°").font(.system(size:8,weight:.black)).foregroundStyle((solder>40 && solder<65) ? .green:.orange);Text(tested ? "Все игровые контуры прошли проверку. Можно закрывать заказ.":"Собери пять узлов и выставь пайку в рабочий диапазон.").font(.system(size:8,weight:.medium)).foregroundStyle(.white.opacity(0.58));Spacer()}.padding(11).frame(width:170).background(.black.opacity(0.78),in:RoundedRectangle(cornerRadius:14))
                }.padding(10)
            }
        }
    }
}

private struct BenchEnvironment: View {
    var body: some View { ZStack { LinearGradient(colors:[Color(red:0.02,green:0.03,blue:0.04),Color(red:0.11,green:0.06,blue:0.03)],startPoint:.top,endPoint:.bottom); Canvas{c,s in var p=Path();stride(from:CGFloat(0),through:s.width,by:28).forEach{x in p.move(to:.init(x:x,y:0));p.addLine(to:.init(x:x,y:s.height))};stride(from:CGFloat(0),through:s.height,by:28).forEach{y in p.move(to:.init(x:0,y:y));p.addLine(to:.init(x:s.width,y:y))};c.stroke(p,with:.color(.white.opacity(0.025)),lineWidth:0.6)}; VStack{HStack{Spacer();Text("FIX  BUILD  REPEAT").font(.system(size:12,weight:.black,design:.monospaced)).foregroundStyle(.cyan).shadow(color:.cyan,radius:8).padding(.trailing,36)};Spacer()}.padding(.top,18) } }
}
