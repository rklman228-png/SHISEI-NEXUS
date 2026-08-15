import SwiftUI

private struct GItem: Identifiable { let id:Int; let name:String; let icon:String; let x:CGFloat; let y:CGFloat; let rot:Double }

struct FullGraphicGarageView: View {
    @EnvironmentObject private var game:GameState
    @State private var selected:Int? = nil
    @State private var bag:Set<Int> = []
    @State private var removed:Set<Int> = []
    @State private var showDialogue=true
    private let capacity=6
    private let items:[GItem] = [
        .init(id:0,name:"Разбитый контроллер",icon:"gamecontroller.fill",x:0.22,y:0.47,rot:-12),
        .init(id:1,name:"Телефон-донор",icon:"iphone.gen3",x:0.33,y:0.42,rot:8),
        .init(id:2,name:"Системная плата",icon:"cpu.fill",x:0.45,y:0.50,rot:-7),
        .init(id:3,name:"Видеокарта",icon:"memorychip.fill",x:0.57,y:0.44,rot:10),
        .init(id:4,name:"Камера",icon:"camera.fill",x:0.69,y:0.51,rot:-5),
        .init(id:5,name:"Наушники",icon:"headphones",x:0.28,y:0.61,rot:12),
        .init(id:6,name:"Блок питания",icon:"powerplug.fill",x:0.40,y:0.64,rot:-8),
        .init(id:7,name:"Мультиметр",icon:"gauge.with.dots.needle.67percent",x:0.53,y:0.63,rot:6),
        .init(id:8,name:"Кейс наушников",icon:"airpodspro.chargingcase.wireless.fill",x:0.64,y:0.62,rot:-8),
        .init(id:9,name:"Часы",icon:"applewatch",x:0.74,y:0.60,rot:13),
        .init(id:10,name:"Медная катушка",icon:"hurricane",x:0.36,y:0.73,rot:3),
        .init(id:11,name:"Планка памяти",icon:"rectangle.3.group.fill",x:0.60,y:0.73,rot:-5)
    ]

    var body: some View {
        GeometryReader { geo in
            ZStack {
                GarageBackdrop()
                missionCard.frame(maxWidth:.infinity,maxHeight:.infinity,alignment:.topLeading).padding(10)
                ForEach(items) { item in
                    if !bag.contains(item.id) && !removed.contains(item.id) {
                        JunkCard(item:item,selected:selected==item.id)
                            .frame(width:90,height:68)
                            .rotationEffect(.degrees(item.rot))
                            .position(x:geo.size.width*item.x,y:geo.size.height*item.y)
                            .onTapGesture { selected=item.id }
                    }
                }
                bottomHUD.frame(maxWidth:.infinity,maxHeight:.infinity,alignment:.bottom).padding(10)
                if showDialogue && (game.currentTutorial?.id ?? 0)==0 { dialogue.frame(width:min(390,geo.size.width*0.42)).position(x:geo.size.width*0.77,y:geo.size.height*0.27) }
            }
            .clipShape(RoundedRectangle(cornerRadius:18))
            .overlay(RoundedRectangle(cornerRadius:18).stroke(Color.white.opacity(0.10)))
        }
    }

    private var missionCard: some View {
        VStack(alignment:.leading,spacing:4) {
            Text("ОБУЧЕНИЕ  •  \((game.currentTutorial?.id ?? 0)+1)/18").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
            Text(missionTitle).font(.system(size:16,weight:.black,design:.rounded))
            Text(missionBody).font(.system(size:8,weight:.semibold)).foregroundStyle(.white.opacity(0.68)).lineLimit(2)
            if let step=game.currentTutorial { ProgressView(value:Double(game.tutorialProgress),total:Double(step.goal)).tint(.yellow).frame(width:210) }
        }
        .padding(12).frame(width:300,alignment:.leading)
        .background(.black.opacity(0.80),in:RoundedRectangle(cornerRadius:14))
        .overlay(RoundedRectangle(cornerRadius:14).stroke(.yellow.opacity(0.28)))
    }

    private var missionTitle:String { switch game.currentTutorial?.id { case 0:"Найди первую полезную вещь"; case 1:"Разбери три предмета"; case 2:"Отсортируй детали"; case 3:"Запусти диагностический стенд"; default:"Мастерская открыта" } }
    private var missionBody:String { switch game.currentTutorial?.id { case 0:"Нажми на отдельный предмет в завале — он подсветится."; case 1:"Возьми предмет в рюкзак, затем разбери его через нижнюю панель."; case 2:"Переработай извлечённые детали в материалы."; case 3:"Нажми зелёную кнопку запуска стенда."; default:"Работай с предметами по одному и освобождай ограниченный рюкзак." } }

    private var bottomHUD: some View {
        HStack(alignment:.bottom,spacing:8) {
            VStack(alignment:.leading,spacing:5) {
                HStack { Text("РЮКЗАК").font(.system(size:7,weight:.black,design:.monospaced)); Spacer(); Text("\(bag.count)/\(capacity)").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(bag.count>=capacity ? .red:.cyan) }
                HStack(spacing:5) {
                    ForEach(0..<capacity,id:\.self) { slot in
                        let ids=bag.sorted()
                        Button { if slot<ids.count { selected=ids[slot] } } label: {
                            ZStack {
                                RoundedRectangle(cornerRadius:8).fill(.black.opacity(0.66)).frame(width:50,height:48).overlay(RoundedRectangle(cornerRadius:8).stroke(.white.opacity(0.14)))
                                if slot<ids.count, let item=items.first(where:{$0.id==ids[slot]}) { Image(systemName:item.icon).font(.system(size:23,weight:.bold)).foregroundStyle(.cyan) }
                                else { Image(systemName:"plus").foregroundStyle(.white.opacity(0.22)) }
                            }
                        }.buttonStyle(.plain)
                    }
                }
            }.padding(9).frame(width:345).background(.black.opacity(0.84),in:RoundedRectangle(cornerRadius:13))
            Spacer()
            actionPanel
        }
    }

    @ViewBuilder private var actionPanel: some View {
        if game.currentTutorial?.id == 2 {
            GAction(title:"СОРТИРОВАТЬ",icon:"square.grid.2x2.fill",accent:.cyan){game.sortScrap()}
        } else if game.currentTutorial?.id == 3 {
            GAction(title:"ВКЛЮЧИТЬ СТЕНД",icon:"waveform.path.ecg",accent:.green){game.calibrateBench()}
        } else if let id=selected, bag.contains(id) {
            GAction(title:"РАЗОБРАТЬ",icon:"wrench.and.screwdriver.fill",accent:.orange){bag.remove(id);removed.insert(id);selected=nil;game.salvage()}
        } else if let id=selected, !removed.contains(id) {
            GAction(title:bag.count>=capacity ? "РЮКЗАК ПОЛОН":"ВЗЯТЬ",icon:"hand.grab.fill",accent:bag.count>=capacity ? .red:.yellow,disabled:bag.count>=capacity){if bag.count<capacity {bag.insert(id);if !game.inspected {game.inspectPile()}}}
        } else {
            Text("НАЖМИ НА ПРЕДМЕТ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.white.opacity(0.55)).padding(12).background(.black.opacity(0.78),in:RoundedRectangle(cornerRadius:10))
        }
    }

    private var dialogue: some View {
        HStack(spacing:10) {
            ZStack { Circle().fill(LinearGradient(colors:[.orange,.brown],startPoint:.top,endPoint:.bottom)).frame(width:70,height:70); Image(systemName:"person.crop.circle.fill").font(.system(size:58)).foregroundStyle(.white.opacity(0.9)); Image(systemName:"eyeglasses").font(.system(size:22,weight:.black)).offset(y:-22) }
            VStack(alignment:.leading,spacing:5) {
                Text("ЛИСА").font(.system(size:9,weight:.black,design:.monospaced)).foregroundStyle(.yellow)
                Text("Не жми на всю кучу. Выбери одну вещь, положи её в рюкзак и разбери отдельно. Каждая железка может оказаться полезной.").font(.system(size:9,weight:.semibold)).foregroundStyle(.white.opacity(0.84)).fixedSize(horizontal:false,vertical:true)
                Button("ПОНЯТНО"){showDialogue=false}.font(.system(size:8,weight:.black)).buttonStyle(.borderedProminent).tint(.yellow).foregroundStyle(.black)
            }
        }.padding(12).background(.black.opacity(0.92),in:RoundedRectangle(cornerRadius:16)).overlay(RoundedRectangle(cornerRadius:16).stroke(.yellow.opacity(0.35)))
    }
}

private struct JunkCard: View {
    let item:GItem; let selected:Bool
    var body: some View {
        ZStack {
            RoundedRectangle(cornerRadius:12).fill(LinearGradient(colors:[Color.white.opacity(0.14),Color.black.opacity(0.7)],startPoint:.top,endPoint:.bottom)).overlay(RoundedRectangle(cornerRadius:12).stroke(selected ? .yellow:.white.opacity(0.10),lineWidth:selected ? 2:1))
            Image(systemName:item.icon).font(.system(size:30,weight:.bold)).foregroundStyle(selected ? .yellow:.white.opacity(0.82))
            if item.id % 3 == 0 { Circle().fill(.red.opacity(0.65)).frame(width:7).offset(x:30,y:-23) }
        }.shadow(color:selected ? .yellow.opacity(0.3):.black.opacity(0.8),radius:8,y:5)
    }
}

private struct GarageBackdrop: View {
    var body: some View {
        GeometryReader { g in
            ZStack {
                LinearGradient(colors:[Color(red:0.025,green:0.035,blue:0.055),Color(red:0.14,green:0.075,blue:0.03)],startPoint:.topLeading,endPoint:.bottomTrailing)
                Canvas { c,s in var p=Path();let h:CGFloat=28;stride(from:CGFloat(0),through:s.height*0.66,by:h).forEach{y in p.move(to:.init(x:0,y:y));p.addLine(to:.init(x:s.width,y:y));let off=(Int(y/h)%2==0) ? CGFloat(0):CGFloat(38);stride(from:-off,through:s.width,by:76).forEach{x in p.move(to:.init(x:x,y:y));p.addLine(to:.init(x:x,y:y+h))}};c.stroke(p,with:.color(.white.opacity(0.035)),lineWidth:1) }
                GarageDoor().frame(width:g.size.width*0.25,height:g.size.height*0.38).position(x:g.size.width*0.52,y:g.size.height*0.25)
                ShelfGraphic().position(x:g.size.width*0.12,y:g.size.height*0.40)
                ShelfGraphic().position(x:g.size.width*0.88,y:g.size.height*0.39)
                Text("UNDERFORGE").font(.system(size:18,weight:.black,design:.rounded)).italic().foregroundStyle(.cyan).shadow(color:.cyan,radius:9).position(x:g.size.width*0.22,y:g.size.height*0.15)
                RoundedRectangle(cornerRadius:9).fill(Color(red:0.20,green:0.12,blue:0.07)).frame(width:g.size.width*0.82,height:g.size.height*0.15).position(x:g.size.width*0.5,y:g.size.height*0.80)
                RadialGradient(colors:[.orange.opacity(0.24),.clear],center:.center,startRadius:0,endRadius:170).position(x:g.size.width*0.27,y:g.size.height*0.38)
                RadialGradient(colors:[.cyan.opacity(0.14),.clear],center:.center,startRadius:0,endRadius:160).position(x:g.size.width*0.78,y:g.size.height*0.30)
            }
        }
    }
}
private struct GarageDoor: View { var body: some View { VStack(spacing:0){Rectangle().fill(.black.opacity(0.75)).frame(height:10);ZStack{LinearGradient(colors:[Color.purple.opacity(0.45),Color.orange.opacity(0.9)],startPoint:.top,endPoint:.bottom);Path{p in p.move(to:.init(x:0,y:120));p.addLine(to:.init(x:240,y:90));p.addLine(to:.init(x:240,y:180));p.addLine(to:.init(x:0,y:180));p.closeSubpath()}.fill(.black.opacity(0.6))}}.overlay(Rectangle().stroke(.black,lineWidth:8)) } }
private struct ShelfGraphic: View { var body: some View { VStack(spacing:4){ForEach(0..<4,id:\.self){i in HStack(spacing:5){ForEach(0..<3,id:\.self){j in RoundedRectangle(cornerRadius:3).fill((i+j)%3==0 ? Color.orange.opacity(0.45):Color.blue.opacity(0.30)).frame(width:34,height:21)}}.frame(width:120,height:26).background(.black.opacity(0.42))}}.padding(7).background(.black.opacity(0.56),in:RoundedRectangle(cornerRadius:5)).overlay(RoundedRectangle(cornerRadius:5).stroke(.white.opacity(0.08))) } }
private struct GAction: View { let title:String;let icon:String;let accent:Color;var disabled=false;let action:()->Void;var body: some View { Button(action:action){HStack(spacing:7){Image(systemName:icon);Text(title).font(.system(size:9,weight:.black))}.foregroundStyle(disabled ? .white.opacity(0.35):.black).padding(.horizontal,15).padding(.vertical,11).background(LinearGradient(colors:[accent.opacity(0.95),accent.opacity(0.65)],startPoint:.top,endPoint:.bottom),in:RoundedRectangle(cornerRadius:10)).shadow(color:accent.opacity(0.28),radius:8,y:3)}.buttonStyle(.plain).disabled(disabled) } }
