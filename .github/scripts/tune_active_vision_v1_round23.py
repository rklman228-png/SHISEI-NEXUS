from pathlib import Path

# Round 23: abandon the unstable 12x12 partition and keep the proven 8x8
# trans-saccadic support windows, while adding a second low-level population per
# tile for within-tile spatial balance. This gives sub-tile localization without
# shrinking the pooling window enough for receptor-history noise to dominate.
# Two metrics x 3 opponent groups x 64 tiles x 16 cells = 6144 append-only
# coding neurons; three overlapping tuning cells per metric produce a 1152-cell
# cue, below the developed 1536-cell episodic limit. No semantic labels.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
start = s.find('    // Fine-grid opponent population code.')
end = s.find('    std::vector<float> position_error', start)
if start < 0 or end < 0:
    raise SystemExit('round23 population block anchors missing')

block = r'''    // Stable hierarchical trans-saccadic population code. A 12x12 world
    // support window is large enough to average receptor-history noise. Fine
    // localization is carried by a second, gain-invariant within-tile balance
    // population instead of by making the support window itself smaller.
    constexpr std::uint32_t pair_groups = 3U;
    constexpr std::uint32_t tile_cols = 8U;
    constexpr std::uint32_t tile_rows = 8U;
    constexpr std::uint32_t tile_count = tile_cols * tile_rows;
    constexpr std::uint32_t metrics_per_tile = 2U;
    constexpr std::uint32_t bins_per_metric = 16U;
    constexpr std::uint32_t code_cells =
        pair_groups * tile_count * metrics_per_tile * bins_per_metric; // 6144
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
            const float magnitude_reliability = 1.0F / (1.0F + 1.80F * cv);

            const float polarity_variance = obs > 1U
                ? visual_scan_pair_polarity_m2_[idx] / static_cast<float>(obs - 1U) : 0.10F;
            const float polarity_reliability =
                1.0F / (1.0F + 1.55F * std::sqrt(std::max(0.0F, polarity_variance)));
            const float support = std::min(
                1.0F, 0.20F + 0.25F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));
            const float magnitude = (0.15F * peak + 0.85F * mean) *
                                    magnitude_reliability * support;
            const float polarity = std::clamp(
                visual_scan_pair_polarity_mean_[idx] * polarity_reliability,
                -1.0F, 1.0F);
            return std::pair<float,float>{magnitude, polarity};
        };

        auto tuned_neighbour = [](float unit, int base) {
            const float scaled = std::clamp(unit, 0.0F, 0.999999F) * 4.0F;
            const float fraction = scaled - std::floor(scaled);
            int step = fraction >= 0.5F ? 1 : -1;
            if (base + step < 0 || base + step >= 4) step = -step;
            return std::clamp(base + step, 0, 3);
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
                    double left = 0.0, right = 0.0, top = 0.0, bottom = 0.0;
                    std::uint32_t n = 0U, grad_n = 0U;

                    for (std::uint32_t y = y0; y < y1; ++y) {
                        for (std::uint32_t x = x0; x < x1; ++x) {
                            const auto [mag, polarity] = stable_pair(group, x, y);
                            mag_sum += mag;
                            mag_sq += static_cast<double>(mag) * mag;
                            polarity_weighted += static_cast<double>(polarity) *
                                                 static_cast<double>(0.035F + mag);
                            if (x < x0 + tile_width / 2U) left += mag; else right += mag;
                            if (y < y0 + tile_height / 2U) top += mag; else bottom += mag;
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

                    std::uint32_t feature_bin = 0U;
                    float feature_y_unit = 0.5F;
                    float feature_x_unit = 0.5F;
                    if (group == 0U) {
                        std::vector<float> luma_samples;
                        std::vector<float> luma_gradients;
                        luma_samples.reserve(tile_width * tile_height);
                        luma_gradients.reserve(tile_width * tile_height * 2U);
                        for (std::uint32_t y = y0; y < y1; ++y) {
                            for (std::uint32_t x = x0; x < x1; ++x) {
                                const float v = stable_pair(group, x, y).first;
                                luma_samples.push_back(v);
                                if (x + 1U < x1) luma_gradients.push_back(std::abs(
                                    v - stable_pair(group, x + 1U, y).first));
                                if (y + 1U < y1) luma_gradients.push_back(std::abs(
                                    v - stable_pair(group, x, y + 1U).first));
                            }
                        }
                        auto robust_tail = [](std::vector<float>& values,
                                              std::size_t minimum_take,
                                              std::size_t divisor) {
                            if (values.empty()) return 0.0F;
                            std::sort(values.begin(), values.end(), std::greater<float>());
                            const auto take = std::min<std::size_t>(
                                values.size(),
                                std::max<std::size_t>(minimum_take, values.size() / divisor));
                            double sum = 0.0;
                            for (std::size_t i = 0; i < take; ++i) sum += values[i];
                            return static_cast<float>(sum / static_cast<double>(take));
                        };
                        const float tail_contrast = robust_tail(luma_samples, 12U, 10U);
                        const float tail_gradient = robust_tail(luma_gradients, 16U, 10U);
                        const float contrast_unit = std::clamp(
                            tail_contrast / (0.10F + tail_contrast), 0.0F, 0.999999F);
                        const float edge_unit = std::clamp(
                            tail_gradient / (0.075F + tail_gradient), 0.0F, 0.999999F);
                        early_vision_telemetry_.scan_luma_tail_contrast.push_back(contrast_unit);
                        early_vision_telemetry_.scan_luma_tail_gradient.push_back(edge_unit);
                        const auto cb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(contrast_unit * 4.0F));
                        const auto eb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(edge_unit * 4.0F));
                        feature_y_unit = contrast_unit;
                        feature_x_unit = edge_unit;
                        feature_bin = cb * 4U + eb;
                    } else {
                        const auto tb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(texture_unit * 4.0F));
                        const float pu = std::clamp((polarity + 1.0F) * 0.5F, 0.0F, 0.999999F);
                        const auto pb = std::min<std::uint32_t>(3U,
                            static_cast<std::uint32_t>(pu * 4.0F));
                        feature_y_unit = texture_unit;
                        feature_x_unit = pu;
                        feature_bin = tb * 4U + pb;
                    }

                    const float bx = std::clamp(
                        static_cast<float>(right - left) /
                            std::max(0.025F, static_cast<float>(left + right) + 0.025F),
                        -1.0F, 1.0F);
                    const float by = std::clamp(
                        static_cast<float>(bottom - top) /
                            std::max(0.025F, static_cast<float>(top + bottom) + 0.025F),
                        -1.0F, 1.0F);
                    const float balance_x_unit = std::clamp((bx + 1.0F) * 0.5F, 0.0F, 0.999999F);
                    const float balance_y_unit = std::clamp((by + 1.0F) * 0.5F, 0.0F, 0.999999F);
                    const auto balance_x_bin = std::min<std::uint32_t>(3U,
                        static_cast<std::uint32_t>(balance_x_unit * 4.0F));
                    const auto balance_y_bin = std::min<std::uint32_t>(3U,
                        static_cast<std::uint32_t>(balance_y_unit * 4.0F));
                    const auto balance_bin = balance_y_bin * 4U + balance_x_bin;

                    auto recruit_metric = [&](std::uint32_t metric,
                                              std::uint32_t bin,
                                              float y_unit,
                                              float x_unit) {
                        const int fy = static_cast<int>(bin / 4U);
                        const int fx = static_cast<int>(bin % 4U);
                        const int nx = tuned_neighbour(x_unit, fx);
                        const int ny = tuned_neighbour(y_unit, fy);
                        const std::array<std::uint32_t,3> tuned_bins{
                            static_cast<std::uint32_t>(fy * 4 + fx),
                            static_cast<std::uint32_t>(fy * 4 + nx),
                            static_cast<std::uint32_t>(ny * 4 + fx)};
                        for (std::size_t k = 0; k < tuned_bins.size(); ++k) {
                            const auto cell = code_neuron(group, tile, metric, tuned_bins[k]);
                            early_vision_telemetry_.scan_cue_cells.push_back(cell);
                            stimulate(cell, k == 0U ? 12.0F : 7.0F);
                        }
                    };

                    recruit_metric(0U, feature_bin, feature_y_unit, feature_x_unit);
                    recruit_metric(1U, balance_bin, balance_y_unit, balance_x_unit);
                    early_vision_telemetry_.scan_retained_energy +=
                        texture + mean_mag + 0.35F * std::abs(polarity) +
                        0.45F * (std::abs(bx) + std::abs(by));
                }
            }
        }
        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
                  early_vision_telemetry_.scan_cue_cells.end());
        early_vision_telemetry_.scan_cue_cells.erase(
            std::unique(early_vision_telemetry_.scan_cue_cells.begin(),
                        early_vision_telemetry_.scan_cue_cells.end()),
            early_vision_telemetry_.scan_cue_cells.end());
    }

'''

s = s[:start] + block + s[end:]
p.write_text(s)

# 6144 coding neurons are sufficient; the old 12x12 experiment requested 6912.
p = Path('tests/active_vision.cpp')
s = p.read_text()
s = s.replace("256'912U", "256'144U")
s = s.replace('luma_contrast.size() == 144U', 'luma_contrast.size() == 64U')
s = s.replace('luma_gradient.size() == 144U', 'luma_gradient.size() == 64U')
# The hierarchical code has 384 metric slots x three tuning cells.
s = s.replace("assert(t.scan_cue_cells.size() > 900U && t.scan_cue_cells.size() <= 1'296U);",
              "assert(t.scan_cue_cells.size() == 1'152U);")
s = s.replace("assert(a.cue.size() > 900U && a.cue.size() <= 1'296U);",
              "assert(a.cue.size() == 1'152U);")
p.write_text(s)
