from pathlib import Path

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

anchor = '''void splat(std::vector<float>& plane, float fx, float fy, float value) {\n'''
start = s.index(anchor)
end = s.index('\n}\n\n} // namespace', start) + 3
old = s[start:end]
new = r'''void splat(std::vector<float>& plane, float fx, float fy, float value) {
    fx = std::clamp(fx, 0.0F, static_cast<float>(kWorldSide - 1U));
    fy = std::clamp(fy, 0.0F, static_cast<float>(kWorldSide - 1U));
    const auto x0 = static_cast<std::uint32_t>(fx);
    const auto y0 = static_cast<std::uint32_t>(fy);
    const auto x1 = std::min<std::uint32_t>(kWorldSide - 1U, x0 + 1U);
    const auto y1 = std::min<std::uint32_t>(kWorldSide - 1U, y0 + 1U);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);
    plane[static_cast<std::size_t>(y0) * kWorldSide + x0] += value * (1.0F - tx) * (1.0F - ty);
    plane[static_cast<std::size_t>(y0) * kWorldSide + x1] += value * tx * (1.0F - ty);
    plane[static_cast<std::size_t>(y1) * kWorldSide + x0] += value * (1.0F - tx) * ty;
    plane[static_cast<std::size_t>(y1) * kWorldSide + x1] += value * tx * ty;
}

void splat_feature(std::vector<float>& world,
                   std::size_t offset,
                   float fx,
                   float fy,
                   float value) {
    fx = std::clamp(fx, 0.0F, static_cast<float>(kWorldSide - 1U));
    fy = std::clamp(fy, 0.0F, static_cast<float>(kWorldSide - 1U));
    const auto x0 = static_cast<std::uint32_t>(fx);
    const auto y0 = static_cast<std::uint32_t>(fy);
    const auto x1 = std::min<std::uint32_t>(kWorldSide - 1U, x0 + 1U);
    const auto y1 = std::min<std::uint32_t>(kWorldSide - 1U, y0 + 1U);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);
    world[offset + static_cast<std::size_t>(y0) * kWorldSide + x0] += value * (1.0F - tx) * (1.0F - ty);
    world[offset + static_cast<std::size_t>(y0) * kWorldSide + x1] += value * tx * (1.0F - ty);
    world[offset + static_cast<std::size_t>(y1) * kWorldSide + x0] += value * (1.0F - tx) * ty;
    world[offset + static_cast<std::size_t>(y1) * kWorldSide + x1] += value * tx * ty;
}'''
s = s[:start] + new + s[end:]

old = '''            std::vector<float> tmp(kWorldPlane, 0.0F);\n            splat(tmp, wx, wy, activity);\n            const auto dst = static_cast<std::size_t>(ch) * kWorldPlane;\n            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n                visual_world_current_[dst + q] += tmp[q];\n            }\n'''
new = '''            const auto dst = static_cast<std::size_t>(ch) * kWorldPlane;\n            splat_feature(visual_world_current_, dst, wx, wy, activity);\n'''
if old not in s: raise SystemExit('world splat hot loop anchor missing')
s = s.replace(old, new, 1)

# Remove an unused constant before -Wall diagnostics become noisy.
s = s.replace('constexpr float kRootTwo = 1.41421356237F;\n', '')
p.write_text(s)
