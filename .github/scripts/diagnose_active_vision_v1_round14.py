from pathlib import Path

# Round 14: diagnostic only. Expose the two generic luminance features used by
# round13 before population quantization, then compare fixation-order drift with
# colour and grayscale near-twin deltas. No values feed back into Shisei.

h = Path('include/shisei/brain.hpp')
s = h.read_text()
if 'scan_luma_tail_contrast' not in s:
    anchor = '''    float scan_retained_energy = 0.0F;\n    bool visual_recall_hit = false;\n'''
    repl = '''    float scan_retained_energy = 0.0F;\n    // Developer-only pre-quantization Active Vision diagnostics. One value per\n    // 8x8 world tile; never checkpointed and never fed back into the brain.\n    std::vector<float> scan_luma_tail_contrast;\n    std::vector<float> scan_luma_tail_gradient;\n    bool visual_recall_hit = false;\n'''
    if anchor not in s: raise SystemExit('round14 telemetry header anchor missing')
    s = s.replace(anchor, repl, 1)
    h.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
if 'scan_luma_tail_contrast.reserve(64U)' not in s:
    anchor = '''    early_vision_telemetry_.scan_cue_cells.reserve(192U);\n'''
    repl = '''    early_vision_telemetry_.scan_cue_cells.reserve(192U);\n    early_vision_telemetry_.scan_luma_tail_contrast.clear();\n    early_vision_telemetry_.scan_luma_tail_gradient.clear();\n    early_vision_telemetry_.scan_luma_tail_contrast.reserve(64U);\n    early_vision_telemetry_.scan_luma_tail_gradient.reserve(64U);\n'''
    if anchor not in s: raise SystemExit('round14 telemetry reset anchor missing')
    s = s.replace(anchor, repl, 1)

if 'scan_luma_tail_contrast.push_back(contrast_unit)' not in s:
    anchor = '''                        const auto cb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(contrast_unit * 4.0F));\n'''
    repl = '''                        early_vision_telemetry_.scan_luma_tail_contrast.push_back(contrast_unit);\n                        early_vision_telemetry_.scan_luma_tail_gradient.push_back(edge_unit);\n                        const auto cb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(contrast_unit * 4.0F));\n'''
    if anchor not in s: raise SystemExit('round14 luma feature anchor missing')
    s = s.replace(anchor, repl, 1)
p.write_text(s)

t = Path('tests/active_vision.cpp')
s = t.read_text()
if 'luma_contrast;' not in s:
    anchor = '''    std::size_t cue_trace = 0;\n};\n'''
    repl = '''    std::size_t cue_trace = 0;\n    std::vector<float> luma_contrast;\n    std::vector<float> luma_gradient;\n};\n'''
    if anchor not in s: raise SystemExit('round14 ScanResult anchor missing')
    s = s.replace(anchor, repl, 1)

    anchor = '''    return {t.scan_cue_cells, t.scan_fixations, t.scan_retained_energy, e.cue_trace.size()};\n'''
    repl = '''    return {t.scan_cue_cells, t.scan_fixations, t.scan_retained_energy, e.cue_trace.size(),\n            t.scan_luma_tail_contrast, t.scan_luma_tail_gradient};\n'''
    if anchor not in s: raise SystemExit('round14 ScanResult return anchor missing')
    s = s.replace(anchor, repl, 1)

if 'prequant_luma feature=' not in s:
    anchor = '''    const float gray_near_twin_overlap = dice(a.cue, gray_near.cue);\n\n'''
    insert = anchor + r'''    assert(a.luma_contrast.size() == 64U && a.luma_gradient.size() == 64U);
    assert(reordered.luma_contrast.size() == 64U && reordered.luma_gradient.size() == 64U);
    assert(near.luma_contrast.size() == 64U && near.luma_gradient.size() == 64U);
    assert(gray_near.luma_contrast.size() == 64U && gray_near.luma_gradient.size() == 64U);

    auto prequant_stats = [](const std::vector<float>& base,
                             const std::vector<float>& reorder,
                             const std::vector<float>& color,
                             const std::vector<float>& gray,
                             const char* name) {
        double reorder_sum = 0.0, color_sum = 0.0, gray_sum = 0.0;
        float reorder_max = 0.0F, color_max = 0.0F, gray_max = 0.0F;
        std::array<std::uint32_t,4> reorder_counts{}, color_counts{}, gray_counts{};
        constexpr std::array<float,4> thresholds{0.005F, 0.010F, 0.020F, 0.040F};
        for (std::size_t i = 0; i < base.size(); ++i) {
            const float rd = std::abs(base[i] - reorder[i]);
            const float cd = std::abs(base[i] - color[i]);
            const float gd = std::abs(base[i] - gray[i]);
            reorder_sum += rd; color_sum += cd; gray_sum += gd;
            reorder_max = std::max(reorder_max, rd);
            color_max = std::max(color_max, cd);
            gray_max = std::max(gray_max, gd);
            for (std::size_t k = 0; k < thresholds.size(); ++k) {
                if (rd >= thresholds[k]) ++reorder_counts[k];
                if (cd >= thresholds[k]) ++color_counts[k];
                if (gd >= thresholds[k]) ++gray_counts[k];
            }
        }
        std::cout << "prequant_luma feature=" << name
                  << " reorder_mean=" << reorder_sum / base.size()
                  << " color_mean=" << color_sum / base.size()
                  << " gray_mean=" << gray_sum / base.size()
                  << " reorder_max=" << reorder_max
                  << " color_max=" << color_max
                  << " gray_max=" << gray_max << '\n';
        for (std::size_t k = 0; k < thresholds.size(); ++k) {
            std::cout << "prequant_threshold feature=" << name
                      << " t=" << thresholds[k]
                      << " reorder=" << reorder_counts[k]
                      << " color=" << color_counts[k]
                      << " gray=" << gray_counts[k] << '\n';
        }
    };
    prequant_stats(a.luma_contrast, reordered.luma_contrast,
                   near.luma_contrast, gray_near.luma_contrast, "contrast");
    prequant_stats(a.luma_gradient, reordered.luma_gradient,
                   near.luma_gradient, gray_near.luma_gradient, "gradient");

'''
    if anchor not in s: raise SystemExit('round14 prequant test anchor missing')
    s = s.replace(anchor, insert, 1)

t.write_text(s)
