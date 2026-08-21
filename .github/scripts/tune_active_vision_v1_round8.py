from pathlib import Path

# Round 8: physiological opponent-pair population code. The six static retinal
# channels are three complementary pairs (Lum ON/OFF, Red/Green, Blue/Yellow).
# Pairing reduces adaptation/polarity noise while preserving generic fine
# structure. No face/object/identity/landmark/task semantics are introduced.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
start_marker = '''    // Append-only trans-saccadic population code. A stable cue must carry\n'''
end_marker = '''        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n                  early_vision_telemetry_.scan_cue_cells.end());\n    }\n'''
start = s.find(start_marker)
end = s.find(end_marker, start)
if start < 0 or end < 0:
    if 'Opponent-pair trans-saccadic population code' not in s:
        raise SystemExit('round8 population block anchor missing')
else:
    end += len(end_marker)
    block = r'''    // Opponent-pair trans-saccadic population code. Retina exposes six
    // static pathways as three complementary physiological pairs. Encoding the
    // pair jointly makes a stable world cue less sensitive to whether adaptation
    // shifted activity from one half of the pair to the other after a saccade.
    // The code is still purely retinotopic and low-level: no object or identity
    // information is supplied.
    constexpr std::uint32_t pair_groups = 3U;
    constexpr std::uint32_t tile_cols = 4U;
    constexpr std::uint32_t tile_rows = 4U;
    constexpr std::uint32_t tile_count = tile_cols * tile_rows;
    constexpr std::uint32_t metrics_per_tile = 4U;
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
                               std::uint32_t metric,
                               std::uint32_t bin) {
            const auto rel = (((group * tile_count + tile) * metrics_per_tile + metric) *
                              bins_per_metric + bin);
            return code0 + rel;
        };

        auto stable_component = [&](std::uint32_t ch, std::uint32_t x, std::uint32_t y) {
            const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
            const auto q = y * kWorldSide + x;
            const auto idx = off + q;
            const auto obs = visual_scan_observations_[idx];
            if (obs == 0U) return 0.0F;
            const float mean = visual_scan_mean_[idx];
            const float peak = visual_scan_trace_[idx];
            const float variance = obs > 1U
                ? visual_scan_m2_[idx] / static_cast<float>(obs - 1U) : 0.18F;
            const float sigma = std::sqrt(std::max(0.0F, variance));
            const float cv = sigma / (0.10F + mean);
            const float reliability = 1.0F / (1.0F + 1.35F * cv);
            const float support = std::min(
                1.0F, 0.35F + 0.20F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));
            return (0.58F * peak + 0.42F * mean) * reliability * support;
        };

        auto quant_unit = [](float v) {
            const float u = std::clamp(v, 0.0F, 0.999999F);
            return static_cast<std::uint32_t>(u * 16.0F);
        };
        auto quant_signed = [&](float v, std::uint32_t effective_bins) {
            const float u = std::clamp((v + 1.0F) * 0.5F, 0.0F, 0.999999F);
            const auto coarse = std::min<std::uint32_t>(
                effective_bins - 1U,
                static_cast<std::uint32_t>(u * static_cast<float>(effective_bins)));
            // Spread coarse physiological states over the 16-neuron population
            // without changing the append-only anatomy.
            return std::min<std::uint32_t>(15U, (coarse * 16U) / effective_bins);
        };

        for (std::uint32_t group = 0; group < pair_groups; ++group) {
            const auto ch_a = group * 2U;
            const auto ch_b = ch_a + 1U;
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
                    double left = 0.0, right = 0.0, top = 0.0, bottom = 0.0;
                    std::uint32_t n = 0U, grad_n = 0U;

                    auto pair_sample = [&](std::uint32_t x, std::uint32_t y) {
                        const float a = stable_component(ch_a, x, y);
                        const float b = stable_component(ch_b, x, y);
                        const float magnitude = a + b;
                        const float polarity = (a - b) / (0.035F + magnitude);
                        return std::pair<float,float>{magnitude, polarity};
                    };

                    for (std::uint32_t y = y0; y < y1; ++y) {
                        for (std::uint32_t x = x0; x < x1; ++x) {
                            const auto [mag, polarity] = pair_sample(x, y);
                            mag_sum += mag;
                            mag_sq += static_cast<double>(mag) * mag;
                            polarity_weighted += static_cast<double>(polarity) *
                                                 static_cast<double>(0.04F + mag);
                            ++n;
                            if (x < x0 + tile_width / 2U) left += mag; else right += mag;
                            if (y < y0 + tile_height / 2U) top += mag; else bottom += mag;
                            if (x + 1U < x1) {
                                grad_sum += std::abs(mag - pair_sample(x + 1U, y).first);
                                ++grad_n;
                            }
                            if (y + 1U < y1) {
                                grad_sum += std::abs(mag - pair_sample(x, y + 1U).first);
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
                    const float texture = (0.62F * sigma + 0.38F * grad_mean) /
                                          (0.055F + mean_mag);
                    const float texture_unit = texture / (1.0F + texture);

                    const float polarity_den = static_cast<float>(
                        static_cast<double>(n) * 0.04 + mag_sum);
                    const float polarity = std::clamp(
                        static_cast<float>(polarity_weighted) / std::max(0.04F, polarity_den),
                        -1.0F, 1.0F);

                    const float lr_total = static_cast<float>(left + right);
                    const float tb_total = static_cast<float>(top + bottom);
                    const float horizontal = std::clamp(
                        static_cast<float>(right - left) / (0.04F + lr_total), -1.0F, 1.0F);
                    const float vertical = std::clamp(
                        static_cast<float>(bottom - top) / (0.04F + tb_total), -1.0F, 1.0F);

                    // Luminance polarity and balances use coarser populations:
                    // ON/OFF adaptation is intrinsically more saccade-sensitive.
                    // Chromatic opponent pairs retain finer bins because their
                    // measured trans-saccadic state is substantially stabler.
                    const auto signed_bins = group == 0U ? 8U : 16U;
                    const std::array<std::uint32_t,4> metric_bins{
                        quant_unit(texture_unit),
                        quant_signed(polarity, signed_bins),
                        quant_signed(horizontal, signed_bins),
                        quant_signed(vertical, signed_bins)
                    };
                    for (std::uint32_t metric = 0; metric < metrics_per_tile; ++metric) {
                        const auto cell = code_neuron(group, tile, metric, metric_bins[metric]);
                        early_vision_telemetry_.scan_cue_cells.push_back(cell);
                        stimulate(cell, 12.0F);
                    }
                    early_vision_telemetry_.scan_retained_energy +=
                        texture + std::abs(polarity) + 0.5F *
                        (std::abs(horizontal) + std::abs(vertical));
                }
            }
        }
        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
                  early_vision_telemetry_.scan_cue_cells.end());
    }
'''
    s = s[:start] + block + s[end:]
    p.write_text(s)
