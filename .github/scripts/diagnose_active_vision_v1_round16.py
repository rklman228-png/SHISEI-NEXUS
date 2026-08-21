from pathlib import Path

# Developer-only diagnostic: measure a gain-invariant world-space orientation
# descriptor before deciding whether to allocate permanent structural neurons.
# It uses only current low-level luminance pathway activity, never pixels/labels.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'frame_world_orientation_energy' not in s:
    anchor = '''    std::vector<float> scan_luma_tail_gradient;\n    bool visual_recall_hit = false;\n'''
    repl = '''    std::vector<float> scan_luma_tail_gradient;\n    // Developer-only current-fixation world-space orientation distribution:\n    // 8x8 retinotopic tiles x 4 unsigned gradient orientations.\n    std::vector<float> frame_world_orientation_energy;\n    bool visual_recall_hit = false;\n'''
    if anchor not in s: raise SystemExit('round16 telemetry header anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
if 'frame_world_orientation_energy.assign(8U * 8U * 4U' not in s:
    anchor = '''    const auto world0 = world_begin(growth_base_neurons_);\n'''
    block = r'''    // Developer-only gain-invariant structural diagnostic. Build unsigned
    // gradient orientation from the current world-remapped luminance pair, then
    // normalize each tile by its own total gradient energy. Multiplicative
    // retinal gain therefore cancels; only low-level spatial structure remains.
    early_vision_telemetry_.frame_world_orientation_energy.assign(8U * 8U * 4U, 0.0F);
    constexpr std::uint32_t structural_tiles = 8U;
    constexpr std::uint32_t structural_tile_side = kWorldSide / structural_tiles;
    const auto lum0 = static_cast<std::size_t>(0U) * kWorldPlane;
    const auto lum1 = static_cast<std::size_t>(1U) * kWorldPlane;
    auto luma_at = [&](std::uint32_t x, std::uint32_t y) {
        const auto q = y * kWorldSide + x;
        return std::abs(visual_world_current_[lum0 + q]) +
               std::abs(visual_world_current_[lum1 + q]);
    };
    for (std::uint32_t ty = 0; ty < structural_tiles; ++ty) {
        for (std::uint32_t tx = 0; tx < structural_tiles; ++tx) {
            std::array<double,4> energy{};
            const auto x0 = tx * structural_tile_side;
            const auto y0 = ty * structural_tile_side;
            const auto x1 = (tx + 1U) * structural_tile_side;
            const auto y1 = (ty + 1U) * structural_tile_side;
            for (std::uint32_t y = std::max<std::uint32_t>(1U, y0);
                 y < std::min<std::uint32_t>(kWorldSide - 1U, y1); ++y) {
                for (std::uint32_t x = std::max<std::uint32_t>(1U, x0);
                     x < std::min<std::uint32_t>(kWorldSide - 1U, x1); ++x) {
                    const auto q = y * kWorldSide + x;
                    if (coverage[q] < 0.025F || coverage[q-1U] < 0.025F ||
                        coverage[q+1U] < 0.025F || coverage[q-kWorldSide] < 0.025F ||
                        coverage[q+kWorldSide] < 0.025F) continue;
                    const float center = luma_at(x,y);
                    const float gx = luma_at(x+1U,y) - luma_at(x-1U,y);
                    const float gy = luma_at(x,y+1U) - luma_at(x,y-1U);
                    const float raw = std::sqrt(gx*gx + gy*gy);
                    const float strength = raw / (0.08F + center);
                    if (strength < 0.025F) continue;
                    float angle = std::atan2(gy, gx);
                    constexpr float pi = 3.14159265358979323846F;
                    if (angle < 0.0F) angle += pi;
                    if (angle >= pi) angle -= pi;
                    const auto ori = std::min<std::uint32_t>(3U,
                        static_cast<std::uint32_t>(angle * (4.0F / pi)));
                    energy[ori] += std::min(4.0F, strength);
                }
            }
            double total = 0.0;
            for (const auto e : energy) total += e;
            const auto tile = ty * structural_tiles + tx;
            for (std::uint32_t ori = 0; ori < 4U; ++ori) {
                early_vision_telemetry_.frame_world_orientation_energy[tile*4U+ori] =
                    total > 1.0e-7 ? static_cast<float>(energy[ori] / total) : 0.0F;
            }
        }
    }

'''
    if anchor not in s: raise SystemExit('round16 world structural anchor missing')
    s = s.replace(anchor, block + anchor, 1)
p.write_text(s)

t = Path('tests/active_vision.cpp')
s = t.read_text()
if 'orientation_scan_vector(' not in s:
    anchor = '''float dice(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {\n'''
    helper = r'''std::vector<float> orientation_scan_vector(
    const shisei::RgbFrame& frame,
    const std::array<std::array<float,2>,5>& gazes) {
    shisei::Brain b(cfg()); b.initialize(); b.grow_to(250'000U);
    std::vector<float> pooled(256U, 0.0F);
    for (const auto& g : gazes) {
        b.set_gaze(g[0], g[1]);
        b.present_visual_frame(frame, 52U, false);
        const auto& v = b.early_vision_telemetry().frame_world_orientation_energy;
        assert(v.size() == pooled.size());
        for (std::size_t i=0;i<v.size();++i) pooled[i] = std::max(pooled[i], v[i]);
    }
    // Normalize each world tile after commutative max-pooling across fixations.
    for (std::size_t tile=0; tile<64U; ++tile) {
        float sum=0.0F; for (std::size_t o=0;o<4U;++o) sum += pooled[tile*4U+o];
        if (sum > 1.0e-6F) for (std::size_t o=0;o<4U;++o) pooled[tile*4U+o] /= sum;
    }
    return pooled;
}

float vector_l1(const std::vector<float>& a,const std::vector<float>& b) {
    assert(a.size()==b.size()); double s=0.0; for(std::size_t i=0;i<a.size();++i)s+=std::abs(a[i]-b[i]);
    return static_cast<float>(s / static_cast<double>(a.size()));
}
float vector_cos(const std::vector<float>& a,const std::vector<float>& b) {
    assert(a.size()==b.size()); double ab=0,aa=0,bb=0; for(std::size_t i=0;i<a.size();++i){ab+=a[i]*b[i];aa+=a[i]*a[i];bb+=b[i]*b[i];}
    return aa>0&&bb>0?static_cast<float>(ab/std::sqrt(aa*bb)):0.0F;
}

'''
    if anchor not in s: raise SystemExit('round16 test helper anchor missing')
    s = s.replace(anchor, helper + anchor, 1)

anchor2 = '''    const float gray_near_twin_overlap = dice(a.cue, gray_near.cue);\n\n'''
if 'orientation_structure reorder_l1=' not in s:
    insert = anchor2 + r'''    const auto oa = orientation_scan_vector(base, order_a);
    const auto oor = orientation_scan_vector(base, order_b);
    const auto on = orientation_scan_vector(twin, order_a);
    const auto og = orientation_scan_vector(gray_twin, order_a);
    std::cout << "orientation_structure reorder_l1=" << vector_l1(oa,oor)
              << " near_l1=" << vector_l1(oa,on)
              << " gray_l1=" << vector_l1(oa,og)
              << " reorder_cos=" << vector_cos(oa,oor)
              << " near_cos=" << vector_cos(oa,on)
              << " gray_cos=" << vector_cos(oa,og) << '\n';

'''
    if anchor2 not in s: raise SystemExit('round16 test insertion anchor missing')
    s = s.replace(anchor2, insert, 1)
t.write_text(s)
