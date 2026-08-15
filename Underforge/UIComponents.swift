import SwiftUI

struct ForgePalette {
    static let bg = Color(red: 0.035, green: 0.041, blue: 0.05)
    static let panel = Color(red: 0.07, green: 0.082, blue: 0.095)
    static let raised = Color(red: 0.095, green: 0.11, blue: 0.125)
    static let line = Color.white.opacity(0.09)
    static let ink = Color(red: 0.9, green: 0.93, blue: 0.94)
    static let muted = Color(red: 0.48, green: 0.53, blue: 0.56)
    static let acid = Color(red: 0.66, green: 0.92, blue: 0.45)
    static let amber = Color(red: 0.95, green: 0.67, blue: 0.28)
    static let red = Color(red: 0.95, green: 0.31, blue: 0.28)
    static let cyan = Color(red: 0.34, green: 0.8, blue: 0.88)
}

struct ForgeBackground: View {
    var body: some View {
        ZStack {
            LinearGradient(colors: [ForgePalette.bg, Color.black], startPoint: .topLeading, endPoint: .bottomTrailing)
            Canvas { context, size in
                let step: CGFloat = 34
                var path = Path()
                for x in stride(from: 0, through: size.width, by: step) {
                    path.move(to: CGPoint(x: x, y: 0)); path.addLine(to: CGPoint(x: x, y: size.height))
                }
                for y in stride(from: 0, through: size.height, by: step) {
                    path.move(to: CGPoint(x: 0, y: y)); path.addLine(to: CGPoint(x: size.width, y: y))
                }
                context.stroke(path, with: .color(.white.opacity(0.025)), lineWidth: 0.6)
            }
            RadialGradient(colors: [ForgePalette.acid.opacity(0.05), .clear], center: .topTrailing, startRadius: 20, endRadius: 420)
        }
        .ignoresSafeArea()
    }
}

struct Panel<Content: View>: View {
    let content: Content
    init(@ViewBuilder content: () -> Content) { self.content = content() }
    var body: some View {
        content
            .padding(14)
            .background(ForgePalette.panel.opacity(0.94), in: RoundedRectangle(cornerRadius: 18, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 18, style: .continuous).stroke(ForgePalette.line, lineWidth: 1))
    }
}

struct ForgeButton: View {
    let title: String
    var subtitle: String? = nil
    var icon: String = "arrow.right"
    var accent: Color = ForgePalette.acid
    var disabled = false
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 11) {
                Image(systemName: icon)
                    .font(.system(size: 14, weight: .black))
                    .frame(width: 27, height: 27)
                    .background(accent.opacity(0.16), in: RoundedRectangle(cornerRadius: 8))
                VStack(alignment: .leading, spacing: 2) {
                    Text(title.uppercased()).font(.system(size: 12, weight: .black, design: .rounded)).tracking(0.7)
                    if let subtitle { Text(subtitle).font(.system(size: 9, weight: .semibold)).foregroundStyle(ForgePalette.muted).lineLimit(1) }
                }
                Spacer()
                Image(systemName: "chevron.right").font(.system(size: 10, weight: .bold)).foregroundStyle(accent)
            }
            .foregroundStyle(disabled ? ForgePalette.muted : ForgePalette.ink)
            .padding(.horizontal, 12).padding(.vertical, 10)
            .background(ForgePalette.raised.opacity(disabled ? 0.35 : 0.9), in: RoundedRectangle(cornerRadius: 13))
            .overlay(RoundedRectangle(cornerRadius: 13).stroke(disabled ? ForgePalette.line : accent.opacity(0.22), lineWidth: 1))
        }
        .buttonStyle(.plain)
        .disabled(disabled)
    }
}

struct StatPill: View {
    let icon: String
    let value: String
    let label: String
    var tint: Color = ForgePalette.ink
    var body: some View {
        HStack(spacing: 8) {
            Image(systemName: icon).foregroundStyle(tint)
            VStack(alignment: .leading, spacing: 0) {
                Text(value).font(.system(size: 13, weight: .black, design: .monospaced))
                Text(label.uppercased()).font(.system(size: 7, weight: .bold)).tracking(0.8).foregroundStyle(ForgePalette.muted)
            }
        }
        .padding(.horizontal, 10).padding(.vertical, 7)
        .background(ForgePalette.raised.opacity(0.72), in: RoundedRectangle(cornerRadius: 10))
    }
}

struct MaterialChip: View {
    let material: MaterialType
    let count: Int
    var needed: Int? = nil
    var body: some View {
        HStack(spacing: 5) {
            Image(systemName: material.symbol).font(.system(size: 10, weight: .bold))
            Text("\(count)").font(.system(size: 11, weight: .black, design: .monospaced))
            if let needed { Text("/\(needed)").font(.system(size: 9, weight: .bold)).foregroundStyle(count >= needed ? ForgePalette.acid : ForgePalette.red) }
        }
        .padding(.horizontal, 8).padding(.vertical, 6)
        .background(ForgePalette.raised, in: Capsule())
        .overlay(Capsule().stroke(ForgePalette.line, lineWidth: 1))
    }
}

struct DeviceArt: View {
    let kind: DeviceKind
    var compact = false

    var body: some View {
        GeometryReader { geo in
            let w = geo.size.width, h = geo.size.height
            ZStack {
                Ellipse().fill(Color.black.opacity(0.48)).frame(width: w * 0.72, height: h * 0.12).blur(radius: 8).offset(y: h * 0.34)
                bodyShape(w: w, h: h)
                screws(w: w, h: h)
                details(w: w, h: h)
            }
            .drawingGroup()
        }
        .aspectRatio(1.55, contentMode: .fit)
    }

    @ViewBuilder private func bodyShape(w: CGFloat, h: CGFloat) -> some View {
        let metal = LinearGradient(colors: [Color.white.opacity(0.19), Color(red: 0.12, green: 0.14, blue: 0.15), Color.black.opacity(0.82)], startPoint: .topLeading, endPoint: .bottomTrailing)
        switch kind {
        case .relay7:
            RoundedRectangle(cornerRadius: h * 0.14).fill(metal).frame(width: w * 0.68, height: h * 0.62)
                .overlay(RoundedRectangle(cornerRadius: h * 0.14).stroke(Color.white.opacity(0.18), lineWidth: 1.2))
        case .courier:
            RoundedRectangle(cornerRadius: h * 0.24).fill(metal).frame(width: w * 0.62, height: h * 0.64)
                .overlay(Capsule().fill(Color.black.opacity(0.55)).frame(width: w * 0.14, height: h * 0.5).offset(x: -w * 0.25))
        case .ghostDial:
            RoundedRectangle(cornerRadius: h * 0.1).fill(metal).frame(width: w * 0.7, height: h * 0.58)
                .overlay(RoundedRectangle(cornerRadius: h * 0.1).stroke(Color.white.opacity(0.16)))
        case .nightglass:
            RoundedRectangle(cornerRadius: h * 0.2).fill(metal).frame(width: w * 0.66, height: h * 0.58)
                .overlay(RoundedRectangle(cornerRadius: h * 0.18).fill(Color(red: 0.03, green: 0.08, blue: 0.09)).frame(width: w * 0.5, height: h * 0.35))
        case .patchbox:
            RoundedRectangle(cornerRadius: h * 0.08).fill(metal).frame(width: w * 0.72, height: h * 0.6)
                .overlay(RoundedRectangle(cornerRadius: h * 0.06).stroke(style: StrokeStyle(lineWidth: 2, dash: [5, 4])).foregroundStyle(Color.white.opacity(0.12)).padding(w * 0.1))
        case .coldcell:
            Capsule().fill(metal).frame(width: w * 0.68, height: h * 0.48)
                .overlay(Capsule().stroke(Color.white.opacity(0.16), lineWidth: 1))
        }
    }

    @ViewBuilder private func details(w: CGFloat, h: CGFloat) -> some View {
        switch kind {
        case .relay7:
            HStack(spacing: w * 0.025) {
                ForEach(0..<5) { i in RoundedRectangle(cornerRadius: 2).fill(i == 3 ? ForgePalette.acid : Color.white.opacity(0.2)).frame(width: w * 0.045, height: h * 0.2) }
            }
            RoundedRectangle(cornerRadius: 4).fill(Color.black.opacity(0.55)).frame(width: w * 0.22, height: h * 0.09).overlay(Text("R7  12.8").font(.system(size: max(6, w * 0.025), weight: .black, design: .monospaced)).foregroundStyle(ForgePalette.acid)).offset(y: -h * 0.2)
        case .courier:
            Circle().stroke(ForgePalette.amber.opacity(0.9), lineWidth: max(2, w * 0.012)).frame(width: h * 0.26, height: h * 0.26)
            Circle().fill(ForgePalette.amber).frame(width: h * 0.06, height: h * 0.06).shadow(color: ForgePalette.amber, radius: 8)
            Text("02").font(.system(size: max(8, w * 0.06), weight: .black, design: .rounded)).offset(x: w * 0.17, y: h * 0.14)
        case .ghostDial:
            Circle().fill(Color.black.opacity(0.72)).frame(width: h * 0.32, height: h * 0.32).overlay(Circle().stroke(Color.white.opacity(0.18), lineWidth: 2))
            Rectangle().fill(ForgePalette.acid).frame(width: 2, height: h * 0.13).offset(y: -h * 0.055).rotationEffect(.degrees(42)).shadow(color: ForgePalette.acid, radius: 5)
            HStack(spacing: 6) { ForEach(0..<3) { _ in Circle().fill(Color.white.opacity(0.16)).frame(width: h * 0.04) } }.offset(x: w * 0.22, y: h * 0.1)
        case .nightglass:
            HStack(spacing: w * 0.025) {
                ForEach(0..<3) { i in Circle().fill(LinearGradient(colors: [ForgePalette.cyan.opacity(0.9), .black], startPoint: .topLeading, endPoint: .bottomTrailing)).frame(width: h * 0.15, height: h * 0.15).overlay(Circle().stroke(Color.white.opacity(0.18))).shadow(color: ForgePalette.cyan.opacity(i == 1 ? 0.5 : 0.18), radius: 8) }
            }
        case .patchbox:
            VStack(spacing: h * 0.05) {
                HStack(spacing: w * 0.05) { ForEach(0..<4) { i in Circle().fill(i == 0 ? ForgePalette.red : Color.black.opacity(0.7)).frame(width: h * 0.08, height: h * 0.08).overlay(Circle().stroke(Color.white.opacity(0.16))) } }
                HStack(spacing: w * 0.03) { ForEach(0..<5) { _ in Capsule().fill(Color.white.opacity(0.12)).frame(width: w * 0.06, height: h * 0.04) } }
            }
        case .coldcell:
            HStack(spacing: w * 0.018) { ForEach(0..<8) { i in RoundedRectangle(cornerRadius: 2).fill(i < 6 ? ForgePalette.cyan.opacity(0.8) : Color.white.opacity(0.08)).frame(width: w * 0.035, height: h * 0.16) } }
            Text("COLD // 88%").font(.system(size: max(6, w * 0.025), weight: .black, design: .monospaced)).foregroundStyle(ForgePalette.cyan).offset(y: h * 0.16)
        }
    }

    private func screws(w: CGFloat, h: CGFloat) -> some View {
        ZStack {
            ForEach(0..<4) { index in
                Circle().fill(Color.black.opacity(0.72)).frame(width: max(4, h * 0.035), height: max(4, h * 0.035))
                    .overlay(Rectangle().fill(Color.white.opacity(0.22)).frame(width: max(2, h * 0.02), height: 1))
                    .offset(x: (index % 2 == 0 ? -1 : 1) * w * 0.26, y: (index < 2 ? -1 : 1) * h * 0.22)
            }
        }
    }
}

struct SectionTitle: View {
    let kicker: String
    let title: String
    let detail: String
    var body: some View {
        VStack(alignment: .leading, spacing: 5) {
            Text(kicker.uppercased()).font(.system(size: 9, weight: .black)).tracking(1.4).foregroundStyle(ForgePalette.acid)
            Text(title).font(.system(size: 25, weight: .black, design: .rounded))
            Text(detail).font(.system(size: 11, weight: .medium)).foregroundStyle(ForgePalette.muted)
        }
    }
}
