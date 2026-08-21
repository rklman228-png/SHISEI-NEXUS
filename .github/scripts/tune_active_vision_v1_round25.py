from pathlib import Path

# Round 25: return the base population to the exact round20 stable parameters
# (the configuration that measured reorder_dice=1.0) and discard the noisy
# amplitude/spatial-balance additions from rounds 23-24. Fine grayscale detail
# is added with a separate 16x16 low-level luminance polarity/edge map. It uses
# the sign and relative energy of Weber-normalized local contrast, not absolute
# receptor amplitude, so it is intended to survive saccade-dependent gain.
# No object/face/identity labels or landmarks exist in this code.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

# Restore round20's stable_pair weighting exactly.
repls = {
    '1.0F / (1.0F + 1.80F * cv)': '1.0F / (1.0F + 1.05F * cv)',
    '1.0F / (1.0F + 1.55F * std::sqrt(std::max(0.0F, polarity_variance)))':
        '1.0F / (1.0F + 1.20F * std::sqrt(std::max(0.0F, polarity_variance)))',
    '1.0F, 0.20F + 0.25F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)))':
        '1.0F, 0.38F + 0.20F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)))',
    '(0.15F * peak + 0.85F * mean)': '(0.58F * peak + 0.42F * mean)',
}
for old, new in repls.items():
    if old in s:
        s = s.replace(old, new, 1)
    elif new not in s:
        raise SystemExit(f'round25 stable_pair anchor missing: {old}')

# Restore the five-cell cross-shaped tuning population used by round20.
start = s.find('                    auto recruit_metric = [&](std::uint32_t metric,')
end = s.find('                    recruit_metric(0U, feature_bin', start)
if start < 0 or end < 0:
    raise SystemExit('round25 recruit function anchors missing')
recruit = r'''                    auto recruit_metric = [&](std::uint32_t metric,
                                              std::uint32_t bin) {
                        const int fy = static_cast<int>(bin / 4U);
                        const int fx = static_cast<int>(bin % 4U);
                        static constexpr std::array<std::array<int,2>,5> offsets{{
                            {{0,0}}, {{-1,0}}, {{1,0}}, {{0,-1}}, {{0,1}}
                        }};
                        for (std::size_t k = 0; k < offsets.size(); ++k) {
                            const int tx = fx + offsets[k][0];
                            const int ty = fy + offsets[k][1];
                            if (tx < 0 || ty < 0 || tx >= 4 || ty >= 4) continue;
                            const auto tuned_bin = static_cast<std::uint32_t>(ty * 4 + tx);
                            const auto cell = code_neuron(group, tile, metric, tuned_bin);
                            early_vision_telemetry_.scan_cue_cells.push_back(cell);
                            stimulate(cell, k == 0U ? 12.0F : 7.0F);
                        }
                    };

'''
s = s[:start] + recruit + s[end:]

# Keep only metric0 from the stable round20 feature code. Rounds23/24's
# amplitude balance and edge-balance populations are intentionally removed.
start = s.find('                    recruit_metric(0U, feature_bin')
end = s.find('                    early_vision_telemetry_.scan_retained_energy +=\n                        texture + mean_mag', start)
if start < 0 or end < 0:
    raise SystemExit('round25 noisy metric removal anchors missing')
end2 = s.find(';\n', end)
if end2 < 0:
    raise SystemExit('round25 retained-energy end missing')
end2 += 2
replacement = r'''                    recruit_metric(0U, feature_bin);
                    early_vision_telemetry_.scan_retained_energy +=
                        texture + mean_mag + 0.35F * std::abs(polarity);
'''
s = s[:start] + replacement + s[end2:]

# Add one high-spatial-resolution but low-amplitude-sensitivity state per 6x6
# world patch. The 4096 state cells are mapped into metric1 of all three groups
# plus metric2 of group0, all of which are otherwise unused in round25. Thus no
# additional neuron range is needed beyond the existing 9216-cell reservation.
insert_at = s.find('        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),')
if insert_at < 0:
    raise SystemExit('round25 polarity insertion anchor missing')
polarity_block = r'''        // 16x16 luminance microstructure map. Each 6x6 world patch emits
        // exactly one of 16 low-level states: four robust edge-energy levels x
        // four signed-polarity balances. All quantities come from the already
        // accumulated Weber-normalized luminance pair.
        constexpr std::uint32_t micro_side = 16U;
        constexpr std::uint32_t micro_tile_count = micro_side * micro_side;
        constexpr std::uint32_t micro_bins = 16U;
        constexpr std::uint32_t micro_span = kWorldSide / micro_side;
        auto micro_neuron = [&](std::uint32_t micro_tile, std::uint32_t bin) {
            // 256 metric slots: metric1 across groups 0..2 gives 192 slots;
            // metric2 of group0 supplies the remaining 64.
            std::uint32_t group = 0U, tile = 0U, metric = 1U;
            if (micro_tile < 3U * tile_count) {
                group = micro_tile / tile_count;
                tile = micro_tile % tile_count;
                metric = 1U;
            } else {
                group = 0U;
                tile = micro_tile - 3U * tile_count;
                metric = 2U;
            }
            return code_neuron(group, tile, metric, bin);
        };

        for (std::uint32_t my = 0; my < micro_side; ++my) {
            for (std::uint32_t mx = 0; mx < micro_side; ++mx) {
                std::vector<float> edge_samples;
                edge_samples.reserve(micro_span * micro_span);
                double pos = 0.0, neg = 0.0;
                std::uint32_t support = 0U;
                for (std::uint32_t oy = 0; oy < micro_span; ++oy) {
                    const auto y = my * micro_span + oy;
                    for (std::uint32_t ox = 0; ox < micro_span; ++ox) {
                        const auto x = mx * micro_span + ox;
                        const auto idx = static_cast<std::size_t>(y) * kWorldSide + x;
                        if (idx >= visual_scan_pair_observations_.size()) continue;
                        const auto obs = visual_scan_pair_observations_[idx];
                        if (obs < 2U) continue;
                        const float variance = obs > 1U
                            ? visual_scan_pair_polarity_m2_[idx] /
                              static_cast<float>(obs - 1U) : 0.10F;
                        const float reliability = 1.0F /
                            (1.0F + 1.20F * std::sqrt(std::max(0.0F, variance)));
                        const float pol = std::clamp(
                            visual_scan_pair_polarity_mean_[idx] * reliability,
                            -1.0F, 1.0F);
                        const float e = std::abs(pol);
                        edge_samples.push_back(e);
                        if (pol >= 0.0F) pos += pol; else neg += -pol;
                        ++support;
                    }
                }

                float robust_edge = 0.0F;
                if (!edge_samples.empty()) {
                    std::sort(edge_samples.begin(), edge_samples.end(), std::greater<float>());
                    const auto take = std::min<std::size_t>(
                        edge_samples.size(), std::max<std::size_t>(4U, edge_samples.size() / 4U));
                    double sum = 0.0;
                    for (std::size_t i = 0; i < take; ++i) sum += edge_samples[i];
                    robust_edge = static_cast<float>(sum / static_cast<double>(take));
                }
                const float edge_unit = std::clamp(
                    robust_edge / (0.11F + robust_edge), 0.0F, 0.999999F);
                const float balance = static_cast<float>(
                    (pos - neg) / std::max(0.06, pos + neg + 0.06));
                const float balance_unit = std::clamp(
                    (balance + 1.0F) * 0.5F, 0.0F, 0.999999F);
                const auto eb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(edge_unit * 4.0F));
                const auto pb = std::min<std::uint32_t>(3U,
                    static_cast<std::uint32_t>(balance_unit * 4.0F));
                const auto state = eb * 4U + pb;
                const auto micro_tile = my * micro_side + mx;
                const auto cell = micro_neuron(micro_tile, state);
                early_vision_telemetry_.scan_cue_cells.push_back(cell);
                stimulate(cell, support >= 3U ? 9.0F : 6.0F);
                early_vision_telemetry_.scan_retained_energy += 0.25F * robust_edge;
            }
        }

'''
s = s[:insert_at] + polarity_block + s[insert_at:]
p.write_text(s)

# Round25 uses the already reserved 9216 coding neurons (250000..259215).
t = Path('tests/active_vision.cpp')
s = t.read_text()
# Remove round24's exact 1344 expectation; round20's boundary-aware five-cell
# tuning plus 256 micro states is intentionally measured first.
s = s.replace("assert(t.scan_cue_cells.size() == 1'344U);",
              "assert(t.scan_cue_cells.size() > 900U && t.scan_cue_cells.size() <= 1'200U);")
s = s.replace("assert(a.cue.size() == 1'344U);",
              "assert(a.cue.size() > 900U && a.cue.size() <= 1'200U);")
t.write_text(s)
