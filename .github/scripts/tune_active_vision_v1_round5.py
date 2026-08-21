from pathlib import Path

# Stable multi-fixation identity/scene cue: temporal mean + variance are computed
# per gaze-stable world feature. Motion transients remain in Episode.trace but do
# not dominate the stable cue used for episodic retrieval.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'visual_scan_mean_' not in s:
    anchor = '''    std::vector<float> visual_scan_trace_;\n    std::vector<std::uint16_t> visual_scan_observations_;\n'''
    repl = '''    std::vector<float> visual_scan_trace_;\n    std::vector<float> visual_scan_mean_;\n    std::vector<float> visual_scan_m2_;\n    std::vector<std::uint16_t> visual_scan_observations_;\n'''
    if anchor not in s: raise SystemExit('round5 header scan vectors anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

if 'visual_scan_mean_.clear()' not in s:
    anchor = '''        visual_scan_trace_.clear();\n        visual_scan_observations_.clear();\n'''
    repl = '''        visual_scan_trace_.clear();\n        visual_scan_mean_.clear();\n        visual_scan_m2_.clear();\n        visual_scan_observations_.clear();\n'''
    if anchor not in s: raise SystemExit('round5 disabled clear anchor missing')
    s = s.replace(anchor, repl, 1)

if 'visual_scan_mean_.assign(kWorldFeatureCells' not in s:
    anchor = '''    visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);\n    visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n'''
    repl = '''    visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);\n    visual_scan_mean_.assign(kWorldFeatureCells, 0.0F);\n    visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);\n    visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n'''
    if anchor not in s: raise SystemExit('round5 enabled assign anchor missing')
    s = s.replace(anchor, repl, 1)

old = '''        visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);\n        visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n        visual_scan_fixations_ = 1U;\n'''
new = '''        visual_scan_trace_.assign(kWorldFeatureCells, 0.0F);\n        visual_scan_mean_.assign(kWorldFeatureCells, 0.0F);\n        visual_scan_m2_.assign(kWorldFeatureCells, 0.0F);\n        visual_scan_observations_.assign(kWorldFeatureCells, 0U);\n        visual_scan_fixations_ = 1U;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'visual_scan_m2_.assign(kWorldFeatureCells' not in s:
    raise SystemExit('round5 new-scan reset anchor missing')

old = '''    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {\n        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n            if (coverage[q] < 0.025F) continue;\n            const auto idx = off + q;\n            const float sample = std::abs(visual_world_current_[idx]);\n            if (sample <= 0.10F) continue;\n            visual_scan_trace_[idx] = std::max(visual_scan_trace_[idx], sample);\n            auto& observations = visual_scan_observations_[idx];\n            if (observations != std::numeric_limits<std::uint16_t>::max()) ++observations;\n        }\n    }\n'''
new = '''    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {\n        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n            if (coverage[q] < 0.025F) continue;\n            const auto idx = off + q;\n            const float sample = std::abs(visual_world_current_[idx]);\n            visual_scan_trace_[idx] = std::max(visual_scan_trace_[idx], sample);\n\n            // Welford running moments are independent of fixation order. Count\n            // every covered sample, including a quiet one, so a transient that\n            // appears only after one saccade receives high variance instead of\n            // masquerading as a stable world feature.\n            auto& observations = visual_scan_observations_[idx];\n            if (observations != std::numeric_limits<std::uint16_t>::max()) {\n                const auto next = static_cast<std::uint16_t>(observations + 1U);\n                const float delta = sample - visual_scan_mean_[idx];\n                visual_scan_mean_[idx] += delta / static_cast<float>(next);\n                const float delta2 = sample - visual_scan_mean_[idx];\n                visual_scan_m2_[idx] += delta * delta2;\n                observations = next;\n            }\n        }\n    }\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Welford running moments' not in s:
    raise SystemExit('round5 scan accumulation anchor missing')

start_marker = '''    // Spatially balanced retinotopic cue. Episodic memory currently retains at\n'''
end_marker = '''    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n              early_vision_telemetry_.scan_cue_cells.end());\n'''
start = s.find(start_marker)
end = s.find(end_marker, start)
if start < 0 or end < 0:
    if 'Trans-saccadic stability cue' not in s:
        raise SystemExit('round5 cue selection anchors missing')
else:
    end += len(end_marker)
    new_block = r'''    // Trans-saccadic stability cue. A stable scene/object representation uses
    // the six static retinal pathways; Motion ON/OFF continue to participate in
    // cortical dynamics and Episode.trace, but saccade-induced motion is not a
    // stable identity cue. Four-by-four generic retinotopic tiles with two
    // winners per tile use the entire 192-cell episodic cue budget:
    // 6 pathways * 16 tiles * 2 = 192.
    constexpr std::uint32_t stable_channels = 6U;
    constexpr std::uint32_t tile_cols = 4U;
    constexpr std::uint32_t tile_rows = 4U;
    constexpr std::uint32_t tile_width = kWorldSide / tile_cols;
    constexpr std::uint32_t tile_height = kWorldSide / tile_rows;
    constexpr std::uint32_t winners_per_tile = 2U;

    for (std::uint32_t ch = 0; ch < stable_channels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
            for (std::uint32_t tx = 0; tx < tile_cols; ++tx) {
                const auto x0 = tx * tile_width;
                const auto y0 = ty * tile_height;
                const auto x1 = (tx + 1U) * tile_width;
                const auto y1 = (ty + 1U) * tile_height;

                double tile_sum = 0.0;
                std::uint32_t tile_count = 0U;
                for (std::uint32_t y = y0; y < y1; ++y) {
                    for (std::uint32_t x = x0; x < x1; ++x) {
                        const auto q = y * kWorldSide + x;
                        const auto idx = off + q;
                        if (visual_scan_observations_[idx] == 0U) continue;
                        tile_sum += visual_scan_mean_[idx];
                        ++tile_count;
                    }
                }
                const float tile_mean = tile_count > 0U
                    ? static_cast<float>(tile_sum / static_cast<double>(tile_count)) : 0.0F;

                std::vector<std::pair<float, std::uint32_t>> candidates;
                candidates.reserve(tile_width * tile_height);
                for (std::uint32_t y = y0; y < y1; ++y) {
                    for (std::uint32_t x = x0; x < x1; ++x) {
                        const auto q = y * kWorldSide + x;
                        const auto idx = off + q;
                        const auto obs = visual_scan_observations_[idx];
                        if (obs == 0U) continue;
                        const float mean = visual_scan_mean_[idx];
                        if (mean <= 0.10F) continue;
                        const float variance = obs > 1U
                            ? visual_scan_m2_[idx] / static_cast<float>(obs - 1U) : 0.18F;
                        const float sigma = std::sqrt(std::max(0.0F, variance));
                        const float cv = sigma / (0.12F + mean);
                        const float reliability = 1.0F / (1.0F + 2.8F * cv);
                        const float support = std::min(1.0F, 0.40F + 0.22F * static_cast<float>(obs));
                        const float normalized = mean / (0.16F + tile_mean);
                        const float contrast = std::abs(mean - tile_mean) / (0.12F + tile_mean);
                        const float score = (normalized + 0.28F * contrast) * reliability * support;
                        candidates.emplace_back(score, q);
                    }
                }
                std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
                    if (std::abs(a.first - b.first) > 1.0e-6F) return a.first > b.first;
                    return a.second < b.second;
                });
                const auto take = std::min<std::size_t>(winners_per_tile, candidates.size());
                for (std::size_t i = 0; i < take; ++i) {
                    const auto q = candidates[i].second;
                    early_vision_telemetry_.scan_cue_cells.push_back(
                        world0 + static_cast<std::uint32_t>(off + q));
                    early_vision_telemetry_.scan_retained_energy += visual_scan_mean_[off + q];
                }
            }
        }
    }
    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
              early_vision_telemetry_.scan_cue_cells.end());
'''
    s = s[:start] + new_block + s[end:]

p.write_text(s)
