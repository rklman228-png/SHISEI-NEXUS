from pathlib import Path

# Round 7: append-only low-level population code for stable trans-saccadic
# visual structure. The code begins only in a growth stage that starts at or
# above 250k neurons, so the canonical 250k checkpoint is never repurposed.
# No face/object/identity/landmark/task label is encoded.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

start_markers = [
    '    // Local-structure trans-saccadic cue. Absolute retinal gain changes with\n',
    '    // Trans-saccadic stability cue. A stable scene/object representation uses\n',
]
end_marker = '''    std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n              early_vision_telemetry_.scan_cue_cells.end());\n'''
start = -1
for marker in start_markers:
    start = s.find(marker)
    if start >= 0:
        break
end = s.find(end_marker, start)
if start < 0 or end < 0:
    if 'Append-only trans-saccadic population code' not in s:
        raise SystemExit('round7 cue selection anchors missing')
else:
    end += len(end_marker)
    block = r'''    // Append-only trans-saccadic population code. A stable cue must carry
    // response magnitude as well as location: subtle visual differences often
    // change the strength of the same world-feature cells rather than swapping
    // their IDs. Each generic retinotopic tile therefore recruits one neuron
    // from each of two low-level population codes: normalized texture energy
    // and coarse spatial balance. No unit represents a face, object or identity.
    constexpr std::uint32_t stable_channels = 6U;
    constexpr std::uint32_t tile_cols = 4U;
    constexpr std::uint32_t tile_rows = 4U;
    constexpr std::uint32_t tile_count = tile_cols * tile_rows;
    constexpr std::uint32_t metrics_per_tile = 2U;
    constexpr std::uint32_t bins_per_metric = 16U;
    constexpr std::uint32_t code_cells =
        stable_channels * tile_count * metrics_per_tile * bins_per_metric; // 3072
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
        auto code_neuron = [&](std::uint32_t ch,
                               std::uint32_t tile,
                               std::uint32_t metric,
                               std::uint32_t bin) {
            const auto rel = (((ch * tile_count + tile) * metrics_per_tile + metric) *
                              bins_per_metric + bin);
            return code0 + rel;
        };

        for (std::uint32_t ch = 0; ch < stable_channels; ++ch) {
            const auto off = static_cast<std::size_t>(ch) * kWorldPlane;
            for (std::uint32_t ty = 0; ty < tile_rows; ++ty) {
                for (std::uint32_t tx = 0; tx < tile_cols; ++tx) {
                    const auto tile = ty * tile_cols + tx;
                    const auto x0 = tx * tile_width;
                    const auto y0 = ty * tile_height;
                    const auto x1 = (tx + 1U) * tile_width;
                    const auto y1 = (ty + 1U) * tile_height;

                    double sum = 0.0;
                    double sq = 0.0;
                    double grad = 0.0;
                    double left = 0.0, right = 0.0, top = 0.0, bottom = 0.0;
                    std::uint32_t n = 0U, grad_n = 0U;

                    auto stable_value = [&](std::uint32_t x, std::uint32_t y) {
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

                    for (std::uint32_t y = y0; y < y1; ++y) {
                        for (std::uint32_t x = x0; x < x1; ++x) {
                            const float v = stable_value(x, y);
                            sum += v;
                            sq += static_cast<double>(v) * v;
                            ++n;
                            if (x < x0 + tile_width / 2U) left += v; else right += v;
                            if (y < y0 + tile_height / 2U) top += v; else bottom += v;

                            if (x + 1U < x1) {
                                grad += std::abs(v - stable_value(x + 1U, y));
                                ++grad_n;
                            }
                            if (y + 1U < y1) {
                                grad += std::abs(v - stable_value(x, y + 1U));
                                ++grad_n;
                            }
                        }
                    }

                    const float mean = n > 0U
                        ? static_cast<float>(sum / static_cast<double>(n)) : 0.0F;
                    const float variance = n > 0U
                        ? std::max(0.0F, static_cast<float>(sq / static_cast<double>(n)) - mean * mean)
                        : 0.0F;
                    const float sigma = std::sqrt(variance);
                    const float grad_mean = grad_n > 0U
                        ? static_cast<float>(grad / static_cast<double>(grad_n)) : 0.0F;

                    // Metric 0: contrast/texture energy normalized by local gain.
                    const float texture = (0.62F * sigma + 0.38F * grad_mean) /
                                          (0.055F + mean);
                    const float texture_unit = std::clamp(
                        texture / (1.0F + texture), 0.0F, 0.999999F);
                    const auto texture_bin = static_cast<std::uint32_t>(
                        texture_unit * static_cast<float>(bins_per_metric));

                    // Metric 1: gain-invariant spatial balance. Horizontal and
                    // vertical activity each use four coarse bins, combined into
                    // a 4x4 population code. This captures where fine structure
                    // sits inside the tile without a semantic landmark detector.
                    const float total = static_cast<float>(left + right + top + bottom);
                    const float bx = std::clamp(
                        static_cast<float>(right - left) / (0.04F + 0.5F * total), -1.0F, 1.0F);
                    const float by = std::clamp(
                        static_cast<float>(bottom - top) / (0.04F + 0.5F * total), -1.0F, 1.0F);
                    const auto xb = std::min<std::uint32_t>(3U, static_cast<std::uint32_t>(
                        std::clamp((bx + 1.0F) * 0.5F, 0.0F, 0.999999F) * 4.0F));
                    const auto yb = std::min<std::uint32_t>(3U, static_cast<std::uint32_t>(
                        std::clamp((by + 1.0F) * 0.5F, 0.0F, 0.999999F) * 4.0F));
                    const auto balance_bin = yb * 4U + xb;

                    const auto texture_cell = code_neuron(ch, tile, 0U, texture_bin);
                    const auto balance_cell = code_neuron(ch, tile, 1U, balance_bin);
                    early_vision_telemetry_.scan_cue_cells.push_back(texture_cell);
                    early_vision_telemetry_.scan_cue_cells.push_back(balance_cell);
                    early_vision_telemetry_.scan_retained_energy += texture +
                        0.5F * (std::abs(bx) + std::abs(by));

                    // These are real appended cortical populations, not virtual
                    // memory labels. They receive ordinary dendritic drive and
                    // get the post-retinal settling ticks below, allowing local
                    // plasticity to bind them to later experience.
                    stimulate(texture_cell, 12.0F);
                    stimulate(balance_cell, 12.0F);
                }
            }
        }
        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),
                  early_vision_telemetry_.scan_cue_cells.end());
    }
'''
    s = s[:start] + block + s[end:]
    p.write_text(s)

# The test grows the append-only population layer as a separate stage after the
# already validated 250k anatomy. Existing cells are therefore never relabelled.
t = Path('tests/active_vision.cpp')
s = t.read_text()
s = s.replace("    b.grow_to(250'000U);\n    assert(b.visual_detail_cortex_enabled());\n",
              "    b.grow_to(250'000U);\n    b.grow_to(253'072U);\n    assert(b.visual_detail_cortex_enabled());\n", 1)
s = s.replace("    assert(t.scan_cue_cells.size() > 80U && t.scan_cue_cells.size() <= 192U);\n    for (const auto n : t.scan_cue_cells) assert(n >= 155'296U && n < 229'024U);\n",
              "    assert(t.scan_cue_cells.size() == 192U);\n    for (const auto n : t.scan_cue_cells) assert(n >= 250'000U && n < 253'072U);\n", 1)

# Old channel diagnostics assumed world-feature neuron IDs. Population-code IDs
# are already the measured cue, so retain only the direct same-vs-near metrics.
diag_start = s.find("    constexpr std::uint32_t world0 = 155'296U;\n")
diag_end_marker = '''              << " motion_near=" << dice(a_motion, n_motion) << '\\n';\n'''
if diag_start >= 0:
    diag_end = s.find(diag_end_marker, diag_start)
    if diag_end < 0:
        raise SystemExit('round7 diagnostic end anchor missing')
    diag_end += len(diag_end_marker)
    s = s[:diag_start] + s[diag_end:]

# The reset test also needs the append-only stage so it exercises the real path.
s = s.replace("    reset.grow_to(250'000U);\n    reset.set_gaze(0.36F, 0.40F);\n",
              "    reset.grow_to(250'000U);\n    reset.grow_to(253'072U);\n    reset.set_gaze(0.36F, 0.40F);\n", 1)
t.write_text(s)
