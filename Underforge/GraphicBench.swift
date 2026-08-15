import SwiftUI

struct FullGraphicBenchView: View {
    @EnvironmentObject private var game:GameState
    @State private var installed:Set<Int>=[]
    @State private var solder:Double=48
    @State private var tested=false
    var body: some View {
        ZStack {
            BenchBackdrop()
            HStack(spacing:10) {
                PartsColumn(installed:$installed)
                BenchCore(game:game,installed:$installed,solder:$solder,tested:$tested)
                DiagnosticsColumn(installed:installed,solder:solder,tested:tested)
            }.padding(10)
        }
    }
}

private struct PartsColumn: View {
    @Binding var installed:Set<Int>
    private let names=["Корпус","Плата","Катушка","Шлейф","Модуль"]
    private let icons=["rectangle.3.group.fill","cpu.fill","hurricane","cable.connector","square.stack.3d.up.fill"]
    var body: some View {
        VStack(spacing:7) {
            Text("ДЕТАЛИ").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.cyan)
            ForEach(0..<5,id:\.self) { i in
                Button { installed.insert(i) } label: {
                    HStack { Image(systemName:icons[i]); Text(names[i]).font(.system(size:8,weight:.black)); Spacer(); Image(systemName:installed.contains(i) ? "checkmark.circle.fill":"plus.circle").foregroundStyle(installed.contains(i) ? .green:.white.opacity(0.4)) }
                        .padding(10).background(.black.opacity(0.70),in:RoundedRectangle(cornerRadius:9))
                }.buttonStyle(.plain)
            }
            Spacer()
        }.padding(10).frame(width:150).background(.black.opacity(0.72),in:RoundedRectangle(cornerRadius:14))
    }
}

private struct BenchCore: View {
    @ObservedObject var game:GameState
    @Binding var installed:Set<Int>
    @Binding var solder:Double
    @Binding var tested:Bool
    var body: some View {
        VStack(spacing:8) {
            HStack { VStack(alignment:.leading){Text("WORKBENCH / LIVE").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.green);Text(game.selectedDevice.title).font(.system(size:19,weight:.black,design:.rounded))}; Spacer(); Text("\(installed.count)/5 УЗЛОВ").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.yellow) }
            DeviceGraphic(installed:installed)
            HStack { Text("ПАЙКА").font(.system(size:7,weight:.black,design:.monospaced)); Slider(value:$solder,in:0...100).tint(solder>40 && solder<65 ? .green:.orange); Text("\(Int(solder))°").font(.system(size:8,weight:.black,design:.monospaced)).frame(width:32) }
                .padding(9).background(.black.opacity(0.70),in:RoundedRectangle(cornerRadius:10))
            HStack {
                BAction(title:"СБРОС",icon:"arrow.counterclockwise",accent:.gray){installed.removeAll();tested=false}
                BAction(title:"СТЕНД-ТЕСТ",icon:"waveform.path.ecg",accent:.cyan,disabled:installed.count<5){tested=solder>40 && solder<65}
                BAction(title:"ЗАВЕРШИТЬ",icon:"checkmark.seal.fill",accent:.green,disabled:!tested){game.craft(game.selectedDevice);installed.removeAll();tested=false}
            }
        }.padding(12)
    }
}

private struct DeviceGraphic: View {
    let installed:Set<Int>
    var body: some View {
        ZStack {
            RoundedRectangle(cornerRadius:18).fill(.black.opacity(0.66)).overlay(RoundedRectangle(cornerRadius:18).stroke(.cyan.opacity(0.26)))
            RoundedRectangle(cornerRadius:12).fill(Color(red:0.16,green:0.15,blue:0.12)).frame(width:300,height:170)
            if installed.contains(0){RoundedRectangle(cornerRadius:14).stroke(.gray,lineWidth:8).frame(width:260,height:145)}
            if installed.contains(1){RoundedRectangle(cornerRadius:7).fill(.green.opacity(0.36)).frame(width:125,height:78).overlay(Text("PCB").font(.system(size:13,weight:.black,design:.monospaced)).foregroundStyle(.green))}
            if installed.contains(2){Coil().offset(x:-92,y:25)}
            if installed.contains(3){Capsule().stroke(.red,lineWidth:5).frame(width:165,height:55).rotationEffect(.degrees(-8)).offset(y:25)}
            if installed.contains(4){RoundedRectangle(cornerRadius:5).fill(.black).frame(width:58,height:40).overlay(Text("UF-X").font(.system(size:8,weight:.black,design:.monospaced)).foregroundStyle(.cyan)).offset(x:90,y:-45)}
            if installed.isEmpty { VStack(spacing:6){Image(systemName:"hand.tap.fill").font(.system(size:30)).foregroundStyle(.yellow);Text("ВЫБЕРИ ДЕТАЛЬ СЛЕВА").font(.system(size:9,weight:.black,design:.monospaced))} }
        }.frame(maxWidth:.infinity,maxHeight:.infinity)
    }
}

private struct DiagnosticsColumn: View {
    let installed:Set<Int>; let solder:Double; let tested:Bool
    private let names=["КОРПУС","ПЛАТА","КАТУШКА","ШЛЕЙФ","МОДУЛЬ"]
    var body: some View {
        VStack(alignment:.leading,spacing:8) {
            Text("ДИАГНОСТИКА").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(.cyan)
            Text(tested ? "Система готова":"Ожидаю тест").font(.system(size:15,weight:.black,design:.rounded))
            ForEach(0..<5,id:\.self) { i in HStack{Circle().fill(installed.contains(i) ? .green:.red).frame(width:6);Text(names[i]).font(.system(size:7,weight:.black,design:.monospaced));Spacer();Text(installed.contains(i) ? "OK":"OPEN").font(.system(size:7,weight:.black,design:.monospaced)).foregroundStyle(installed.contains(i) ? .green:.red)} }
            Divider().overlay(.white.opacity(0.12))
            Text("Пайка 40–65°").font(.system(size:8,weight:.black)).foregroundStyle((solder>40 && solder<65) ? .green:.orange)
            Text(tested ? "Все игровые контуры прошли проверку.":"Собери пять узлов и выставь пайку в рабочий диапазон.").font(.system(size:8,weight:.medium)).foregroundStyle(.white.opacity(0.58))
            Spacer()
        }.padding(11).frame(width:170).background(.black.opacity(0.78),in:RoundedRectangle(cornerRadius:14))
    }
}

private struct Coil: View { var body: some View { ZStack{ForEach(0..<5,id:\.self){i in Circle().stroke(.orange,lineWidth:3).frame(width:CGFloat(60-i*8),height:CGFloat(60-i*8))}} } }
private struct BenchBackdrop: View { var body: some View { ZStack { LinearGradient(colors:[Color(red:0.02,green:0.03,blue:0.04),Color(red:0.11,green:0.06,blue:0.03)],startPoint:.top,endPoint:.bottom); Canvas{c,s in var p=Path();stride(from:CGFloat(0),through:s.width,by:28).forEach{x in p.move(to:.init(x:x,y:0));p.addLine(to:.init(x:x,y:s.height))};stride(from:CGFloat(0),through:s.height,by:28).forEach{y in p.move(to:.init(x:0,y:y));p.addLine(to:.init(x:s.width,y:y))};c.stroke(p,with:.color(.white.opacity(0.025)),lineWidth:0.6)}; VStack{HStack{Spacer();Text("FIX  BUILD  REPEAT").font(.system(size:12,weight:.black,design:.monospaced)).foregroundStyle(.cyan).shadow(color:.cyan,radius:8).padding(.trailing,36)};Spacer()}.padding(.top,18) } } }
private struct BAction: View { let title:String;let icon:String;let accent:Color;var disabled=false;let action:()->Void;var body: some View { Button(action:action){HStack(spacing:6){Image(systemName:icon);Text(title).font(.system(size:8,weight:.black))}.foregroundStyle(disabled ? .white.opacity(0.35):.black).padding(.horizontal,11).padding(.vertical,9).background(accent.opacity(0.85),in:RoundedRectangle(cornerRadius:9))}.buttonStyle(.plain).disabled(disabled) } }
