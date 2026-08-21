from pathlib import Path

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
start_marker = '''    // Episodic memory can currently retain 192 cue cells. Balance that finite\n'''
end_marker = '''    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n              early_vision_telemetry_.scan_cue_cells.end());\n'''
start = s.find(start_marker)
end = s.find(end_marker, start)
if start < 0 or end < 0:
    if 'Spatially balanced retinotopic cue' in s:
        raise SystemExit(0)
    raise SystemExit('round3 cue selection anchors missing')
end += len(end_marker)

new = r'''    // Spatially balanced retinotopic cue. Episodic memory currently retains at
    // most 192 cue cells, so divide the 96x96 world sheet into 4x3 generic
    // tiles and keep two locally distinctive cells from every tile in every
    // retinal pathway: 4 * 3 * 2 * 8 = 192. This prevents a high-energy region
    // from evicting fine structure elsewhere and carries no face/object
    // landmarks or semantic prior.
    constexpr std::uint32_t tile_cols = 4U;
    constexpr std::uint32_t tile_rows = 3U;
    constexpr std::uint32_t tile_width = kWorldSide / tile_cols;   // 24
    constexpr std::uint32_t tile_height = kWorldSide / tile_rows; // 32
    constexpr std::uint32_t winners_per_tile = 2U;

    for (std::uint32_t ch = 0; ch < kDetailChannels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
            for (std::uint32_t tx = 0; tx < tile_cols; ++tx) {
                const auto x0 = tx * tile_width;
                const auto y0 = ty * tile_height;
                const auto x1 = (tx + 1U) * tile_width;
                const auto y1 = (ty + 1U) * tile_height;

                double sum = 0.0;
                std::uint32_t count = 0U;
                for (std::uint32_t y = y0; y < y1; ++y) {
                    for (std::uint32_t x = x0; x < x1; ++x) {
                        const auto q = y * kWorldSide + x;
                        const float v = visual_scan_trace_[off + q];
                        if (v <= 0.10F) continue;
                        sum += v;
                        ++count;
                    }
                }
                const float local_mean = count > 0U
                    ? static_cast<float>(sum / static_cast<double>(count)) : 0.0F;

                std::vector<std::pair<float, std::uint32_t>> candidates;
                candidates.reserve(tile_width * tile_height);
                for (std::uint32_t y = y0; y < y1; ++y) {
                    for (std::uint32_t x = x0; x < x1; ++x) {
                        const auto q = y * kWorldSide + x;
                        const auto idx = off + q;
                        const float v = visual_scan_trace_[idx];
                        if (v <= 0.16F) continue;

                        // Local gain normalization makes the selected spatial
                        // detail robust to global retinal adaptation while the
                        // contrast term keeps small local structure relevant.
                        const float normalized = v / (0.18F + local_mean);
                        const float contrast = std::abs(v - local_mean) /
                                               (0.12F + local_mean);
                        const float score = normalized + 0.30F * contrast;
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
                    early_vision_telemetry_.scan_retained_energy += visual_scan_trace_[off + q];
                }
            }
        }
    }
    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
              early_vision_telemetry_.scan_cue_cells.end());
'''

s = s[:start] + new + s[end:]
p.write_text(s)
