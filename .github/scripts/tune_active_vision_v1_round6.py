from pathlib import Path

# Round 6: build the stable episodic cue from local spatial structure rather
# than absolute retinal gain. This is generic early-vision processing only:
# no object, face, identity, landmark or task label participates.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

start_marker = '''    // Trans-saccadic stability cue. A stable scene/object representation uses\n'''
end_marker = '''    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n              early_vision_telemetry_.scan_cue_cells.end());\n'''
start = s.find(start_marker)
end = s.find(end_marker, start)
if start < 0 or end < 0:
    if 'Local-structure trans-saccadic cue' not in s:
        raise SystemExit('round6 cue selection anchors missing')
else:
    end += len(end_marker)
    new_block = r'''    // Local-structure trans-saccadic cue. Absolute retinal gain changes with
    // adaptation and eye-movement history; local contrast/gradient geometry is
    // much more stable. Motion ON/OFF remain in cortical dynamics and temporal
    // Episode.trace but do not define the stable scene cue.
    constexpr std::uint32_t stable_channels = 6U;
    constexpr std::uint32_t tile_cols = 4U;
    constexpr std::uint32_t tile_rows = 4U;
    constexpr std::uint32_t tile_width = kWorldSide / tile_cols;
    constexpr std::uint32_t tile_height = kWorldSide / tile_rows;
    constexpr std::uint32_t winners_per_tile = 2U;
    constexpr int neighbourhood_radius = 2;
    constexpr int nms_radius = 4;

    for (std::uint32_t ch = 0; ch < stable_channels; ++ch) {
        const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
        std::vector<float> structure_score(kWorldPlane, 0.0F);

        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            const auto idx = off + q;
            const auto obs = visual_scan_observations_[idx];
            if (obs == 0U) continue;

            // Max pooling preserves the best foveal look obtained during the
            // scan, while the running mean prevents a single transient from
            // dominating. Their mixture is then compared only with neighbours.
            const float value = 0.64F * visual_scan_trace_[idx] +
                                0.36F * visual_scan_mean_[idx];
            if (value <= 0.045F) continue;

            const int x = static_cast<int>(q % kWorldSide);
            const int y = static_cast<int>(q / kWorldSide);
            double neighbour_sum = 0.0;
            double neighbour_sq = 0.0;
            std::uint32_t neighbour_count = 0U;

            for (int dy = -neighbourhood_radius; dy <= neighbourhood_radius; ++dy) {
                for (int dx = -neighbourhood_radius; dx <= neighbourhood_radius; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    const int xx = x + dx;
                    const int yy = y + dy;
                    if (xx < 0 || yy < 0 || xx >= static_cast<int>(kWorldSide) ||
                        yy >= static_cast<int>(kWorldSide)) continue;
                    const auto nq = static_cast<std::uint32_t>(yy) * kWorldSide +
                                    static_cast<std::uint32_t>(xx);
                    const auto nidx = off + nq;
                    if (visual_scan_observations_[nidx] == 0U) continue;
                    const float nv = 0.64F * visual_scan_trace_[nidx] +
                                     0.36F * visual_scan_mean_[nidx];
                    neighbour_sum += nv;
                    neighbour_sq += static_cast<double>(nv) * nv;
                    ++neighbour_count;
                }
            }
            if (neighbour_count < 4U) continue;

            const float local_mean = static_cast<float>(
                neighbour_sum / static_cast<double>(neighbour_count));
            const float local_var = std::max(
                0.0F,
                static_cast<float>(neighbour_sq / static_cast<double>(neighbour_count)) -
                    local_mean * local_mean);
            const float local_sigma = std::sqrt(local_var);
            const float local_contrast = std::abs(value - local_mean) /
                                         (0.065F + local_sigma + 0.18F * local_mean);

            auto neighbour_value = [&](int xx, int yy) {
                xx = std::clamp(xx, 0, static_cast<int>(kWorldSide) - 1);
                yy = std::clamp(yy, 0, static_cast<int>(kWorldSide) - 1);
                const auto nq = static_cast<std::uint32_t>(yy) * kWorldSide +
                                static_cast<std::uint32_t>(xx);
                const auto nidx = off + nq;
                if (visual_scan_observations_[nidx] == 0U) return local_mean;
                return 0.64F * visual_scan_trace_[nidx] +
                       0.36F * visual_scan_mean_[nidx];
            };
            const float gx = std::abs(neighbour_value(x + 2, y) -
                                      neighbour_value(x - 2, y));
            const float gy = std::abs(neighbour_value(x, y + 2) -
                                      neighbour_value(x, y - 2));
            const float gradient = std::sqrt(gx * gx + gy * gy) /
                                   (0.08F + local_mean + 0.35F * local_sigma);

            const float temporal_variance = obs > 1U
                ? visual_scan_m2_[idx] / static_cast<float>(obs - 1U) : 0.18F;
            const float temporal_sigma = std::sqrt(std::max(0.0F, temporal_variance));
            const float temporal_cv = temporal_sigma / (0.10F + visual_scan_mean_[idx]);
            const float reliability = 1.0F / (1.0F + 1.65F * temporal_cv);
            const float support = std::min(
                1.0F, 0.32F + 0.19F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));

            structure_score[q] = (local_contrast + 0.42F * gradient) *
                                 reliability * support;
        }

        // Spatially balanced local non-maximum suppression. Nearby cells that
        // describe one edge compete with each other, so small gain fluctuations
        // cannot replace the whole cue with adjacent copies of the same feature.
        for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
            for (std::uint32_t tx = 0; tx < tile_cols; ++tx) {
                const auto x0 = tx * tile_width;
                const auto y0 = ty * tile_height;
                const auto x1 = (tx + 1U) * tile_width;
                const auto y1 = (ty + 1U) * tile_height;
                std::vector<std::pair<float, std::uint32_t>> candidates;
                candidates.reserve(tile_width * tile_height);

                for (std::uint32_t y = y0; y < y1; ++y) {
                    for (std::uint32_t x = x0; x < x1; ++x) {
                        const auto q = y * kWorldSide + x;
                        if (structure_score[q] <= 0.035F) continue;
                        candidates.emplace_back(structure_score[q], q);
                    }
                }
                std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
                    if (std::abs(a.first - b.first) > 1.0e-6F) return a.first > b.first;
                    return a.second < b.second;
                });

                std::vector<std::uint32_t> chosen;
                chosen.reserve(winners_per_tile);
                for (const auto& candidate : candidates) {
                    const auto q = candidate.second;
                    const int x = static_cast<int>(q % kWorldSide);
                    const int y = static_cast<int>(q / kWorldSide);
                    bool suppressed = false;
                    for (const auto keep : chosen) {
                        const int kx = static_cast<int>(keep % kWorldSide);
                        const int ky = static_cast<int>(keep / kWorldSide);
                        if (std::max(std::abs(x - kx), std::abs(y - ky)) <= nms_radius) {
                            suppressed = true;
                            break;
                        }
                    }
                    if (suppressed) continue;
                    chosen.push_back(q);
                    early_vision_telemetry_.scan_cue_cells.push_back(
                        world0 + static_cast<std::uint32_t>(off + q));
                    early_vision_telemetry_.scan_retained_energy += candidate.first;
                    if (chosen.size() >= winners_per_tile) break;
                }
            }
        }
    }
    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
              early_vision_telemetry_.scan_cue_cells.end());
'''
    s = s[:start] + new_block + s[end:]
    p.write_text(s)
