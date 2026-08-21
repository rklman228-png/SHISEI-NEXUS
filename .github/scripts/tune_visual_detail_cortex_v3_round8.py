from pathlib import Path

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

old = '''float world_coord(std::uint32_t p, float gaze) noexcept {\n    // Ganglion positions are samples of the foveated retinal mosaic. Efference\n    // copy remaps them into a denser world-centred sheet. Small gaze shifts land\n    // on different 96x96 cells, so multiple fixations can contribute genuine\n    // temporal super-resolution rather than upscaling one 48x48 snapshot.\n    const float receptor = (static_cast<float>(p) + 0.5F) * 4.0F;\n    const float u = receptor / 192.0F * 2.0F - 1.0F;\n    const float radius = std::abs(u);\n    const float warped = radius > 1.0e-6F\n        ? std::pow(std::min(radius, 1.0F), kFovealWarpPower)\n        : 0.0F;\n    const float signed_warp = u < 0.0F ? -warped : warped;\n    return std::clamp(gaze + kVisualFieldRadius * signed_warp, 0.0F, 1.0F) *\n           static_cast<float>(kWorldSide - 1U);\n}\n'''
new = '''struct WorldPoint { float x = 0.0F; float y = 0.0F; };\n\nWorldPoint world_point(std::uint32_t x, std::uint32_t y, float gaze_x, float gaze_y) noexcept {\n    // Use exactly the same 2-D radial foveal geometry as VisionSystem when it\n    // sampled the scene. The ganglion lattice already indexes that foveated\n    // receptor mosaic; applying a second independent X/Y warp here compressed\n    // nearby foveal details together and destroyed their world-space spacing.\n    const float u = (static_cast<float>(x) + 0.5F) /\n                    static_cast<float>(kDetailSide) * 2.0F - 1.0F;\n    const float v = (static_cast<float>(y) + 0.5F) /\n                    static_cast<float>(kDetailSide) * 2.0F - 1.0F;\n    const float radius = std::sqrt(u * u + v * v);\n    const float warped = radius > 1.0e-6F\n        ? std::pow(std::min(radius, kRootTwo) / kRootTwo, 2.45F) * kRootTwo\n        : 0.0F;\n    const float scale = radius > 1.0e-6F ? warped / radius : 0.0F;\n    const float nx = std::clamp(gaze_x + kVisualFieldRadius * u * scale, 0.0F, 1.0F);\n    const float ny = std::clamp(gaze_y + kVisualFieldRadius * v * scale, 0.0F, 1.0F);\n    return {nx * static_cast<float>(kWorldSide - 1U),\n            ny * static_cast<float>(kWorldSide - 1U)};\n}\n'''
if old not in s: raise SystemExit('old separable world-coordinate anchor missing')
s = s.replace(old, new, 1)

old = '''        const auto x = cell % kDetailSide;\n        const auto y = cell / kDetailSide;\n        const float wx = world_coord(x, vision_.gaze_x());\n        const float wy = world_coord(y, vision_.gaze_y());\n        splat(coverage, wx, wy, 1.0F);\n'''
new = '''        const auto x = cell % kDetailSide;\n        const auto y = cell / kDetailSide;\n        const auto wp = world_point(x, y, vision_.gaze_x(), vision_.gaze_y());\n        const float wx = wp.x;\n        const float wy = wp.y;\n        splat(coverage, wx, wy, 1.0F);\n'''
if old not in s: raise SystemExit('world-coordinate call anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)
