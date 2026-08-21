from pathlib import Path

p = Path('tests/active_vision.cpp')
s = p.read_text()
if 'structural_signature(' in s:
    raise SystemExit(0)

anchor = '''float dice(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {\n'''
helper = r'''std::vector<std::uint32_t> structural_signature(
    const shisei::RgbFrame& frame,
    const std::array<std::array<float,2>,5>& gazes,
    std::uint32_t tiles_side) {
    shisei::Brain b(cfg());
    b.initialize();
    b.grow_to(250'000U);

    constexpr std::uint32_t ganglion_side = 48U;
    constexpr std::uint32_t v1_plane = ganglion_side * ganglion_side;
    constexpr std::uint32_t v1_cells = v1_plane * 8U;
    constexpr std::uint32_t simple_cells = v1_plane * 4U;
    constexpr std::uint32_t complex_side = 24U;
    constexpr std::uint32_t complex_plane = complex_side * complex_side;
    const std::uint32_t complex0 = b.config().sensory_neurons + v1_cells + simple_cells;

    std::vector<std::uint8_t> occupied(
        static_cast<std::size_t>(4U) * tiles_side * tiles_side, 0U);
    constexpr float field_radius = 0.62F;
    constexpr float root_two = 1.41421356237F;

    for (const auto& g : gazes) {
        b.set_gaze(g[0], g[1]);
        b.present_visual_frame(frame, 52U, false);
        auto cells = b.early_vision_telemetry().complex_cells;
        std::sort(cells.begin(), cells.end());
        cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
        for (const auto neuron : cells) {
            if (neuron < complex0 || neuron >= complex0 + 4U * complex_plane) continue;
            const auto rel = neuron - complex0;
            const auto ori = rel / complex_plane;
            const auto cell = rel % complex_plane;
            const auto cx = cell % complex_side;
            const auto cy = cell / complex_side;
            const auto gx = std::min<std::uint32_t>(47U, cx * 2U + 1U);
            const auto gy = std::min<std::uint32_t>(47U, cy * 2U + 1U);
            const float u = (static_cast<float>(gx) + 0.5F) / 48.0F * 2.0F - 1.0F;
            const float v = (static_cast<float>(gy) + 0.5F) / 48.0F * 2.0F - 1.0F;
            const float radius = std::sqrt(u*u + v*v);
            const float warped = radius > 1.0e-6F
                ? std::pow(std::min(radius, root_two) / root_two, 2.45F) * root_two
                : 0.0F;
            const float scale = radius > 1.0e-6F ? warped / radius : 0.0F;
            const float wx = std::clamp(g[0] + field_radius * u * scale, 0.0F, 0.999999F);
            const float wy = std::clamp(g[1] + field_radius * v * scale, 0.0F, 0.999999F);
            const auto tx = std::min<std::uint32_t>(tiles_side - 1U,
                static_cast<std::uint32_t>(wx * static_cast<float>(tiles_side)));
            const auto ty = std::min<std::uint32_t>(tiles_side - 1U,
                static_cast<std::uint32_t>(wy * static_cast<float>(tiles_side)));
            occupied[(ori * tiles_side + ty) * tiles_side + tx] = 1U;
        }
    }

    std::vector<std::uint32_t> out;
    for (std::uint32_t i = 0; i < occupied.size(); ++i) {
        if (occupied[i]) out.push_back(i);
    }
    return out;
}

'''
if anchor not in s:
    raise SystemExit('round15 dice anchor missing')
s = s.replace(anchor, helper + anchor, 1)

anchor2 = '''    const float gray_near_twin_overlap = dice(a.cue, gray_near.cue);\n\n'''
insert = anchor2 + r'''    for (const auto tiles : {8U, 12U, 16U}) {
        const auto sa = structural_signature(base, order_a, tiles);
        const auto sr = structural_signature(base, order_b, tiles);
        const auto sn = structural_signature(twin, order_a, tiles);
        const auto sg = structural_signature(gray_twin, order_a, tiles);
        std::cout << "structural_signature tiles=" << tiles
                  << " cells=" << sa.size()
                  << " reorder=" << dice(sa, sr)
                  << " near=" << dice(sa, sn)
                  << " gray=" << dice(sa, sg) << '\n';
    }

'''
if anchor2 not in s:
    raise SystemExit('round15 diagnostic insertion anchor missing')
s = s.replace(anchor2, insert, 1)
p.write_text(s)
