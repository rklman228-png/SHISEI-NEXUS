from pathlib import Path

p = Path('tests/active_vision.cpp')
s = p.read_text()
marker = 'population_metric_diff texture_reorder='
if marker in s:
    raise SystemExit(0)

anchor = '''    const float same_order_invariant = dice(a.cue, reordered.cue);\n    const float near_twin_overlap = dice(a.cue, near.cue);\n\n'''
insert = anchor + r'''    // Round 8 diagnostic: decode the append-only population code back into
    // generic (channel, retinotopic tile, low-level metric, activity bin) slots.
    // This exists only in the test harness and never enters Shisei's brain.
    constexpr std::uint32_t code0 = 250'000U;
    constexpr std::uint32_t channels = 6U;
    constexpr std::uint32_t tiles = 16U;
    constexpr std::uint32_t metrics = 2U;
    constexpr std::uint32_t bins = 16U;
    constexpr std::uint32_t slots = channels * tiles * metrics;

    auto decode = [](const std::vector<std::uint32_t>& cue) {
        std::array<int, slots> out{};
        out.fill(-1);
        for (const auto neuron : cue) {
            assert(neuron >= code0 && neuron < code0 + slots * bins);
            auto rel = neuron - code0;
            const auto bin = static_cast<int>(rel % bins); rel /= bins;
            const auto metric = rel % metrics; rel /= metrics;
            const auto tile = rel % tiles; rel /= tiles;
            const auto ch = rel;
            assert(ch < channels && tile < tiles && metric < metrics);
            const auto slot = (ch * tiles + tile) * metrics + metric;
            assert(out[slot] < 0);
            out[slot] = bin;
        }
        for (const auto bin : out) assert(bin >= 0);
        return out;
    };

    const auto da = decode(a.cue);
    const auto dr = decode(reordered.cue);
    const auto dn = decode(near.cue);
    std::array<std::uint32_t, metrics> reorder_changed{}, near_changed{};
    std::array<std::uint32_t, metrics> reorder_distance{}, near_distance{};
    std::array<std::array<std::uint32_t, metrics>, channels> channel_reorder{};
    std::array<std::array<std::uint32_t, metrics>, channels> channel_near{};
    std::array<std::array<std::uint32_t, metrics>, tiles> tile_reorder{};
    std::array<std::array<std::uint32_t, metrics>, tiles> tile_near{};

    for (std::uint32_t ch = 0; ch < channels; ++ch) {
        for (std::uint32_t tile = 0; tile < tiles; ++tile) {
            for (std::uint32_t metric = 0; metric < metrics; ++metric) {
                const auto slot = (ch * tiles + tile) * metrics + metric;
                const auto av = da[slot], rv = dr[slot], nv = dn[slot];
                if (rv != av) {
                    ++reorder_changed[metric];
                    ++channel_reorder[ch][metric];
                    ++tile_reorder[tile][metric];
                }
                if (nv != av) {
                    ++near_changed[metric];
                    ++channel_near[ch][metric];
                    ++tile_near[tile][metric];
                }
                if (metric == 0U) {
                    reorder_distance[metric] += static_cast<std::uint32_t>(std::abs(rv - av));
                    near_distance[metric] += static_cast<std::uint32_t>(std::abs(nv - av));
                } else {
                    const auto ax = av & 3, ay = av >> 2;
                    const auto rx = rv & 3, ry = rv >> 2;
                    const auto nx = nv & 3, ny = nv >> 2;
                    reorder_distance[metric] += static_cast<std::uint32_t>(
                        std::abs(rx - ax) + std::abs(ry - ay));
                    near_distance[metric] += static_cast<std::uint32_t>(
                        std::abs(nx - ax) + std::abs(ny - ay));
                }
            }
        }
    }

    std::cout << "population_metric_diff texture_reorder=" << reorder_changed[0]
              << " texture_near=" << near_changed[0]
              << " texture_reorder_distance=" << reorder_distance[0]
              << " texture_near_distance=" << near_distance[0]
              << " balance_reorder=" << reorder_changed[1]
              << " balance_near=" << near_changed[1]
              << " balance_reorder_distance=" << reorder_distance[1]
              << " balance_near_distance=" << near_distance[1] << '\n';
    for (std::uint32_t ch = 0; ch < channels; ++ch) {
        std::cout << "population_channel ch=" << ch
                  << " texture_reorder=" << channel_reorder[ch][0]
                  << " texture_near=" << channel_near[ch][0]
                  << " balance_reorder=" << channel_reorder[ch][1]
                  << " balance_near=" << channel_near[ch][1] << '\n';
    }
    for (std::uint32_t tile = 0; tile < tiles; ++tile) {
        const auto reorder_total = tile_reorder[tile][0] + tile_reorder[tile][1];
        const auto near_total = tile_near[tile][0] + tile_near[tile][1];
        if (reorder_total == 0U && near_total == 0U) continue;
        std::cout << "population_tile tile=" << tile
                  << " texture_reorder=" << tile_reorder[tile][0]
                  << " texture_near=" << tile_near[tile][0]
                  << " balance_reorder=" << tile_reorder[tile][1]
                  << " balance_near=" << tile_near[tile][1] << '\n';
    }

'''
if anchor not in s:
    raise SystemExit('round8 diagnostic anchor missing')
s = s.replace(anchor, insert, 1)
p.write_text(s)
