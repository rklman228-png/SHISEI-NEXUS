import SwiftUI

struct WorkshopBootView: View {
    @EnvironmentObject private var game: GameState
    @State private var picked = 0
    @State private var drag = CGSize.zero
    @State private var glow = false

    var body: some View {
        GeometryReader { geo in
            HStack(spacing: 10) {
                scene.frame(maxWidth: .infinity)
                taskPanel.frame(width: max(190, geo.size.width * 0.28))
            }
        }
    }

    private var scene: some View {
        ZStack {
            RoundedRectangle(cornerRadius: 18)
                .fill(LinearGradient(colors:[Color.black,Color(red:0.08,green:0.085,blue:0.075)],startPoint:.top,endPoint:.bottom))
            garageGrid

            VStack(spacing: 8) {
                HStack {
                    VStack(alignment:.leading,spacing:2) {
                        Text("GARAGE / STARTUP").font(.system(size:7,weight:.black,design:.monospaced)).tracking(1).foregroundStyle(ForgePalette.acid)
                        Text(game.benchOnline ? "Стенд запущен" : "Подними мастерскую с нуля").font(.system(size:17,weight:.black,design:.rounded))
                    }
                    Spacer()
                    Text(game.benchOnline ? "ONLINE" : "OFFLINE").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(game.benchOnline ? ForgePalette.acid:ForgePalette.red)
                }

                Spacer(minLength:0)

                ZStack {
                    workTable
                    if !game.inspected {
                        scrapPile
                            .offset(x: drag.width, y: drag.height)
                            .gesture(
                                DragGesture()
                                    .onChanged { drag = $0.translation }
                                    .onEnded { _ in
                                        drag = .zero
                                        game.inspectPile()
                                    }
                            )
                    } else if !game.benchOnline {
                        HStack(spacing:26) {
                            scrapBin
                            benchUnit
                        }
                    } else {
                        VStack(spacing:8) {
                            Image(systemName:"bolt.horizontal.circle.fill").font(.system(size:48)).foregroundStyle(ForgePalette.acid).shadow(color:ForgePalette.acid.opacity(0.45),radius:18)
                            Text("СТЕНД ГОТОВ").font(.system(size:11,weight:.black,design:.monospaced))
                            Text("Переходи к физической сборке устройства").font(.system(size:8)).foregroundStyle(ForgePalette.muted)
                        }
                    }
                }
                .frame(maxWidth:520,maxHeight:260)

                Spacer(minLength:0)

                HStack(spacing:7) {
                    if !game.inspected {
                        tip("ПЕРЕТАЩИ КУЧУ", "hand.draw.fill", "Осмотр запускается жестом")
                    } else if game.unsortedScrap < 3 {
                        bootAction("РАЗОБРАТЬ", "hammer.fill", ForgePalette.amber) { game.salvage() }
                    } else if game.inventory.values.reduce(0,+) < 4 {
                        bootAction("СОРТИРОВАТЬ", "square.grid.2x2.fill", ForgePalette.cyan, disabled:game.unsortedScrap == 0) { game.sortScrap() }
                    } else if !game.benchOnline {
                        bootAction("ПОДАТЬ ПИТАНИЕ", "power", ForgePalette.acid) { glow.toggle(); game.calibrateBench() }
                    }
                }
            }.padding(14)
        }.overlay(RoundedRectangle(cornerRadius:18).stroke(ForgePalette.line))
    }

    private var taskPanel: some View {
        VStack(alignment:.leading,spacing:10) {
            Text("ПЕРВАЯ СМЕНА").font(.system(size:7,weight:.black,design:.monospaced)).tracking(1).foregroundStyle(ForgePalette.amber)
            if let step=game.currentTutorial {
                Text(step.title).font(.system(size:16,weight:.black,design:.rounded))
                Text(step.body).font(.system(size:8,weight:.medium)).foregroundStyle(ForgePalette.muted)
                ProgressView(value:Double(game.tutorialProgress),total:Double(step.goal)).tint(ForgePalette.acid)
                Text("\(game.tutorialProgress)/\(step.goal)").font(.system(size:8,weight:.black,design:.monospaced))
            }
            Divider().overlay(ForgePalette.line)
            Text("РЕСУРСЫ").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.muted)
            HStack { stat("КУЧИ",game.unsortedScrap); stat("МАТЕРИАЛЫ",game.inventory.values.reduce(0,+)); stat("СТЕНД",game.benchOnline ? 1:0) }
            Divider().overlay(ForgePalette.line)
            Text("Здесь нет ожидания: ты сам вытаскиваешь сырьё, сортируешь его и запускаешь оборудование. После включения стенда эта сцена исчезает и открывается физический верстак.").font(.system(size:7,weight:.medium)).foregroundStyle(ForgePalette.muted)
            Spacer()
            if game.benchOnline {
                Text("ГОТОВО — ВЕРСТАК ОТКРЫТ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.acid)
            }
        }
        .padding(12).background(ForgePalette.panel.opacity(0.95),in:RoundedRectangle(cornerRadius:16)).overlay(RoundedRectangle(cornerRadius:16).stroke(ForgePalette.line))
    }

    private var garageGrid: some View { Canvas { c,s in var p=Path(); let st:CGFloat=30; stride(from:CGFloat(0),through:s.width,by:st).forEach{x in p.move(to:CGPoint(x:x,y:0));p.addLine(to:CGPoint(x:x,y:s.height))}; stride(from:CGFloat(0),through:s.height,by:st).forEach{y in p.move(to:CGPoint(x:0,y:y));p.addLine(to:CGPoint(x:s.width,y:y))}; c.stroke(p,with:.color(.white.opacity(0.025)),lineWidth:0.6) }.clipShape(RoundedRectangle(cornerRadius:18)) }
    private var workTable: some View { RoundedRectangle(cornerRadius:16).fill(Color.white.opacity(0.04)).frame(width:500,height:235).overlay(RoundedRectangle(cornerRadius:16).stroke(Color.white.opacity(0.08))) }
    private var scrapPile: some View { ZStack { ForEach(0..<8,id:\.self){i in RoundedRectangle(cornerRadius:4).fill(i%3==0 ? ForgePalette.amber.opacity(0.55):Color.gray.opacity(0.6)).frame(width:CGFloat(45+(i%3)*10),height:CGFloat(22+(i%2)*8)).rotationEffect(.degrees(Double(i*17-40))).offset(x:CGFloat((i%4)*32-48),y:CGFloat((i/4)*36-16))}; Image(systemName:"hand.draw.fill").font(.system(size:24)).foregroundStyle(ForgePalette.acid).offset(y:-70) }.frame(width:210,height:150) }
    private var scrapBin: some View { VStack(spacing:5){ZStack{RoundedRectangle(cornerRadius:12).fill(Color.black.opacity(0.5)).frame(width:190,height:145).overlay(RoundedRectangle(cornerRadius:12).stroke(ForgePalette.amber.opacity(0.3))); ForEach(0..<min(game.unsortedScrap,8),id:\.self){i in Circle().fill(i%2==0 ? ForgePalette.amber.opacity(0.7):Color.gray).frame(width:24,height:24).offset(x:CGFloat((i%4)*35-52),y:CGFloat((i/4)*35-15))}};Text("СЫРЬЁ ×\(game.unsortedScrap)").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.amber)} }
    private var benchUnit: some View { VStack(spacing:5){ZStack{RoundedRectangle(cornerRadius:12).fill(Color.black).frame(width:190,height:145).overlay(RoundedRectangle(cornerRadius:12).stroke(glow ? ForgePalette.acid:ForgePalette.red.opacity(0.45),lineWidth:2)); VStack(spacing:10){HStack(spacing:8){ForEach(0..<5,id:\.self){i in Circle().fill(game.benchOnline || (glow && i<4) ? ForgePalette.acid:Color.gray.opacity(0.25)).frame(width:8,height:8)}};Image(systemName:"waveform.path.ecg.rectangle.fill").font(.system(size:36)).foregroundStyle(game.benchOnline ? ForgePalette.cyan:ForgePalette.muted)}};Text("ДИАГНОСТИЧЕСКИЙ СТЕНД").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(game.benchOnline ? ForgePalette.acid:ForgePalette.muted)} }
    private func stat(_ t:String,_ v:Int)->some View { VStack(alignment:.leading,spacing:2){Text("\(v)").font(.system(size:14,weight:.black,design:.monospaced));Text(t).font(.system(size:6,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.muted)}.frame(maxWidth:.infinity,alignment:.leading) }
    private func tip(_ title:String,_ icon:String,_ detail:String)->some View { HStack(spacing:7){Image(systemName:icon).foregroundStyle(ForgePalette.acid);VStack(alignment:.leading,spacing:1){Text(title).font(.system(size:8,weight:.black));Text(detail).font(.system(size:7)).foregroundStyle(ForgePalette.muted)}}.padding(9).background(ForgePalette.acid.opacity(0.07),in:RoundedRectangle(cornerRadius:9)).overlay(RoundedRectangle(cornerRadius:9).stroke(ForgePalette.acid.opacity(0.2))) }
    private func bootAction(_ title:String,_ icon:String,_ tint:Color,disabled:Bool=false,_ run:@escaping()->Void)->some View { Button(action:run){HStack(spacing:6){Image(systemName:icon);Text(title).font(.system(size:8,weight:.black))}.padding(.horizontal,12).padding(.vertical,9).background(tint.opacity(0.1),in:RoundedRectangle(cornerRadius:9)).overlay(RoundedRectangle(cornerRadius:9).stroke(tint.opacity(0.3)))}.buttonStyle(.plain).disabled(disabled).opacity(disabled ? 0.3:1) }
}
