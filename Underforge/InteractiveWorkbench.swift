import SwiftUI

struct InteractiveWorkbench: View {
    @EnvironmentObject private var game: GameState

    @State private var installed: Set<Int> = []
    @State private var grades: [Int:Int] = [:]
    @State private var selectedPart: Int? = nil
    @State private var solder: Double = 0.18
    @State private var inspected = false
    @State private var tested = false
    @State private var defect: String? = nil
    @State private var scanPhase: Double = 0

    private let parts = [
        ("Корпус", "rectangle.3.group.fill"),
        ("Плата", "cpu.fill"),
        ("Катушка", "hurricane"),
        ("Шлейф", "cable.connector"),
        ("Модуль", "square.stack.3d.up.fill")
    ]

    private var allInstalled: Bool { installed.count == parts.count }
    private var solderGood: Bool { solder >= 0.44 && solder <= 0.64 }
    private var averageGrade: Double {
        guard !installed.isEmpty else { return 0 }
        return Double(installed.reduce(0) { $0 + (grades[$1] ?? 1) }) / Double(installed.count)
    }
    private var quality: Int {
        let base = Int(averageGrade * 27)
        let solderBonus = solderGood ? 22 : max(0, 16 - Int(abs(solder - 0.54) * 70))
        return min(100, base + solderBonus + (inspected ? 8 : 0))
    }
    private var canFinish: Bool { allInstalled && tested && defect == nil && solderGood && game.canCraft(game.selectedDevice) }

    var body: some View {
        GeometryReader { geo in
            HStack(spacing: 9) {
                rack.frame(width: max(118, geo.size.width * 0.17))
                bench
                diagnostics.frame(width: max(175, geo.size.width * 0.25))
            }
        }
    }

    private var rack: some View {
        VStack(spacing: 7) {
            HStack {
                VStack(alignment:.leading,spacing:1) {
                    Text("PARTS RACK").font(.system(size:7,weight:.black,design:.monospaced)).tracking(1).foregroundStyle(ForgePalette.acid)
                    Text("Выбор узлов").font(.system(size:11,weight:.black))
                }
                Spacer()
            }

            ForEach(Array(parts.enumerated()), id: \.offset) { idx, part in
                Button {
                    selectedPart = idx
                    if installed.contains(idx) {
                        grades[idx] = ((grades[idx] ?? 1) + 1) % 3
                        tested = false; defect = nil
                    } else {
                        installed.insert(idx)
                        grades[idx] = 1
                        tested = false; defect = nil
                    }
                } label: {
                    HStack(spacing:7) {
                        ZStack {
                            RoundedRectangle(cornerRadius:7).fill(installed.contains(idx) ? ForgePalette.acid.opacity(0.10) : ForgePalette.raised)
                            Image(systemName:part.1).font(.system(size:14,weight:.bold)).foregroundStyle(installed.contains(idx) ? ForgePalette.acid : ForgePalette.muted)
                        }.frame(width:34,height:34)
                        VStack(alignment:.leading,spacing:2) {
                            Text(part.0).font(.system(size:8,weight:.black)).foregroundStyle(ForgePalette.ink).lineLimit(1)
                            Text(installed.contains(idx) ? gradeName(grades[idx] ?? 1) : "НЕ УСТАНОВЛЕН").font(.system(size:6,weight:.black,design:.monospaced)).foregroundStyle(installed.contains(idx) ? gradeColor(grades[idx] ?? 1) : ForgePalette.muted)
                        }
                        Spacer()
                        if installed.contains(idx) { Text("Q\(grades[idx] ?? 1)").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(gradeColor(grades[idx] ?? 1)) }
                    }
                    .padding(7)
                    .background(selectedPart == idx ? ForgePalette.raised : Color.clear,in:RoundedRectangle(cornerRadius:10))
                    .overlay(RoundedRectangle(cornerRadius:10).stroke(selectedPart == idx ? ForgePalette.acid.opacity(0.45):ForgePalette.line))
                }.buttonStyle(.plain)
            }

            Text("Повторное нажатие меняет класс детали: восстановленная / штатная / точная. Класс влияет на стабильность и цену ошибки.")
                .font(.system(size:6.5,weight:.medium)).foregroundStyle(ForgePalette.muted).fixedSize(horizontal:false,vertical:true)

            Spacer(minLength:0)
            Button { resetAssembly() } label: {
                HStack { Image(systemName:"arrow.counterclockwise"); Text("РАЗОБРАТЬ ВСЁ").font(.system(size:7,weight:.black)) }
                    .padding(9).frame(maxWidth:.infinity).background(ForgePalette.red.opacity(0.08),in:RoundedRectangle(cornerRadius:9)).overlay(RoundedRectangle(cornerRadius:9).stroke(ForgePalette.red.opacity(0.25)))
            }.buttonStyle(.plain)
        }
        .padding(10).background(ForgePalette.panel.opacity(0.95),in:RoundedRectangle(cornerRadius:16)).overlay(RoundedRectangle(cornerRadius:16).stroke(ForgePalette.line))
    }

    private var bench: some View {
        ZStack {
            RoundedRectangle(cornerRadius:18).fill(LinearGradient(colors:[Color(red:0.075,green:0.078,blue:0.072),Color.black],startPoint:.top,endPoint:.bottom))
            grid

            VStack(spacing:7) {
                HStack {
                    VStack(alignment:.leading,spacing:2) {
                        Text("WORKBENCH / LIVE").font(.system(size:7,weight:.black,design:.monospaced)).tracking(1).foregroundStyle(ForgePalette.acid)
                        Text(game.selectedDevice.title).font(.system(size:17,weight:.black,design:.rounded))
                    }
                    Spacer()
                    VStack(alignment:.trailing,spacing:2) {
                        Text("QUALITY \(quality)%").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(quality >= 72 ? ForgePalette.acid : ForgePalette.amber)
                        Text("\(installed.count)/5 УЗЛОВ").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.muted)
                    }
                }

                ZStack {
                    RoundedRectangle(cornerRadius:20).fill(Color.black.opacity(0.70)).overlay(RoundedRectangle(cornerRadius:20).stroke(ForgePalette.cyan.opacity(inspected ? 0.45:0.18),lineWidth:1.4))
                    RoundedRectangle(cornerRadius:13).stroke(style:StrokeStyle(lineWidth:1,dash:[4,5])).foregroundStyle(Color.white.opacity(0.07)).padding(13)

                    if installed.contains(0) { chassis }
                    if installed.contains(3) { cable }
                    if installed.contains(1) { circuitBoard.offset(x:24,y:6).transition(.scale.combined(with:.opacity)) }
                    if installed.contains(2) { coil.offset(x:-76,y:18).transition(.scale.combined(with:.opacity)) }
                    if installed.contains(4) { module.offset(x:78,y:-36).transition(.scale.combined(with:.opacity)) }

                    if inspected {
                        Rectangle().fill(LinearGradient(colors:[.clear,ForgePalette.cyan.opacity(0.28),.clear],startPoint:.leading,endPoint:.trailing)).frame(width:34).offset(x:scanPhase).blendMode(.screen)
                    }

                    if installed.isEmpty {
                        VStack(spacing:6) {
                            Image(systemName:"hand.point.left.fill").font(.system(size:27)).foregroundStyle(ForgePalette.acid)
                            Text("СОБЕРИ УСТРОЙСТВО ИЗ УЗЛОВ").font(.system(size:8,weight:.black,design:.monospaced))
                            Text("Не рецепт-кнопка: конфигурация, пайка, тест, дефекты").font(.system(size:7)).foregroundStyle(ForgePalette.muted)
                        }
                    }
                }
                .frame(maxWidth:455,maxHeight:215)
                .clipped()

                solderStation

                HStack(spacing:6) {
                    action("СКАН", "viewfinder", ForgePalette.cyan) {
                        inspected = true; tested = false; defect = nil
                        withAnimation(.linear(duration:0.65)) { scanPhase = 200 }
                        DispatchQueue.main.asyncAfter(deadline:.now()+0.7) { scanPhase = -200 }
                    }
                    action("СНЯТЬ УЗЕЛ", "screwdriver.fill", ForgePalette.amber, disabled:installed.isEmpty) {
                        if let p = selectedPart, installed.contains(p) { installed.remove(p) } else if let p = installed.randomElement() { installed.remove(p) }
                        tested=false; defect=nil
                    }
                    action("СТЕНД-ТЕСТ", "waveform.path.ecg", ForgePalette.cyan, disabled:!allInstalled) { runTest() }
                    action("ЗАКРЫТЬ КОРПУС", "checkmark.seal.fill", ForgePalette.acid, disabled:!canFinish) { finish() }
                }
            }.padding(13)
        }
        .overlay(RoundedRectangle(cornerRadius:18).stroke(ForgePalette.line))
    }

    private var solderStation: some View {
        HStack(spacing:9) {
            Image(systemName:"scope").foregroundStyle(solderGood ? ForgePalette.acid : ForgePalette.amber)
            VStack(alignment:.leading,spacing:2) {
                HStack { Text("ПАЙКА ШИНЫ").font(.system(size:7,weight:.black,design:.monospaced)); Spacer(); Text("\(Int(solder*100))°").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(solderGood ? ForgePalette.acid:ForgePalette.amber) }
                Slider(value:$solder,in:0...1).tint(solderGood ? ForgePalette.acid:ForgePalette.amber).onChange(of:solder){_,_ in tested=false; defect=nil}
            }
            Text("44—64").font(.system(size:6,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.muted)
        }
        .padding(.horizontal,9).padding(.vertical,6).background(ForgePalette.raised.opacity(0.55),in:RoundedRectangle(cornerRadius:9))
    }

    private var diagnostics: some View {
        VStack(alignment:.leading,spacing:8) {
            HStack { Text("DIAGNOSTICS").font(.system(size:7,weight:.black,design:.monospaced)).tracking(1).foregroundStyle(ForgePalette.cyan); Spacer(); Circle().fill(tested && defect == nil ? ForgePalette.acid:ForgePalette.amber).frame(width:6) }
            Text(tested ? (defect == nil ? "Сборка стабильна" : "Найден дефект") : "Ожидаю стенд-тест").font(.system(size:14,weight:.black,design:.rounded))
            miniGraph.frame(height:62)
            metric("КОРПУС",installed.contains(0) ? "LOCK":"OPEN",installed.contains(0))
            metric("ЛОГИКА",installed.contains(1) ? gradeShort(1):"—",installed.contains(1))
            metric("ПИТАНИЕ",installed.contains(2) ? gradeShort(2):"OFF",installed.contains(2))
            metric("ШИНА",installed.contains(3) ? (solderGood ? "CLEAN":"NOISY"):"—",installed.contains(3) && solderGood)
            metric("МОДУЛЬ",installed.contains(4) ? gradeShort(4):"—",installed.contains(4))

            Divider().overlay(ForgePalette.line)
            if let defect {
                VStack(alignment:.leading,spacing:4) {
                    Label("ДЕФЕКТ",systemImage:"exclamationmark.triangle.fill").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.red)
                    Text(defect).font(.system(size:8,weight:.bold)).foregroundStyle(ForgePalette.ink)
                    Text("Исправь причину и повтори стенд-тест.").font(.system(size:7)).foregroundStyle(ForgePalette.muted)
                }.padding(8).background(ForgePalette.red.opacity(0.08),in:RoundedRectangle(cornerRadius:9))
            } else if tested {
                VStack(alignment:.leading,spacing:3) {
                    Text("PASS / \(quality)%").font(.system(size:10,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.acid)
                    Text("Устройство можно закрывать и сдавать в общий шкаф.").font(.system(size:7)).foregroundStyle(ForgePalette.muted)
                }
            } else {
                Text("Стенд не просто подтверждает кнопку: ошибка класса детали или плохая пайка блокирует устройство.").font(.system(size:7,weight:.medium)).foregroundStyle(ForgePalette.muted)
            }

            Spacer(minLength:0)
            VStack(alignment:.leading,spacing:4) {
                Text("СХЕМА ЗАКАЗА").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.amber)
                Text("Минимум Q1 на всех узлах. Q2/Q3 повышают стабильность. Пайка должна попасть в зелёное окно; дешёвые узлы увеличивают шанс скрытого дефекта.").font(.system(size:7,weight:.medium)).foregroundStyle(ForgePalette.muted)
            }
        }
        .padding(11).background(ForgePalette.panel.opacity(0.95),in:RoundedRectangle(cornerRadius:16)).overlay(RoundedRectangle(cornerRadius:16).stroke(ForgePalette.line))
    }

    private func runTest() {
        guard allInstalled else { return }
        tested = true
        if !solderGood {
            defect = solder < 0.44 ? "Холодная пайка: сопротивление шины скачет." : "Перегрев контактов: изоляция поплыла."
            return
        }
        let weak = installed.filter { (grades[$0] ?? 1) == 0 }.count
        if weak >= 2 {
            defect = "Несовместимость восстановленных узлов: дрейф сигнала под нагрузкой."
        } else if weak == 1 && Int.random(in:0...2) == 0 {
            defect = "Скрытый дефект Q0: стенд поймал нестабильность после прогрева."
        } else if !inspected && Int.random(in:0...3) == 0 {
            defect = "Пропущен визуальный осмотр: разъём установлен с перекосом."
        } else {
            defect = nil
        }
    }

    private func finish() {
        guard canFinish else { return }
        game.craft(game.selectedDevice)
        resetAssembly()
    }

    private func resetAssembly() {
        withAnimation(.easeInOut(duration:0.2)) {
            installed.removeAll(); grades.removeAll(); selectedPart=nil; solder=0.18; inspected=false; tested=false; defect=nil
        }
    }

    private func gradeName(_ grade:Int)->String { grade == 0 ? "ВОССТАНОВЛЕННАЯ" : grade == 1 ? "ШТАТНАЯ" : "ТОЧНАЯ" }
    private func gradeShort(_ idx:Int)->String { let g=grades[idx] ?? 1; return g == 0 ? "Q0" : g == 1 ? "Q1" : "Q2" }
    private func gradeColor(_ grade:Int)->Color { grade == 0 ? ForgePalette.red : grade == 1 ? ForgePalette.amber : ForgePalette.acid }

    private func metric(_ name:String,_ value:String,_ good:Bool)->some View {
        HStack { Text(name).font(.system(size:6.5,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.muted); Spacer(); Circle().fill(good ? ForgePalette.acid:ForgePalette.red).frame(width:5); Text(value).font(.system(size:7,weight:.black,design:.monospaced)) }
    }

    private var grid: some View {
        Canvas { context,size in
            var p=Path(); let step:CGFloat=26
            stride(from:CGFloat(0),through:size.width,by:step).forEach{x in p.move(to:CGPoint(x:x,y:0));p.addLine(to:CGPoint(x:x,y:size.height))}
            stride(from:CGFloat(0),through:size.height,by:step).forEach{y in p.move(to:CGPoint(x:0,y:y));p.addLine(to:CGPoint(x:size.width,y:y))}
            context.stroke(p,with:.color(.white.opacity(0.03)),lineWidth:0.6)
        }.clipShape(RoundedRectangle(cornerRadius:18))
    }

    private var miniGraph: some View {
        Canvas { ctx,size in
            var p=Path(); p.move(to:CGPoint(x:0,y:size.height*0.62))
            for i in 0...24 { let x=size.width*CGFloat(i)/24; let noise=solderGood ? CGFloat((i*5)%7)/55 : CGFloat((i*13)%17)/25; let y=size.height*(0.50+noise); p.addLine(to:CGPoint(x:x,y:y)) }
            ctx.stroke(p,with:.color(solderGood ? ForgePalette.cyan:ForgePalette.red),lineWidth:1.3)
        }.background(Color.black.opacity(0.38),in:RoundedRectangle(cornerRadius:8)).overlay(RoundedRectangle(cornerRadius:8).stroke(ForgePalette.line))
    }

    private var chassis: some View { RoundedRectangle(cornerRadius:12).fill(Color.white.opacity(0.065)).frame(width:228,height:124).overlay(RoundedRectangle(cornerRadius:12).stroke(Color.white.opacity(0.18),lineWidth:1.3)).shadow(color:.black,radius:8) }
    private var circuitBoard: some View { ZStack { RoundedRectangle(cornerRadius:7).fill(Color(red:0.04,green:0.24,blue:0.17)).frame(width:126,height:78); ForEach(0..<8,id:\.self){i in Circle().fill(i%3==0 ? ForgePalette.amber:ForgePalette.cyan).frame(width:7,height:7).offset(x:CGFloat((i%4)*25-38),y:CGFloat((i/4)*30-15))}; RoundedRectangle(cornerRadius:3).fill(Color.black).frame(width:34,height:25) }.overlay(RoundedRectangle(cornerRadius:7).stroke(ForgePalette.acid.opacity(0.48))) }
    private var coil: some View { ZStack { Circle().fill(Color.black).frame(width:63,height:63); ForEach(0..<6,id:\.self){i in Circle().stroke(ForgePalette.amber.opacity(0.92),lineWidth:2.7).frame(width:CGFloat(54-i*7),height:CGFloat(54-i*7))} } }
    private var cable: some View { Capsule().stroke(ForgePalette.red,lineWidth:4).frame(width:154,height:55).rotationEffect(.degrees(-9)).offset(y:18) }
    private var module: some View { RoundedRectangle(cornerRadius:5).fill(Color.black).frame(width:54,height:39).overlay(VStack(spacing:3){Text("UF-X").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(ForgePalette.acid);HStack(spacing:3){ForEach(0..<4,id:\.self){_ in Circle().fill(ForgePalette.cyan).frame(width:3)}}}).overlay(RoundedRectangle(cornerRadius:5).stroke(Color.white.opacity(0.2))) }

    private func action(_ title:String,_ icon:String,_ tint:Color,disabled:Bool=false,_ run:@escaping()->Void)->some View {
        Button(action:run) { HStack(spacing:4){Image(systemName:icon);Text(title).font(.system(size:7,weight:.black))}.padding(.horizontal,8).padding(.vertical,8).background(tint.opacity(0.10),in:RoundedRectangle(cornerRadius:8)).overlay(RoundedRectangle(cornerRadius:8).stroke(tint.opacity(0.28))) }
            .buttonStyle(.plain).disabled(disabled).opacity(disabled ? 0.28:1)
    }
}
