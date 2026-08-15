import SwiftUI
import UIKit

private struct JunkPiece: Identifiable {
    let id: Int
    let title: String
    let art: JunkArt.Kind
    let x: CGFloat
    let y: CGFloat
    let scale: CGFloat
    let rotation: Double
}

private enum JunkArt {
    enum Kind: CaseIterable {
        case controller, phone, board, gpu, camera, headphones, psu, multimeter, earbuds, watch, coil, ram
    }

    static let rects: [Kind: CGRect] = [
        .controller: CGRect(x: 0.00, y: 0.25, width: 0.29, height: 0.34),
        .phone: CGRect(x: 0.30, y: 0.19, width: 0.22, height: 0.55),
        .board: CGRect(x: 0.46, y: 0.12, width: 0.26, height: 0.46),
        .gpu: CGRect(x: 0.57, y: 0.31, width: 0.29, height: 0.42),
        .camera: CGRect(x: 0.72, y: 0.05, width: 0.24, height: 0.36),
        .headphones: CGRect(x: 0.44, y: 0.00, width: 0.30, height: 0.34),
        .psu: CGRect(x: 0.20, y: 0.00, width: 0.27, height: 0.28),
        .multimeter: CGRect(x: 0.80, y: 0.30, width: 0.20, height: 0.38),
        .earbuds: CGRect(x: 0.37, y: 0.58, width: 0.19, height: 0.31),
        .watch: CGRect(x: 0.52, y: 0.57, width: 0.16, height: 0.38),
        .coil: CGRect(x: 0.25, y: 0.67, width: 0.16, height: 0.29),
        .ram: CGRect(x: 0.40, y: 0.45, width: 0.23, height: 0.28)
    ]

    static func image(_ kind: Kind) -> UIImage {
        guard let source = UIImage(named: "junk_atlas") ?? UIImage(named: "junk_atlas2"),
              let cg = source.cgImage,
              let r = rects[kind] else { return UIImage(systemName: "cpu.fill")! }
        let px = CGRect(x: r.minX * CGFloat(cg.width), y: r.minY * CGFloat(cg.height), width: r.width * CGFloat(cg.width), height: r.height * CGFloat(cg.height)).integral
        guard let cropped = cg.cropping(to: px) else { return source }
        return UIImage(cgImage: cropped)
    }
}

struct JunkyardView: View {
    @EnvironmentObject private var game: GameState
    @State private var selected: Int? = nil
    @State private var backpack: Set<Int> = []
    @State private var dismantled: Set<Int> = []
    @State private var sortedCount = 0
    @State private var hintPulse = false
    private let capacity = 6

    private let pieces: [JunkPiece] = [
        .init(id: 0, title: "Разбитый контроллер", art: .controller, x: 0.14, y: 0.34, scale: 1.00, rotation: -12),
        .init(id: 1, title: "Телефон с треснувшим экраном", art: .phone, x: 0.30, y: 0.28, scale: 0.88, rotation: 8),
        .init(id: 2, title: "Старая системная плата", art: .board, x: 0.48, y: 0.33, scale: 1.08, rotation: -7),
        .init(id: 3, title: "Убитая видеокарта", art: .gpu, x: 0.68, y: 0.30, scale: 1.08, rotation: 11),
        .init(id: 4, title: "Камера без объектива", art: .camera, x: 0.84, y: 0.35, scale: 0.92, rotation: -4),
        .init(id: 5, title: "Наушники", art: .headphones, x: 0.21, y: 0.58, scale: 0.95, rotation: 14),
        .init(id: 6, title: "Блок питания", art: .psu, x: 0.42, y: 0.56, scale: 0.92, rotation: -10),
        .init(id: 7, title: "Старый мультиметр", art: .multimeter, x: 0.61, y: 0.59, scale: 0.85, rotation: 6),
        .init(id: 8, title: "Кейс наушников", art: .earbuds, x: 0.78, y: 0.58, scale: 0.75, rotation: -8),
        .init(id: 9, title: "Разбитые часы", art: .watch, x: 0.90, y: 0.58, scale: 0.70, rotation: 13),
        .init(id: 10, title: "Медная катушка", art: .coil, x: 0.11, y: 0.72, scale: 0.72, rotation: 3),
        .init(id: 11, title: "Планка памяти", art: .ram, x: 0.32, y: 0.72, scale: 0.75, rotation: -6),
        .init(id: 12, title: "Контроллер без стика", art: .controller, x: 0.51, y: 0.73, scale: 0.72, rotation: 18),
        .init(id: 13, title: "Телефон-донор", art: .phone, x: 0.67, y: 0.73, scale: 0.64, rotation: -15),
        .init(id: 14, title: "Плата-донор", art: .board, x: 0.82, y: 0.73, scale: 0.70, rotation: 10),
        .init(id: 15, title: "ОЗУ неизвестного бренда", art: .ram, x: 0.94, y: 0.73, scale: 0.62, rotation: -4),
        .init(id: 16, title: "Старая камера", art: .camera, x: 0.05, y: 0.51, scale: 0.66, rotation: 9),
        .init(id: 17, title: "Грязная катушка", art: .coil, x: 0.93, y: 0.43, scale: 0.64, rotation: -12)
    ]

    var body: some View {
        GeometryReader { geo in
            ZStack {
                garageSurface
                VStack(spacing: 0) {
                    header
                    Spacer(minLength: 4)
                    ZStack {
                        junkField(size: geo.size)
                        VStack {
                            tutorialCard
                            Spacer()
                            bottomDock
                        }
                        .padding(10)
                    }
                }
            }
            .clipShape(RoundedRectangle(cornerRadius: 18))
            .overlay(RoundedRectangle(cornerRadius: 18).stroke(ForgePalette.line))
        }
    }

    private var garageSurface: some View {
        ZStack {
            LinearGradient(colors: [Color(red:0.025,green:0.03,blue:0.028), Color(red:0.085,green:0.07,blue:0.045)], startPoint: .top, endPoint: .bottom)
            Canvas { ctx, size in
                var p = Path()
                stride(from: CGFloat(0), through: size.width, by: 34).forEach { x in p.move(to: .init(x:x,y:0)); p.addLine(to:.init(x:x,y:size.height)) }
                stride(from: CGFloat(0), through: size.height, by: 34).forEach { y in p.move(to: .init(x:0,y:y)); p.addLine(to:.init(x:size.width,y:y)) }
                ctx.stroke(p, with: .color(.white.opacity(0.025)), lineWidth: 0.6)
            }
        }
    }

    private var header: some View {
        HStack(spacing: 10) {
            VStack(alignment: .leading, spacing: 2) {
                Text("SCRAP FLOOR / INTERACTIVE").font(.system(size: 7, weight: .black, design: .monospaced)).tracking(1).foregroundStyle(ForgePalette.acid)
                Text("Разбор завала").font(.system(size: 17, weight: .black, design: .rounded))
            }
            Spacer()
            Label("\(pieces.count - dismantled.count - backpack.count) предметов", systemImage: "shippingbox.fill").font(.system(size: 8, weight: .bold, design: .monospaced)).foregroundStyle(ForgePalette.muted)
            inventoryMeter
        }
        .padding(.horizontal, 14).frame(height: 48)
        .background(Color.black.opacity(0.35))
    }

    private var inventoryMeter: some View {
        HStack(spacing: 6) {
            Image(systemName: "backpack.fill").foregroundStyle(backpack.count >= capacity ? ForgePalette.red : ForgePalette.cyan)
            Text("\(backpack.count)/\(capacity)").font(.system(size: 10, weight: .black, design: .monospaced))
        }.padding(.horizontal, 9).padding(.vertical, 6).background(ForgePalette.raised, in: Capsule())
    }

    @ViewBuilder private func junkField(size: CGSize) -> some View {
        GeometryReader { field in
            ZStack {
                RoundedRectangle(cornerRadius: 16).fill(Color.black.opacity(0.24)).padding(.horizontal, 8)
                ForEach(pieces) { piece in
                    if !backpack.contains(piece.id) && !dismantled.contains(piece.id) {
                        junkButton(piece, field: field.size)
                    }
                }
                if game.currentTutorial?.id == 3 {
                    benchPower.frame(width: min(300, field.size.width * 0.34), height: min(170, field.size.height * 0.40))
                }
            }
        }
    }

    private func junkButton(_ piece: JunkPiece, field: CGSize) -> some View {
        Button { withAnimation(.spring(response: 0.25)) { selected = piece.id } } label: {
            Image(uiImage: JunkArt.image(piece.art))
                .resizable().scaledToFit()
                .frame(width: 112 * piece.scale, height: 86 * piece.scale)
                .rotationEffect(.degrees(piece.rotation))
                .shadow(color: .black.opacity(0.85), radius: 8, y: 6)
                .overlay {
                    if selected == piece.id {
                        RoundedRectangle(cornerRadius: 12).stroke(ForgePalette.acid, lineWidth: 2).padding(-7).shadow(color: ForgePalette.acid.opacity(0.45), radius: 8)
                    }
                }
        }
        .buttonStyle(.plain)
        .position(x: max(55, min(field.width - 55, field.width * piece.x)), y: max(55, min(field.height - 115, field.height * piece.y)))
        .zIndex(selected == piece.id ? 5 : 1)
    }

    private var tutorialCard: some View {
        HStack(alignment: .top, spacing: 10) {
            ZStack { Circle().fill(ForgePalette.amber); Text("\((game.currentTutorial?.id ?? 0)+1)").font(.system(size: 10, weight: .black)).foregroundStyle(.black) }.frame(width: 27, height: 27)
            VStack(alignment: .leading, spacing: 3) {
                Text("ЧТО ДЕЛАТЬ СЕЙЧАС").font(.system(size: 7, weight: .black, design: .monospaced)).tracking(1).foregroundStyle(ForgePalette.amber)
                Text(currentInstruction.title).font(.system(size: 14, weight: .black, design: .rounded))
                Text(currentInstruction.body).font(.system(size: 8, weight: .medium)).foregroundStyle(ForgePalette.muted)
            }
            Spacer()
            if let step = game.currentTutorial {
                VStack(alignment: .trailing, spacing: 3) {
                    Text("\(game.tutorialProgress)/\(step.goal)").font(.system(size: 10, weight: .black, design: .monospaced))
                    ProgressView(value: Double(game.tutorialProgress), total: Double(step.goal)).tint(ForgePalette.acid).frame(width: 90)
                }
            }
        }
        .padding(11).background(Color.black.opacity(0.84), in: RoundedRectangle(cornerRadius: 13)).overlay(RoundedRectangle(cornerRadius: 13).stroke(ForgePalette.amber.opacity(0.35)))
        .frame(maxWidth: 520, alignment: .leading)
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    private var currentInstruction: (title: String, body: String) {
        switch game.currentTutorial?.id {
        case 0: return ("1. Нажми на любой предмет", "Выбранная вещь подсветится. Потом нажми «ВЗЯТЬ» внизу. Не надо угадывать жесты.")
        case 1: return ("2. Разбери ТРИ разные вещи", "Возьми предмет в рюкзак → выбери его в слотах → нажми «РАЗОБРАТЬ». Каждый предмет исчезает отдельно.")
        case 2: return ("3. Отсортируй извлечённые детали", "В лотке справа появились детали. Нажимай на них по одной — из каждой получится материал.")
        case 3: return ("4. Включи диагностический стенд", "Большой блок питания появился в центре. Нажми «ЗАПУСТИТЬ СТЕНД».")
        default: return ("Разбирай мастерскую руками", "Выбирай вещи на столе. Рюкзак ограничен шестью слотами, поэтому придётся разбирать и освобождать место.")
        }
    }

    private var bottomDock: some View {
        HStack(spacing: 8) {
            backpackDock
            if game.currentTutorial?.id == 2 { sortingDock }
            Spacer(minLength: 4)
            selectionPanel
        }
        .frame(height: 88)
        .padding(8)
        .background(Color.black.opacity(0.86), in: RoundedRectangle(cornerRadius: 14))
        .overlay(RoundedRectangle(cornerRadius: 14).stroke(ForgePalette.line))
    }

    private var backpackDock: some View {
        HStack(spacing: 5) {
            ForEach(0..<capacity, id: \.self) { slot in
                let ids = backpack.sorted()
                Button {
                    if slot < ids.count { selected = ids[slot] }
                } label: {
                    ZStack {
                        RoundedRectangle(cornerRadius: 9).fill(ForgePalette.raised.opacity(0.72)).frame(width: 54, height: 62)
                        if slot < ids.count, let piece = pieces.first(where: {$0.id == ids[slot]}) {
                            Image(uiImage: JunkArt.image(piece.art)).resizable().scaledToFit().padding(4)
                            if selected == piece.id { RoundedRectangle(cornerRadius:9).stroke(ForgePalette.acid,lineWidth:2) }
                        } else { Image(systemName: "plus").foregroundStyle(ForgePalette.muted.opacity(0.4)) }
                    }
                }.buttonStyle(.plain)
            }
        }
    }

    private var sortingDock: some View {
        VStack(alignment: .leading, spacing: 4) {
            Text("ЛОТОК ДЕТАЛЕЙ").font(.system(size: 6, weight: .black, design: .monospaced)).foregroundStyle(ForgePalette.cyan)
            HStack(spacing: 4) {
                ForEach(0..<min(6, max(0, game.unsortedScrap)), id: \.self) { i in
                    Button { game.sortScrap(); sortedCount += 1 } label: {
                        ZStack { RoundedRectangle(cornerRadius: 7).fill(ForgePalette.cyan.opacity(0.10)); Image(systemName: i % 2 == 0 ? "cpu" : "bolt.horizontal.fill").foregroundStyle(ForgePalette.cyan) }.frame(width: 39, height: 42)
                    }.buttonStyle(.plain)
                }
            }
        }
    }

    private var selectionPanel: some View {
        Group {
            if let id = selected, let piece = pieces.first(where: {$0.id == id}) {
                HStack(spacing: 8) {
                    Image(uiImage: JunkArt.image(piece.art)).resizable().scaledToFit().frame(width: 58, height: 58)
                    VStack(alignment: .leading, spacing: 4) {
                        Text(piece.title).font(.system(size: 9, weight: .black)).lineLimit(1)
                        if backpack.contains(id) {
                            actionButton("РАЗОБРАТЬ", icon: "wrench.and.screwdriver.fill", tint: ForgePalette.amber) { dismantle(id) }
                        } else if !dismantled.contains(id) {
                            actionButton(backpack.count >= capacity ? "РЮКЗАК ПОЛОН" : "ВЗЯТЬ", icon: "hand.grab.fill", tint: backpack.count >= capacity ? ForgePalette.red : ForgePalette.acid, disabled: backpack.count >= capacity) { take(id) }
                        }
                    }
                }
            } else {
                HStack(spacing: 8) { Image(systemName: "hand.point.up.left.fill").foregroundStyle(ForgePalette.acid); Text("Нажми на предмет\nв куче").font(.system(size: 9, weight: .black)) }
            }
        }
        .frame(width: 190, alignment: .leading)
    }

    private func take(_ id: Int) {
        guard backpack.count < capacity else { return }
        backpack.insert(id)
        if !game.inspected { game.inspectPile() }
        selected = id
    }

    private func dismantle(_ id: Int) {
        guard backpack.contains(id) else { return }
        backpack.remove(id); dismantled.insert(id); selected = nil
        game.salvage()
    }

    private var benchPower: some View {
        VStack(spacing: 10) {
            Image(systemName: "waveform.path.ecg.rectangle.fill").font(.system(size: 44)).foregroundStyle(ForgePalette.red)
            Text("ДИАГНОСТИЧЕСКИЙ СТЕНД").font(.system(size: 9, weight: .black, design: .monospaced))
            actionButton("ЗАПУСТИТЬ СТЕНД", icon: "power", tint: ForgePalette.acid) { game.calibrateBench() }
        }
        .padding(18).background(Color.black.opacity(0.92), in: RoundedRectangle(cornerRadius: 16)).overlay(RoundedRectangle(cornerRadius:16).stroke(ForgePalette.red.opacity(0.55),lineWidth:2))
    }

    private func actionButton(_ title: String, icon: String, tint: Color, disabled: Bool = false, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            HStack(spacing: 5) { Image(systemName: icon); Text(title).font(.system(size: 8, weight: .black)) }
                .foregroundStyle(disabled ? ForgePalette.muted : ForgePalette.ink)
                .padding(.horizontal, 10).padding(.vertical, 8)
                .background(tint.opacity(0.16), in: RoundedRectangle(cornerRadius: 8))
                .overlay(RoundedRectangle(cornerRadius:8).stroke(tint.opacity(0.42)))
        }.buttonStyle(.plain).disabled(disabled)
    }
}
