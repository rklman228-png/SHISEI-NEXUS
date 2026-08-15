import SwiftUI

/// Standalone game-art button matching the approved black/gold industrial asset direction.
/// Kept as its own reusable asset/view so menu elements are not baked into one sheet.
struct GeneratedPlayButton: View {
    let accent: Color
    let title: String
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 14) {
                ZStack {
                    Capsule().fill(.black.opacity(0.55)).frame(width: 34, height: 62)
                    Capsule().fill(accent).frame(width: 12, height: 50)
                    Image(systemName: "crown.fill").font(.system(size: 8, weight: .black)).foregroundStyle(.black)
                }
                Text(title)
                    .font(.system(size: 27, weight: .black, design: .rounded))
                    .italic()
                    .tracking(2)
                    .foregroundStyle(accent)
                Spacer()
                ZStack {
                    UnevenRoundedRectangle(topLeadingRadius: 5, bottomLeadingRadius: 18, bottomTrailingRadius: 10, topTrailingRadius: 18)
                        .fill(.black.opacity(0.42))
                        .overlay(UnevenRoundedRectangle(topLeadingRadius: 5, bottomLeadingRadius: 18, bottomTrailingRadius: 10, topTrailingRadius: 18).stroke(.white.opacity(0.12), lineWidth: 1))
                    Image(systemName: "chevron.right").font(.title.bold()).foregroundStyle(accent)
                }.frame(width: 72, height: 56)
            }
            .padding(.horizontal, 18).padding(.vertical, 8)
            .background(
                RoundedRectangle(cornerRadius: 14)
                    .fill(LinearGradient(colors: [Color(white: 0.11), Color(white: 0.035)], startPoint: .top, endPoint: .bottom))
                    .overlay(RoundedRectangle(cornerRadius: 14).stroke(accent.opacity(0.72), lineWidth: 1.5))
                    .shadow(color: .black.opacity(0.7), radius: 10, y: 6)
            )
            .overlay(alignment: .top) { Rectangle().fill(accent.opacity(0.7)).frame(height: 2).padding(.horizontal, 48) }
        }
        .buttonStyle(.plain)
        .accessibilityLabel(title)
    }
}
