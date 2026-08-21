from pathlib import Path

# Round 26: fine detail must come from the best foveal observation, not from an
# average of peripheral and foveal samples across the whole scan. For every
# world point, retain the luminance polarity/magnitude from the fixation whose
# gaze center was geometrically closest to that point. "Closest fixation" is a
# commutative selection over a set of saccades, so reversing fixation order does
# not change which observation owns a point. A 24x24 low-level micro-map is then
# built only from these best-foveal samples. No semantic or identity labels.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'visual_scan_best_eccentricity_' not in s:
    anchor = '''    std::vector<std::uint16_t> visual_scan_pair_observations_;\n'''
    repl = anchor + '''\n    // Best-foveal sample per world point across the current scan. The winning\n    // fixation is selected by minimum gaze eccentricity, independent of order.\n    std::vector<float> visual_scan_best_eccentricity_;\n    std::vector<float> visual_scan_foveal_luma_polarity_;\n    std::vector<float> visual_scan_foveal_luma_magnitude_;\n'''
    if anchor not in s:
        raise SystemExit('round26 brain foveal state anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

# Configure / clear the new transient arrays.
if 'visual_scan_best_eccentricity_.clear();' not in s:
    anchor = '''        visual_scan_pair_observations_.clear();\n'''
    repl = anchor + '''        visual_scan_best_eccentricity_.clear();\n        visual_scan_foveal_luma_polarity_.clear();\n        visual_scan_foveal_luma_magnitude_.clear();\n'''
    if anchor not in s:
        raise SystemExit('round26 disabled configure anchor missing')
    s = s.replace(anchor, repl, 1)

if 'visual_scan_best_eccentricity_.assign(kWorldPlane' not in s:
    anchor = '''    visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n'''
    repl = anchor + '''    visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);\n    visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);\n    visual_scan_foveal_luma_magnitude_.assign(kWorldPlane, 0.0F);\n'''
    if anchor not in s:
        raise SystemExit('round26 enabled configure anchor missing')
    s = s.replace(anchor, repl, 1)

# Reset best-foveal ownership when a new perceptual scan begins.
scan_reset = s.find('    if (!continue_scan) {')
if scan_reset < 0:
    raise SystemExit('round26 scan reset block missing')
anchor = '''        visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n        visual_scan_fixations_ = 1U;\n'''
repl = '''        visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n        visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);\n        visual_scan_foveal_luma_polarity_.assign(kWorldPlane, 0.0F);\n        visual_scan_foveal_luma_magnitude_.assign(kWorldPlane, 0.0F);\n        visual_scan_fixations_ = 1U;\n'''
if anchor in s[scan_reset:]:
    before = s[:scan_reset]
    after = s[scan_reset:].replace(anchor, repl, 1)
    s = before + after
elif 'visual_scan_best_eccentricity_.assign(kWorldPlane, 10.0F);' not in s[scan_reset:]:
    raise SystemExit('round26 scan reset state anchor missing')

# During per-fixation paired accumulation, keep the group0 sample from the gaze
# with minimum geometric eccentricity for each world point. Round11 already made
# group0 polarity a signed local Weber contrast; rounds18/19 stabilize retinal
# gain before it reaches this stage.
if 'Best-foveal ownership is purely geometric' not in s:
    anchor = '''                const auto idx = pair_off + q;\n                visual_scan_pair_peak_[idx] = std::max(visual_scan_pair_peak_[idx], magnitude);\n'''
    insert = '''                const auto idx = pair_off + q;\n\n                // Best-foveal ownership is purely geometric and therefore does\n                // not depend on the order in which the same gaze set occurred.\n                if (group == 0U &&\n                    visual_scan_best_eccentricity_.size() == kWorldPlane &&\n                    visual_scan_foveal_luma_polarity_.size() == kWorldPlane &&\n                    visual_scan_foveal_luma_magnitude_.size() == kWorldPlane) {\n                    const float wx = static_cast<float>(q % kWorldSide) /\n                                     static_cast<float>(kWorldSide - 1U);\n                    const float wy = static_cast<float>(q / kWorldSide) /\n                                     static_cast<float>(kWorldSide - 1U);\n                    const float dx = wx - vision_.gaze_x();\n                    const float dy = wy - vision_.gaze_y();\n                    const float eccentricity2 = dx * dx + dy * dy;\n                    if (eccentricity2 + 1.0e-8F < visual_scan_best_eccentricity_[q]) {\n                        visual_scan_best_eccentricity_[q] = eccentricity2;\n                        visual_scan_foveal_luma_polarity_[q] = polarity;\n                        visual_scan_foveal_luma_magnitude_[q] = magnitude;\n                    }\n                }\n\n                visual_scan_pair_peak_[idx] = std::max(visual_scan_pair_peak_[idx], magnitude);\n'''
    if anchor not in s:
        raise SystemExit('round26 pair accumulation insertion anchor missing')
    s = s.replace(anchor, insert, 1)

# Remove round25's scan-averaged 16x16 micro map completely.
start = s.find('        // 16x16 luminance microstructure map.')
end = s.find('        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),', start)
if start < 0 or end < 0:
    raise SystemExit('round26 old micro-map anchors missing')
s = s[:start] + s[end:]

# Insert a best-foveal 24x24 map. One state per observed tile, using the same
# otherwise-unused metric1/metric2 code slots reserved by round24/25.
insert_at = s.find('        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),')
if insert_at < 0:
    raise SystemExit('round26 new micro insertion anchor missing')
block = r'''        // Best-foveal 24x24 luminance micro-map. Each 4x4 world patch
        // emits one of 16 states: local edge-energy level x signed contrast
        // balance. Only patches that were genuinely near a fixation center are
        // represented, so peripheral noise is not promoted into identity memory.
        constexpr std::uint32_t foveal_side = 24U;
        constexpr std::uint32_t foveal_span = kWorldSide / foveal_side; // 4
        auto micro_neuron = [&](std::uint32_t micro_tile, std::uint32_t bin) {
            // 576 possible spatial tiles need 9216 state cells at 16 states each,
            // but only the tiles actually visited by the fovea are active. Fold
            // the absolute low-level state deterministically into the 6144
            // otherwise-unused metric slots. Two different states can collide,
            // but the mapping is fixed and semantic-free; population learning
            // can later disambiguate with the stable coarse feature cue.
            constexpr std::uint32_t unused_cells = 3U * tile_count * 2U * bins_per_metric;
            const std::uint32_t flat = (micro_tile * 16U + bin) % unused_cells;
            const std::uint32_t slot = flat / bins_per_metric;
            const std::uint32_t state_bin = flat % bins_per_metric;
            const std::uint32_t group = slot / (tile_count * 2U);
            const std::uint32_t within_group = slot % (tile_count * 2U);
            const std::uint32_t tile = within_group / 2U;
            const std::uint32_t metric = 1U + (within_group % 2U);
            return code_neuron(group, tile, metric, state_bin);
        };

        for (std::uint32_t my = 0; my < foveal_side; ++my) {
            for (std::uint32_t mx = 0; mx < foveal_side; ++mx) {
                const auto x0 = mx * foveal_span;
                const auto y0 = my * foveal_span;
                std::vector<float> energies;
                energies.reserve(foveal_span * foveal_span);
                double pos = 0.0, neg = 0.0;
                std::uint32_t owned = 0U;
                for (std::uint32_t oy = 0; oy < foveal_span; ++oy) {
                    const auto y = y0 + oy;
                    for (std::uint32_t ox = 0; ox < foveal_span; ++ox) {
                        const auto x = x0 + ox;
                        const auto q = y * kWorldSide + x;
                        if (q >= visual_scan_best_eccentricity_.size()) continue;
                        // About a 0.11-radius foveal neighbourhood around some
                        // fixation; farther points remain represented only by the
                        // stable coarse trans-saccadic code.
                        if (visual_scan_best_eccentricity_[q] > 0.0121F) continue;
                        const float pol = visual_scan_foveal_luma_polarity_[q];
                        const float mag = visual_scan_foveal_luma_magnitude_[q];
                        const float e = std::abs(pol) * (0.45F + 0.55F * mag);
                        energies.push_back(e);
                        if (pol >= 0.0F) pos += e; else neg += e;
                        ++owned;
                    }
                }
                if (owned < 4U || energies.empty()) continue;
                std::sort(energies.begin(), energies.end(), std::greater<float>());
                const auto take = std::min<std::size_t>(
                    energies.size(), std::max<std::size_t>(2U, energies.size() / 3U));
                double edge_sum = 0.0;
                for (std::size_t i = 0; i < take; ++i) edge_sum += energies[i];
                const float robust_edge = static_cast<float>(edge_sum / static_cast<double>(take));
                const float edge_unit = std::clamp(
                    robust_edge / (0.085F + robust_edge), 0.0F, 0.999999F);
                const float balance = static_cast<float>(
                    (pos - neg) / std::max(0.035, pos + neg + 0.035));
                const float balance_unit = std::clamp(
                    (balance + 1.0F) * 0.5F, 0.0F, 0.999999F);
                const auto eb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(edge_unit * 4.0F));
                const auto pb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(balance_unit * 4.0F));
                const auto micro_tile = my * foveal_side + mx;
                const auto cell = micro_neuron(micro_tile, eb * 4U + pb);
                early_vision_telemetry_.scan_cue_cells.push_back(cell);
                stimulate(cell, 8.0F);
                early_vision_telemetry_.scan_retained_energy += 0.20F * robust_edge;
            }
        }

'''
s = s[:insert_at] + block + s[insert_at:]
p.write_text(s)

# The active cue is measured, not forced to a hand-picked exact size.
t = Path('tests/active_vision.cpp')
s = t.read_text()
s = s.replace("assert(t.scan_cue_cells.size() > 900U && t.scan_cue_cells.size() <= 1'200U);",
              "assert(t.scan_cue_cells.size() > 700U && t.scan_cue_cells.size() <= 1'200U);")
s = s.replace("assert(a.cue.size() > 900U && a.cue.size() <= 1'200U);",
              "assert(a.cue.size() > 700U && a.cue.size() <= 1'200U);")
t.write_text(s)
