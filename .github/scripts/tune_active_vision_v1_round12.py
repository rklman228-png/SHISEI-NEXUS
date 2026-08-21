from pathlib import Path

# Round 12: raise episodic spatial resolution without increasing the population
# budget. The same 3072 append-only neurons become 3 opponent groups x 64
# retinotopic tiles x 16 population bins, with exactly 192 active cue neurons.
# Luminance uses local contrast/texture strength; chromatic pairs combine texture
# and opponent polarity. No object/face/identity/landmark semantics are encoded.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
start_marker = '''    // Opponent-pair trans-saccadic population code. Retina exposes six\n'''
end_marker = '''        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n                  early_vision_telemetry_.scan_cue_cells.end());\n    }\n'''
start = s.find(start_marker)
end = s.find(end_marker, start)
if start < 0 or end < 0:
    if 'Fine-grid opponent population code' not in s:
        raise SystemExit('round12 population block anchor missing')
else:
    end += len(end_marker)
    block = r'''    // Fine-grid opponent population code. Human-like active vision needs
    // local detail to survive memory binding: 4x4 tiles averaged small changes
    // away. Keep the same 3072-neuron append-only budget but use 8x8 world
    // tiles and one distributed low-level feature per opponent group/tile.
    constexpr std::uint32_t pair_groups = 3U;
    constexpr std::uint32_t tile_cols = 8U;
    constexpr std::uint32_t tile_rows = 8U;
    constexpr std::uint32_t tile_count = tile_cols * tile_rows;
    constexpr std::uint32_t metrics_per_tile = 1U;
    constexpr std::uint32_t bins_per_metric = 16U;
    constexpr std::uint32_t code_cells =
        pair_groups * tile_count * metrics_per_tile * bins_per_metric; // 3072
    constexpr std::uint32_t code_min_begin = 250'000U;
    constexpr std::uint32_t tile_width = kWorldSide / tile_cols;
    constexpr std::uint32_t tile_height = kWorldSide / tile_rows;

    std::uint32_t code0 = cfg_.neurons;
    for (const auto& stage : growth_stages_) {
        if (stage.from_neurons < code_min_begin || stage.to_neurons < stage.from_neurons) continue;
        if (stage.to_neurons - stage.from_neurons < code_cells) continue;
        code0 = stage.from_neurons;
        break;
    }
    const bool population_code_enabled =
        code0 <= cfg_.neurons && code_cells <= cfg_.neurons - code0;

    if (population_code_enabled) {
        auto code_neuron = [&](std::uint32_t group,
                               std::uint32_t tile,
                               std::uint32_t bin) {
            const auto rel = ((group * tile_count + tile) * bins_per_metric + bin);
            return code0 + rel;
        };

        auto stable_pair = [&](std::uint32_t group, std::uint32_t x, std::uint32_t y) {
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
            const float cv = sigma / (0.10F + mean);
            const float magnitude_reliability = 1.0F / (1.0F + 1.05F * cv);

            const float polarity_variance = obs > 1U
                ? visual_scan_pair_polarity_m2_[idx] / static_cast<float>(obs - 1U) : 0.10F;
            const float polarity_reliability =
                1.0F / (1.0F + 1.20F * std::sqrt(std::max(0.0F, polarity_variance)));
            const float support = std::min(
                1.0F, 0.38F + 0.20F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));
            const float magnitude = (0.58F * peak + 0.42F * mean) *
                                    magnitude_reliability * support;
            const float polarity = std::clamp(
                visual_scan_pair_polarity_mean_[idx] * polarity_reliability,
                -1.0F, 1.0F);
            return std::pair<float,float>{magnitude, polarity};
        };

        for (std::uint32_t group = 0; group < pair_groups; ++group) {
            for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
                for (std::uint32_t tx = 0; tx < tile_cols; ++tx) {
                    const auto tile = ty * tile_cols + tx;
                    const auto x0 = tx * tile_width;
                    const auto y0 = ty * tile_height;
                    const auto x1 = (tx + 1U) * tile_width;
                    const auto y1 = (ty + 1U) * tile_height;

                    double mag_sum = 0.0;
                    double mag_sq = 0.0;
                    double grad_sum = 0.0;
                    double polarity_weighted = 0.0;
                    std::uint32_t n = 0U, grad_n = 0U;

                    for (std::uint32_t y = y0; y < y1; ++y) {
                        for (std::uint32_t x = x0; x < x1; ++x) {
                            const auto [mag, polarity] = stable_pair(group, x, y);
                            mag_sum += mag;
                            mag_sq += static_cast<double>(mag) * mag;
                            polarity_weighted += static_cast<double>(polarity) *
                                                 static_cast<double>(0.035F + mag);
                            ++n;
                            if (x + 1U < x1) {
                                grad_sum += std::abs(mag - stable_pair(group, x + 1U, y).first);
                                ++grad_n;
                            }
                            if (y + 1U < y1) {
                                grad_sum += std::abs(mag - stable_pair(group, x, y + 1U).first);
                                ++grad_n;
                            }
                        }
                    }

                    const float mean_mag = n > 0U
                        ? static_cast<float>(mag_sum / static_cast<double>(n)) : 0.0F;
                    const float variance = n > 0U
                        ? std::max(0.0F,
                            static_cast<float>(mag_sq / static_cast<double>(n)) -
                            mean_mag * mean_mag)
                        : 0.0F;
                    const float sigma = std::sqrt(variance);
                    const float grad_mean = grad_n > 0U
                        ? static_cast<float>(grad_sum / static_cast<double>(grad_n)) : 0.0F;
                    const float texture = (0.55F * sigma + 0.45F * grad_mean) /
                                          (0.045F + mean_mag);
                    const float texture_unit = std::clamp(
                        texture / (1.0F + texture), 0.0F, 0.999999F);

                    const float polarity_den = static_cast<float>(
                        static_cast<double>(n) * 0.035 + mag_sum);
                    const float polarity = std::clamp(
                        static_cast<float>(polarity_weighted) / std::max(0.035F, polarity_den),
                        -1.0F, 1.0F);

                    std::uint32_t bin = 0U;
                    if (group == 0U) {
                        // Local luminance magnitude is already contrast-normalized
                        // by round11. Keep a fine 16-state strength population so
                        // small grayscale structure is not averaged away.
                        const float strength = std::clamp(
                            0.62F * (mean_mag / (0.16F + mean_mag)) +
                            0.38F * texture_unit,
                            0.0F, 0.999999F);
                        bin = static_cast<std::uint32_t>(strength * 16.0F);
                    } else {
                        // Spatial localization now comes from the 8x8 tile itself,
                        // so the single chromatic population can spend its states
                        // on texture strength and opponent polarity together.
                        const auto tb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(texture_unit * 4.0F));
                        const float pu = std::clamp((polarity + 1.0F) * 0.5F, 0.0F, 0.999999F);
                        const auto pb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(pu * 4.0F));
                        bin = tb * 4U + pb;
                    }

                    const auto cell = code_neuron(group, tile, bin);
                    early_vision_telemetry_.scan_cue_cells.push_back(cell);
                    early_vision_telemetry_.scan_retained_energy +=
                        texture + mean_mag + 0.35F * std::abs(polarity);
                    stimulate(cell, 12.0F);
                }
            }
        }
        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
                  early_vision_telemetry_.scan_cue_cells.end());
    }
'''
    s = s[:start] + block + s[end:]
    p.write_text(s)
