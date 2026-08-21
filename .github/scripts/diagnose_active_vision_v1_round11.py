from pathlib import Path

p = Path('tests/active_vision.cpp')
s = p.read_text()
marker = 'population_pair_gray_diff group='
if marker in s:
    raise SystemExit(0)

anchor = '''    const float same_order_invariant = dice(a.cue, reordered.cue);\n    const float near_twin_overlap = dice(a.cue, near.cue);\n    const float gray_near_twin_overlap = dice(a.cue, gray_near.cue);\n\n'''
insert = anchor + r'''    // Round 11 diagnostic for the generic opponent-pair population code.
    // This decoder exists only in the synthetic test harness.
    constexpr std::uint32_t code0 = 250'000U;
    constexpr std::uint32_t groups = 3U;
    constexpr std::uint32_t tiles = 16U;
    constexpr std::uint32_t metrics = 4U;
    constexpr std::uint32_t bins = 16U;
    constexpr std::uint32_t slots = groups * tiles * metrics;

    auto decode = [](const std::vector<std::uint32_t>& cue) {
        std::array<int, slots> out{};
        out.fill(-1);
        for (const auto neuron : cue) {
            assert(neuron >= code0 && neuron < code0 + slots * bins);
            auto rel = neuron - code0;
            const auto bin = static_cast<int>(rel % bins); rel /= bins;
            const auto metric = rel % metrics; rel /= metrics;
            const auto tile = rel % tiles; rel /= tiles;
            const auto group = rel;
            assert(group < groups && tile < tiles && metric < metrics);
            const auto slot = (group * tiles + tile) * metrics + metric;
            assert(out[slot] < 0);
            out[slot] = bin;
        }
        for (const auto bin : out) assert(bin >= 0);
        return out;
    };

    const auto da = decode(a.cue);
    const auto dr = decode(reordered.cue);
    const auto dn = decode(near.cue);
    const auto dg = decode(gray_near.cue);
    std::array<std::array<std::uint32_t, metrics>, groups> reorder_changed{};
    std::array<std::array<std::uint32_t, metrics>, groups> near_changed{};
    std::array<std::array<std::uint32_t, metrics>, groups> gray_changed{};
    std::array<std::array<std::uint32_t, metrics>, groups> reorder_distance{};
    std::array<std::array<std::uint32_t, metrics>, groups> near_distance{};
    std::array<std::array<std::uint32_t, metrics>, groups> gray_distance{};

    for (std::uint32_t group = 0; group < groups; ++group) {
        for (std::uint32_t tile = 0; tile < tiles; ++tile) {
            for (std::uint32_t metric = 0; metric < metrics; ++metric) {
                const auto slot = (group * tiles + tile) * metrics + metric;
                const auto av = da[slot], rv = dr[slot], nv = dn[slot], gv = dg[slot];
                if (rv != av) ++reorder_changed[group][metric];
                if (nv != av) ++near_changed[group][metric];
                if (gv != av) ++gray_changed[group][metric];
                reorder_distance[group][metric] += static_cast<std::uint32_t>(std::abs(rv - av));
                near_distance[group][metric] += static_cast<std::uint32_t>(std::abs(nv - av));
                gray_distance[group][metric] += static_cast<std::uint32_t>(std::abs(gv - av));
            }
        }
    }

    static constexpr std::array<const char*,3> group_names{
        "luminance", "red_green", "blue_yellow"
    };
    static constexpr std::array<const char*,4> metric_names{
        "texture", "polarity", "horizontal", "vertical"
    };
    for (std::uint32_t group = 0; group < groups; ++group) {
        std::uint32_t rt = 0U, nt = 0U, gt = 0U;
        for (std::uint32_t metric = 0; metric < metrics; ++metric) {
            rt += reorder_changed[group][metric];
            nt += near_changed[group][metric];
            gt += gray_changed[group][metric];
            std::cout << "population_pair_metric group=" << group_names[group]
                      << " metric=" << metric_names[metric]
                      << " reorder=" << reorder_changed[group][metric]
                      << " near=" << near_changed[group][metric]
                      << " gray=" << gray_changed[group][metric]
                      << " reorder_distance=" << reorder_distance[group][metric]
                      << " near_distance=" << near_distance[group][metric]
                      << " gray_distance=" << gray_distance[group][metric] << '\n';
        }
        std::cout << "population_pair_diff group=" << group_names[group]
                  << " reorder=" << rt << " near=" << nt << '\n';
        std::cout << "population_pair_gray_diff group=" << group_names[group]
                  << " reorder=" << rt << " gray=" << gt << '\n';
    }

'''
if anchor not in s:
    raise SystemExit('round11 pair diagnostic anchor missing')
s = s.replace(anchor, insert, 1)
p.write_text(s)
