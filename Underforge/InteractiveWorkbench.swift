import SwiftUI

struct InteractiveWorkbench: View {
    @EnvironmentObject private var game: GameState
    @State private var installed: Set<Int> = []
    @State private var selectedPart: Int? = nil
    @State private var pulse = false

    private let parts = [
        ("Корпус", "rectangle.3.group.fill"),
        ("Плата", "cpu.fill"),
        ("Катушка", "hurricane"),
        ("Шлейф", "cable.connector"),
        ("Модуль", "square.stack.3d.up.fill")
    ]

    var body: some View {
        GeometryReader { geo in
            HStack(spacing: 10) {
                toolRail.frame(width: max(92, geo.size.width * 0.13))
                bench
                diagnostics.frame(width: max(150, geo.size.width * 0.22))
            }
        }
    }

    private var toolRail: some View {
        VStack(spacing: 8) {
            Text("ИНСТРУМЕНТ").font(.system(size: 8, weight: .black, design: .monospaced)).foregroundStyle(ForgePalette.muted)
            ForEach(Array(parts.enumerated()), id: \.offset) { idx, part in
                Button {
                    selectedPart = idx
                    if !installed.contains(idx) { withAnimation(.spring(response: 0.3)) { installed.insert(idx) } }
                } label: {
                    VStack(spacing: 5) {
                        Image(systemName: part.1).font(.system(size: 18, weight: .bold))
                        Text(part.0).font(.system(size: 7, weight: .black)).lineLimit(1)
                    }
                    .frame(maxWidth: .infinity).padding(.vertical, 10)
                    .foregroundStyle(installed.contains(idx) ? ForgePalette.acid : ForgePalette.ink)
                    .background(ForgePalette.raised.opacity(installed.contains(idx) ? 0.9 : 0.45), in: RoundedRectangle(cornerRadius: 10))
                    .overlay(RoundedRectangle(cornerRadius: 10).stroke(selectedPart == idx ? ForgePalette.acid : ForgePalette.line))
                }.buttonStyle(.plain)
            }
            Spacer()
            Button { withAnimation { installed.removeAll(); selectedPart = nil } } label: {
                Image(systemName: "arrow.counterclockwise").padding(10).frame(maxWidth: .infinity).background(ForgePalette.raised, in: RoundedRectangle(cornerRadius: 10))
            }.buttonStyle(.plain)
        }.padding(9).background(ForgePalette.panel.opacity(0.94), in: RoundedRectangle(cornerRadius: 16)).overlay(RoundedRectangle(cornerRadius: 16).stroke(ForgePalette.line))
    }

    private var bench: some View {
        ZStack {
            RoundedRectangle(cornerRadius: 18).fill(LinearGradient(colors: [Color(red:0.07,green:0.075,blue:0.07), Color.black], startPoint: .top, endPoint: .bottom))
            Canvas { context, size in
                let step: CGFloat = 28
                var path = Path()
                stride(from: CGFloat(0), through: size.width, by: step).forEach { x in path.move(to: CGPoint(x:x,y:0)); path.addLine(to: CGPoint(x:x,y:size.height)) }
                stride(from: CGFloat(0), through: size.height, by: step).forEach { y in path.move(to: CGPoint(x:0,y:y)); path.addLine(to: CGPoint(x:size.width,y:y)) }
                context.stroke(path, with: .color(.white.opacity(0.035)), lineWidth: 0.6)
            }.clipShape(RoundedRectangle(cornerRadius: 18))

            VStack(spacing: 8) {
                HStack {
                    VStack(alignment:.leading,spacing:2) {
                        Text("ФИЗИЧЕСКИЙ ВЕРСТАК").font(.system(size:8,weight:.black,design:.monospaced)).tracking(1).foregroundStyle(ForgePalette.acid)
                        Text(game.selectedDevice.title).font(.system(size:18,weight:.black,design:.rounded))
                    }
                    Spacer()
                    Text("\(installed.count)/\(parts.count) УЗЛОВ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.muted)
                }
                Spacer(minLength: 0)
                ZStack {
                    RoundedRectangle(cornerRadius: 22).fill(Color.black.opacity(0.72)).overlay(RoundedRectangle(cornerRadius:22).stroke(ForgePalette.cyan.opacity(0.35),lineWidth:2)).shadow(color:ForgePalette.cyan.opacity(0.12),radius:18)
                    RoundedRectangle(cornerRadius: 14).stroke(style: StrokeStyle(lineWidth:1,dash:[5,5])).foregroundStyle(Color.white.opacity(0.09)).padding(14)
                    if installed.contains(0) { RoundedRectangle(cornerRadius: 12).fill(Color.white.opacity(0.07)).frame(width:220,height:120).overlay(RoundedRectangle(cornerRadius:12).stroke(Color.white.opacity(0.16))) }
                    if installed.contains(1) { circuitBoard.offset(x:25,y:5).transition(.scale.combined(with:.opacity)) }
                    if installed.contains(2) { coil.offset(x:-78,y:18).transition(.scale.combined(with:.opacity)) }
                    if installed.contains(3) { cable.transition(.opacity) }
                    if installed.contains(4) { module.offset(x:76,y:-34).transition(.scale.combined(with:.opacity)) }
                    if installed.isEmpty {
                        VStack(spacing:7) { Image(systemName:"hand.tap.fill").font(.system(size:28)).foregroundStyle(ForgePalette.acid); Text("ВЫБЕРИ ДЕТАЛЬ СЛЕВА").font(.system(size:9,weight:.black,design:.monospaced)); Text("Собери устройство по узлам, а не одной кнопкой").font(.system(size:8)).foregroundStyle(ForgePalette.muted) }
                    }
                }.frame(maxWidth: 440, maxHeight: 230)
                Spacer(minLength: 0)
                HStack(spacing:8) {
                    action("Осмотр", "viewfinder", ForgePalette.cyan) { pulse.toggle() }
                    action("Разобрать", "screwdriver.fill", ForgePalette.amber) { if let p = installed.randomElement() { withAnimation { installed.remove(p) } } }
                    action("Проверить", "waveform.path.ecg", ForgePalette.acid) { pulse.toggle() }
                    action("Завершить", "checkmark.seal.fill", ForgePalette.acid, disabled: installed.count < parts.count) {
                        installed.removeAll(); game.craft(game.selectedDevice)
                    }
                }
            }.padding(14)
        }.overlay(RoundedRectangle(cornerRadius:18).stroke(ForgePalette.line))
    }

    private var diagnostics: some View {
        VStack(alignment:.leading,spacing:10) {
            Text("LIVE DIAGNOSTICS").font(.system(size:8,weight:.black,design:.monospaced)).tracking(1).foregroundStyle(ForgePalette.cyan)
            Text("Стенд видит сборку").font(.system(size:15,weight:.black,design:.rounded))
            miniGraph.frame(height:70)
            metric("КОНТУР", installed.contains(0) ? "OK" : "OPEN", installed.contains(0))
            metric("ЛОГИКА", installed.contains(1) ? "SYNC" : "—", installed.contains(1))
            metric("ПИТАНИЕ", installed.contains(2) ? "STABLE" : "OFF", installed.contains(2))
            metric("ШИНА", installed.contains(3) ? "LINK" : "—", installed.contains(3))
            Divider().overlay(ForgePalette.line)
            Text("ИННОВАЦИЯ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.amber)
            Text("Каждый заказ можно собрать разной конфигурацией. Позже узлы получат качество, перегрев и совместимость — тест будет находить реальные игровые дефекты.").font(.system(size:8,weight:.medium)).foregroundStyle(ForgePalette.muted)
            Spacer()
        }.padding(12).background(ForgePalette.panel.opacity(0.94),in:RoundedRectangle(cornerRadius:16)).overlay(RoundedRectangle(cornerRadius:16).stroke(ForgePalette.line))
    }

    private func metric(_ name:String,_ value:String,_ good:Bool)->some View { HStack { Text(name).font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.muted); Spacer(); Circle().fill(good ? ForgePalette.acid : ForgePalette.red).frame(width:5); Text(value).font(.system(size:8,weight:.black,design:.monospaced)) } }

    private var miniGraph: some View { Canvas { ctx,size in var p=Path(); p.move(to:CGPoint(x:0,y:size.height*0.65)); for i in 0...20 { let x=size.width*CGFloat(i)/20; let y=size.height*(0.55 + CGFloat((i*7)%9)/45); p.addLine(to:CGPoint(x:x,y:y)) }; ctx.stroke(p,with:.color(ForgePalette.cyan),lineWidth:1.4) }.background(Color.black.opacity(0.35),in:RoundedRectangle(cornerRadius:8)).overlay(RoundedRectangle(cornerRadius:8).stroke(ForgePalette.line)) }
    private var circuitBoard: some View { ZStack { RoundedRectangle(cornerRadius:7).fill(Color(red:0.05,green:0.23,blue:0.18)).frame(width:125,height:78); ForEach(0..<6,id:\.self){i in Circle().fill(i%2==0 ? ForgePalette.cyan : ForgePalette.amber).frame(width:9,height:9).offset(x:CGFloat((i%3)*28-28),y:CGFloat((i/3)*28-14)) }; RoundedRectangle(cornerRadius:3).fill(Color.black).frame(width:32,height:24) }.overlay(RoundedRectangle(cornerRadius:7).stroke(ForgePalette.acid.opacity(0.5))) }
    private var coil: some View { ZStack { Circle().fill(Color.black).frame(width:62,height:62); ForEach(0..<5,id:\.self){i in Circle().stroke(ForgePalette.amber.opacity(0.9),lineWidth:3).frame(width:CGFloat(52-i*7),height:CGFloat(52-i*7)) } } }
    private var cable: some View { Capsule().stroke(ForgePalette.red,lineWidth:4).frame(width:150,height:55).rotationEffect(.degrees(-10)).offset(y:18) }
    private var module: some View { RoundedRectangle(cornerRadius:5).fill(Color.black).frame(width:52,height:38).overlay(VStack(spacing:3){Text("UF-X").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.acid); HStack(spacing:3){ForEach(0..<4,id:\.self){_ in Circle().fill(ForgePalette.cyan).frame(width:3)}}}).overlay(RoundedRectangle(cornerRadius:5).stroke(Color.white.opacity(0.2))) }
    private func action(_ title:String,_ icon:String,_ tint:Color,disabled:Bool=false,_ run:@escaping()->Void)->some View { Button(action:run){ HStack(spacing:5){Image(systemName:icon);Text(title).font(.system(size:8,weight:.black))}.padding(.horizontal,10).padding(.vertical,9).background(tint.opacity(0.11),in:RoundedRectangle(cornerRadius:9)).overlay(RoundedRectangle(cornerRadius:9).stroke(tint.opacity(0.3))) }.buttonStyle(.plain).disabled(disabled).opacity(disabled ? 0.35:1) }
}
