from pathlib import Path

p = Path('tests/active_vision.cpp')
s = p.read_text()
marker = 'fine_grid_diff group='
if marker in s:
    raise SystemExit(0)

anchor = '''    const float same_order_invariant = dice(a.cue, reordered.cue);\n    const float near_twin_overlap = dice(a.cue, near.cue);\n    const float gray_near_twin_overlap = dice(a.cue, gray_near.cue);\n\n'''
insert = anchor + r'''    // Round 12 decoder: 3 groups x 64 retinotopic tiles x 16 bins.
    // Test-only diagnostics; no semantic information enters the brain.
    constexpr std::uint32_t code0 = 250'000U;
    constexpr std::uint32_t groups = 3U;
    constexpr std::uint32_t tiles = 64U;
    constexpr std::uint32_t bins = 16U;
    constexpr std::uint32_t slots = groups * tiles;

    auto decode = [](const std::vector<std::uint32_t>& cue) {
        std::array<int, slots> out{};
        out.fill(-1);
        for (const auto neuron : cue) {
            assert(neuron >= code0 && neuron < code0 + slots * bins);
            auto rel = neuron - code0;
            const auto bin = static_cast<int>(rel % bins);
            rel /= bins;
            assert(rel < slots);
            assert(out[rel] < 0);
            out[rel] = bin;
        }
        for (const auto bin : out) assert(bin >= 0);
        return out;
    };

    const auto da = decode(a.cue);
    const auto dr = decode(reordered.cue);
    const auto dn = decode(near.cue);
    const auto dg = decode(gray_near.cue);
    static constexpr std::array<const char*,3> group_names{
        "luminance", "red_green", "blue_yellow"
    };
    for (std::uint32_t group = 0; group < groups; ++group) {
        std::uint32_t rc = 0U, nc = 0U, gc = 0U;
        std::uint32_t rd = 0U, nd = 0U, gd = 0U;
        for (std::uint32_t tile = 0; tile < tiles; ++tile) {
            const auto slot = group * tiles + tile;
            const auto av = da[slot], rv = dr[slot], nv = dn[slot], gv = dg[slot];
            if (rv != av) ++rc;
            if (nv != av) ++nc;
            if (gv != av) ++gc;
            rd += static_cast<std::uint32_t>(std::abs(rv - av));
            nd += static_cast<std::uint32_t>(std::abs(nv - av));
            gd += static_cast<std::uint32_t>(std::abs(gv - av));
        }
        std::cout << "fine_grid_diff group=" << group_names[group]
                  << " reorder=" << rc
                  << " near=" << nc
                  << " gray=" << gc
                  << " reorder_distance=" << rd
                  << " near_distance=" << nd
                  << " gray_distance=" << gd << '\n';
    }

'''
if anchor not in s:
    raise SystemExit('round12 diagnostic anchor missing')
s = s.replace(anchor, insert, 1)
p.write_text(s)
