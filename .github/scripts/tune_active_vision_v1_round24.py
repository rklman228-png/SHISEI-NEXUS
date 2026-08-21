from pathlib import Path

# Round 24: keep round23's stable 8x8 support windows and add one luminance-only
# microstructure population based on the within-tile distribution of gradient
# energy. Fine grayscale detail changes local edge energy even when tile mean,
# colour and coarse mass balance barely move. The metric remains low-level and
# gain-normalized; there are no face/object/identity labels or landmarks.
#
# Reserve three metrics per group for a simple fixed append-only layout, but
# recruit metric 2 only for luminance. Cue size: (3 + 2 + 2) * 64 * 3 = 1344,
# below the developed 1536-cell episodic cue limit. Code stage: 9216 neurons.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

s = s.replace(
    '    constexpr std::uint32_t metrics_per_tile = 2U;\n',
    '    constexpr std::uint32_t metrics_per_tile = 3U;\n', 1)
s = s.replace(
    '        pair_groups * tile_count * metrics_per_tile * bins_per_metric; // 6144\n',
    '        pair_groups * tile_count * metrics_per_tile * bins_per_metric; // 9216\n', 1)
if 'metrics_per_tile = 3U' not in s or '// 9216' not in s:
    raise SystemExit('round24 metric-layout anchor missing')

old = '''                    double polarity_weighted = 0.0;\n                    double left = 0.0, right = 0.0, top = 0.0, bottom = 0.0;\n                    std::uint32_t n = 0U, grad_n = 0U;\n'''
new = '''                    double polarity_weighted = 0.0;\n                    double left = 0.0, right = 0.0, top = 0.0, bottom = 0.0;\n                    double edge_left = 0.0, edge_right = 0.0;\n                    double edge_top = 0.0, edge_bottom = 0.0;\n                    std::uint32_t n = 0U, grad_n = 0U;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'double edge_left' not in s:
    raise SystemExit('round24 edge accumulators anchor missing')

old = '''                            if (x + 1U < x1) {\n                                grad_sum += std::abs(mag - stable_pair(group, x + 1U, y).first);\n                                ++grad_n;\n                            }\n                            if (y + 1U < y1) {\n                                grad_sum += std::abs(mag - stable_pair(group, x, y + 1U).first);\n                                ++grad_n;\n                            }\n'''
new = '''                            if (x + 1U < x1) {\n                                const float g = std::abs(mag - stable_pair(group, x + 1U, y).first);\n                                grad_sum += g;\n                                if (x < x0 + tile_width / 2U) edge_left += g; else edge_right += g;\n                                if (y < y0 + tile_height / 2U) edge_top += g; else edge_bottom += g;\n                                ++grad_n;\n                            }\n                            if (y + 1U < y1) {\n                                const float g = std::abs(mag - stable_pair(group, x, y + 1U).first);\n                                grad_sum += g;\n                                if (x < x0 + tile_width / 2U) edge_left += g; else edge_right += g;\n                                if (y < y0 + tile_height / 2U) edge_top += g; else edge_bottom += g;\n                                ++grad_n;\n                            }\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'edge_left += g' not in s:
    raise SystemExit('round24 edge energy accumulation anchor missing')

old = '''                    recruit_metric(0U, feature_bin, feature_y_unit, feature_x_unit);\n                    recruit_metric(1U, balance_bin, balance_y_unit, balance_x_unit);\n                    early_vision_telemetry_.scan_retained_energy +=\n                        texture + mean_mag + 0.35F * std::abs(polarity) +\n                        0.45F * (std::abs(bx) + std::abs(by));\n'''
new = '''                    recruit_metric(0U, feature_bin, feature_y_unit, feature_x_unit);\n                    recruit_metric(1U, balance_bin, balance_y_unit, balance_x_unit);\n\n                    // Luminance-only sub-tile microstructure: normalize gradient\n                    // energy by its own total, so receptor gain cancels. A small\n                    // edge can move this population without requiring a noisy\n                    // smaller retinotopic support window.\n                    if (group == 0U) {\n                        const double edge_x_sum = edge_left + edge_right;\n                        const double edge_y_sum = edge_top + edge_bottom;\n                        const float ex = static_cast<float>(\n                            (edge_right - edge_left) / std::max(0.012, edge_x_sum + 0.012));\n                        const float ey = static_cast<float>(\n                            (edge_bottom - edge_top) / std::max(0.012, edge_y_sum + 0.012));\n                        const float edge_x_unit = std::clamp((ex + 1.0F) * 0.5F, 0.0F, 0.999999F);\n                        const float edge_y_unit = std::clamp((ey + 1.0F) * 0.5F, 0.0F, 0.999999F);\n                        const auto edge_x_bin = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(edge_x_unit * 4.0F));\n                        const auto edge_y_bin = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(edge_y_unit * 4.0F));\n                        recruit_metric(2U, edge_y_bin * 4U + edge_x_bin,\n                                       edge_y_unit, edge_x_unit);\n                        early_vision_telemetry_.scan_retained_energy +=\n                            0.55F * (std::abs(ex) + std::abs(ey));\n                    }\n                    early_vision_telemetry_.scan_retained_energy +=\n                        texture + mean_mag + 0.35F * std::abs(polarity) +\n                        0.45F * (std::abs(bx) + std::abs(by));\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Luminance-only sub-tile microstructure' not in s:
    raise SystemExit('round24 microstructure recruitment anchor missing')

p.write_text(s)

# Expand the disposable developed test brain only. Existing canonical neuron IDs
# are untouched; these are append-only coding cells for future experience.
t = Path('tests/active_vision.cpp')
s = t.read_text()
s = s.replace("256'144U", "259'216U")
s = s.replace("assert(t.scan_cue_cells.size() == 1'152U);",
              "assert(t.scan_cue_cells.size() == 1'344U);")
s = s.replace("assert(a.cue.size() == 1'152U);",
              "assert(a.cue.size() == 1'344U);")

# Add a stricter 3x3 grayscale micro-detail diagnostic. This is deliberately
# not a hard discrimination threshold on the first run; measured behavior sets
# the eventual regression bound rather than fitting a preselected number.
if 'micro_gray_near_twin_dice=' not in s:
    anchor = '''    const auto gray_near = scan(gray_twin, order_a);\n    const float same_order_invariant = dice(a.cue, reordered.cue);\n'''
    repl = '''    const auto gray_near = scan(gray_twin, order_a);\n    auto micro_gray_twin = base;\n    patch_gray(micro_gray_twin, 68, 76, 1, 18);\n    patch_gray(micro_gray_twin, 122, 78, 1, -19);\n    patch_gray(micro_gray_twin, 96, 103, 1, 17);\n    patch_gray(micro_gray_twin, 78, 128, 1, -18);\n    patch_gray(micro_gray_twin, 114, 130, 1, 19);\n    const auto micro_gray_near = scan(micro_gray_twin, order_a);\n    const float same_order_invariant = dice(a.cue, reordered.cue);\n'''
    if anchor not in s:
        raise SystemExit('round24 micro-gray scan anchor missing')
    s = s.replace(anchor, repl, 1)

    anchor2 = '''              << " gray_near_twin_dice=" << gray_near_twin_overlap << '\\n';\n'''
    repl2 = '''              << " gray_near_twin_dice=" << gray_near_twin_overlap\n              << " micro_gray_near_twin_dice=" << dice(a.cue, micro_gray_near.cue) << '\\n';\n'''
    if anchor2 not in s:
        raise SystemExit('round24 micro-gray print anchor missing')
    s = s.replace(anchor2, repl2, 1)

t.write_text(s)
