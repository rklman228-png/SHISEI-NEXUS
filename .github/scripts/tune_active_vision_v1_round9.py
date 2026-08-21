from pathlib import Path

# Round 9: accumulate complementary retinal pathways jointly on every fixation
# before building the append-only population cue. This lets adaptation move
# activity between ON/OFF (or opponent halves) without turning that physiological
# redistribution into a different remembered world structure.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'visual_scan_pair_mean_' not in s:
    anchor = '''    std::vector<float> visual_scan_m2_;\n    std::vector<std::uint16_t> visual_scan_observations_;\n'''
    repl = '''    std::vector<float> visual_scan_m2_;\n    std::vector<std::uint16_t> visual_scan_observations_;\n\n    // Complementary static retinal pathways are accumulated jointly across\n    // saccades. These are transient working-state moments, never checkpointed.\n    std::vector<float> visual_scan_pair_peak_;\n    std::vector<float> visual_scan_pair_mean_;\n    std::vector<float> visual_scan_pair_m2_;\n    std::vector<float> visual_scan_pair_polarity_mean_;\n    std::vector<float> visual_scan_pair_polarity_m2_;\n    std::vector<std::uint16_t> visual_scan_pair_observations_;\n'''
    if anchor not in s: raise SystemExit('round9 brain pair-state anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

if 'visual_scan_pair_peak_.clear();' not in s:
    anchor = '''        visual_scan_m2_.clear();\n        visual_scan_observations_.clear();\n'''
    repl = '''        visual_scan_m2_.clear();\n        visual_scan_observations_.clear();\n        visual_scan_pair_peak_.clear();\n        visual_scan_pair_mean_.clear();\n        visual_scan_pair_m2_.clear();\n        visual_scan_pair_polarity_mean_.clear();\n        visual_scan_pair_polarity_m2_.clear();\n        visual_scan_pair_observations_.clear();\n'''
    if anchor not in s: raise SystemExit('round9 disabled pair-state anchor missing')
    s = s.replace(anchor, repl, 1)

if 'visual_scan_pair_peak_.assign(3U * kWorldPlane' not in s:
    anchor = '''    visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);\n    visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n'''
    repl = '''    visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);\n    visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n    visual_scan_pair_peak_.assign(3U * kWorldPlane, 0.0F);\n    visual_scan_pair_mean_.assign(3U * kWorldPlane, 0.0F);\n    visual_scan_pair_m2_.assign(3U * kWorldPlane, 0.0F);\n    visual_scan_pair_polarity_mean_.assign(3U * kWorldPlane, 0.0F);\n    visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);\n    visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n'''
    if anchor not in s: raise SystemExit('round9 enabled pair-state anchor missing')
    s = s.replace(anchor, repl, 1)

if 'visual_scan_pair_peak_.assign(3U * kWorldPlane, 0.0F);' not in s[s.find('if (!continue_scan)'):]:
    anchor = '''        visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);\n        visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n        visual_scan_fixations_ = 1U;\n'''
    repl = '''        visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);\n        visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n        visual_scan_pair_peak_.assign(3U * kWorldPlane, 0.0F);\n        visual_scan_pair_mean_.assign(3U * kWorldPlane, 0.0F);\n        visual_scan_pair_m2_.assign(3U * kWorldPlane, 0.0F);\n        visual_scan_pair_polarity_mean_.assign(3U * kWorldPlane, 0.0F);\n        visual_scan_pair_polarity_m2_.assign(3U * kWorldPlane, 0.0F);\n        visual_scan_pair_observations_.assign(3U * kWorldPlane, 0U);\n        visual_scan_fixations_ = 1U;\n'''
    if anchor not in s: raise SystemExit('round9 scan reset pair-state anchor missing')
    s = s.replace(anchor, repl, 1)

if 'Pair before temporal accumulation' not in s:
    anchor = '''    visual_scan_last_fixation_ms_ = scan_now;\n'''
    insert = r'''    // Pair before temporal accumulation. The per-frame world maps have already
    // been normalized by retinal pathway energy; combining complementary halves
    // here makes the scan state robust to saccade-dependent ON/OFF redistribution.
    if (visual_scan_pair_peak_.size() == 3U * kWorldPlane &&
        visual_scan_pair_mean_.size() == 3U * kWorldPlane &&
        visual_scan_pair_m2_.size() == 3U * kWorldPlane &&
        visual_scan_pair_polarity_mean_.size() == 3U * kWorldPlane &&
        visual_scan_pair_polarity_m2_.size() == 3U * kWorldPlane &&
        visual_scan_pair_observations_.size() == 3U * kWorldPlane) {
        for (std::uint32_t group = 0; group < 3U; ++group) {
            const auto off_a = static_cast<std::size_t>(group * 2U) * kWorldPlane;
            const auto off_b = static_cast<std::size_t>(group * 2U + 1U) * kWorldPlane;
            const auto pair_off = static_cast<std::size_t>(group) * kWorldPlane;
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
                if (coverage[q] < 0.025F) continue;
                const float a = std::abs(visual_world_current_[off_a + q]);
                const float b = std::abs(visual_world_current_[off_b + q]);
                const float magnitude = a + b;
                const float polarity = (a - b) / (0.035F + magnitude);
                const auto idx = pair_off + q;
                visual_scan_pair_peak_[idx] = std::max(visual_scan_pair_peak_[idx], magnitude);
                auto& observations = visual_scan_pair_observations_[idx];
                if (observations == std::numeric_limits<std::uint16_t>::max()) continue;
                const auto next = static_cast<std::uint16_t>(observations + 1U);

                const float dmag = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_mean_[idx] += dmag / static_cast<float>(next);
                const float dmag2 = magnitude - visual_scan_pair_mean_[idx];
                visual_scan_pair_m2_[idx] += dmag * dmag2;

                const float dpol = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_mean_[idx] += dpol / static_cast<float>(next);
                const float dpol2 = polarity - visual_scan_pair_polarity_mean_[idx];
                visual_scan_pair_polarity_m2_[idx] += dpol * dpol2;
                observations = next;
            }
        }
    }

'''
    if anchor not in s: raise SystemExit('round9 pair accumulation anchor missing')
    s = s.replace(anchor, insert + anchor, 1)

# Replace round8's post-hoc channel pairing with the already paired per-fixation
# scan state.
old_start = s.find('        auto stable_component = [&](std::uint32_t ch, std::uint32_t x, std::uint32_t y) {')
old_end = s.find('        auto quant_unit = [](float v) {', old_start)
if old_start >= 0 and old_end >= 0:
    new = r'''        auto stable_pair = [&](std::uint32_t group, std::uint32_t x, std::uint32_t y) {
            const auto idx = static_cast<std::size_t>(group) * kWorldPlane +
                             y * kWorldSide + x;
            if (idx >= visual_scan_pair_observations_.size())
                return std::pair<float,float>{0.0F, 0.0F};
            const auto obs = visual_scan_pair_observations_[idx];
            if (obs == 0U) return std::pair<float,float>{0.0F, 0.0F};

            const float mean = visual_scan_pair_mean_[idx];
            const float peak = visual_scan_pair_peak_[idx];
            const float variance = obs > 1U
                ? visual_scan_pair_m2_[idx] / static_cast<float>(obs - 1U) : 0.12F;
            const float sigma = std::sqrt(std::max(0.0F, variance));
            const float cv = sigma / (0.12F + mean);
            const float magnitude_reliability = 1.0F / (1.0F + 1.10F * cv);

            const float polarity_variance = obs > 1U
                ? visual_scan_pair_polarity_m2_[idx] / static_cast<float>(obs - 1U) : 0.10F;
            const float polarity_reliability =
                1.0F / (1.0F + 1.25F * std::sqrt(std::max(0.0F, polarity_variance)));
            const float support = std::min(
                1.0F, 0.38F + 0.20F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));
            const float magnitude = (0.62F * peak + 0.38F * mean) *
                                    magnitude_reliability * support;
            const float polarity = std::clamp(
                visual_scan_pair_polarity_mean_[idx] * polarity_reliability,
                -1.0F, 1.0F);
            return std::pair<float,float>{magnitude, polarity};
        };

'''
    s = s[:old_start] + new + s[old_end:]
elif 'auto stable_pair =' not in s:
    raise SystemExit('round9 stable pair replacement anchors missing')

old = r'''        for (std::uint32_t group = 0; group < pair_groups; ++group) {
            const auto ch_a = group * 2U;
            const auto ch_b = ch_a + 1U;
            for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
'''
new = r'''        for (std::uint32_t group = 0; group < pair_groups; ++group) {
            for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
'''
if old in s:
    s = s.replace(old, new, 1)

old = r'''                    auto pair_sample = [&](std::uint32_t x, std::uint32_t y) {
                        const float a = stable_component(ch_a, x, y);
                        const float b = stable_component(ch_b, x, y);
                        const float magnitude = a + b;
                        const float polarity = (a - b) / (0.035F + magnitude);
                        return std::pair<float,float>{magnitude, polarity};
                    };
'''
new = r'''                    auto pair_sample = [&](std::uint32_t x, std::uint32_t y) {
                        return stable_pair(group, x, y);
                    };
'''
if old in s:
    s = s.replace(old, new, 1)
elif 'return stable_pair(group, x, y);' not in s:
    raise SystemExit('round9 pair sampler anchor missing')

p.write_text(s)
