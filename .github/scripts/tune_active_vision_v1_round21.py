from pathlib import Path

# Round 21: raise trans-saccadic spatial acuity from 8x8 to 12x12 world tiles.
# The append-only code stage grows from 3072 to 6912 neurons. Each low-level
# feature recruits exactly three overlapping tuning cells: the best bin plus
# one adjacent bin along each continuous feature axis. This keeps the full cue
# under the developed 1536-cell episodic limit while preserving smooth local
# similarity. No face/object/identity semantics are introduced.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''    constexpr std::uint32_t tile_cols = 8U;\n    constexpr std::uint32_t tile_rows = 8U;\n'''
new = '''    constexpr std::uint32_t tile_cols = 12U;\n    constexpr std::uint32_t tile_rows = 12U;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'tile_cols = 12U' not in s:
    raise SystemExit('round21 tile-grid anchor missing')
s = s.replace('// 3072\n', '// 6912\n', 1)

# Carry the continuous location inside each 4x4 feature lattice so the two
# neighbouring tuning cells are chosen toward the actual measurement rather
# than with a fixed arbitrary direction.
old = '''                    std::uint32_t bin = 0U;\n                    if (group == 0U) {\n'''
new = '''                    std::uint32_t bin = 0U;\n                    float tuning_y_unit = 0.5F;\n                    float tuning_x_unit = 0.5F;\n                    if (group == 0U) {\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'float tuning_y_unit' not in s:
    raise SystemExit('round21 tuning-unit anchor missing')

old = '''                        const auto cb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(contrast_unit * 4.0F));\n                        const auto eb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(edge_unit * 4.0F));\n                        bin = cb * 4U + eb;\n'''
new = '''                        const auto cb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(contrast_unit * 4.0F));\n                        const auto eb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(edge_unit * 4.0F));\n                        tuning_y_unit = contrast_unit;\n                        tuning_x_unit = edge_unit;\n                        bin = cb * 4U + eb;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'tuning_y_unit = contrast_unit' not in s:
    raise SystemExit('round21 luminance tuning anchor missing')

old = '''                        const auto tb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(texture_unit * 4.0F));\n                        const float pu = std::clamp((polarity + 1.0F) * 0.5F, 0.0F, 0.999999F);\n                        const auto pb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(pu * 4.0F));\n                        bin = tb * 4U + pb;\n'''
new = '''                        const auto tb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(texture_unit * 4.0F));\n                        const float pu = std::clamp((polarity + 1.0F) * 0.5F, 0.0F, 0.999999F);\n                        const auto pb = std::min<std::uint32_t>(3U,\n                            static_cast<std::uint32_t>(pu * 4.0F));\n                        tuning_y_unit = texture_unit;\n                        tuning_x_unit = pu;\n                        bin = tb * 4U + pb;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'tuning_y_unit = texture_unit' not in s:
    raise SystemExit('round21 chromatic tuning anchor missing')

old = '''                    // Overlapping local tuning population on the 4x4\n                    // feature lattice. The centre is strongest; immediately\n                    // neighbouring tunings are co-recruited more weakly.\n                    const auto feature_y = static_cast<int>(bin / 4U);\n                    const auto feature_x = static_cast<int>(bin % 4U);\n                    static constexpr std::array<std::array<int,2>,5> tuning_offsets{{\n                        {{0,0}}, {{-1,0}}, {{1,0}}, {{0,-1}}, {{0,1}}\n                    }};\n                    for (std::size_t k = 0; k < tuning_offsets.size(); ++k) {\n                        const int fx = feature_x + tuning_offsets[k][0];\n                        const int fy = feature_y + tuning_offsets[k][1];\n                        if (fx < 0 || fy < 0 || fx >= 4 || fy >= 4) continue;\n                        const auto tuned_bin = static_cast<std::uint32_t>(fy * 4 + fx);\n                        const auto cell = code_neuron(group, tile, tuned_bin);\n                        early_vision_telemetry_.scan_cue_cells.push_back(cell);\n                        stimulate(cell, k == 0U ? 12.0F : 7.0F);\n                    }\n'''
new = '''                    // Three-cell overlapping tuning population: centre plus\n                    // one neighbour along each continuous feature axis. The\n                    // neighbour points toward the fractional position within\n                    // the winning bin; boundary bins fall back inward.\n                    const int feature_y = static_cast<int>(bin / 4U);\n                    const int feature_x = static_cast<int>(bin % 4U);\n                    auto neighbour = [](float unit, int base) {\n                        const float scaled = std::clamp(unit, 0.0F, 0.999999F) * 4.0F;\n                        const float fraction = scaled - std::floor(scaled);\n                        int step = fraction >= 0.5F ? 1 : -1;\n                        if (base + step < 0 || base + step >= 4) step = -step;\n                        return std::clamp(base + step, 0, 3);\n                    };\n                    const int nx = neighbour(tuning_x_unit, feature_x);\n                    const int ny = neighbour(tuning_y_unit, feature_y);\n                    const std::array<std::uint32_t,3> tuned_bins{\n                        static_cast<std::uint32_t>(feature_y * 4 + feature_x),\n                        static_cast<std::uint32_t>(feature_y * 4 + nx),\n                        static_cast<std::uint32_t>(ny * 4 + feature_x)\n                    };\n                    for (std::size_t k = 0; k < tuned_bins.size(); ++k) {\n                        const auto cell = code_neuron(group, tile, tuned_bins[k]);\n                        early_vision_telemetry_.scan_cue_cells.push_back(cell);\n                        stimulate(cell, k == 0U ? 12.0F : 7.0F);\n                    }\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Three-cell overlapping tuning population' not in s:
    raise SystemExit('round21 population anchor missing')
p.write_text(s)

# The new code stage needs 6912 append-only neurons after the existing 250k
# life-compatible cortex. It does not renumber any old cell or motor channel.
p = Path('tests/active_vision.cpp')
s = p.read_text()
s = s.replace("    b.grow_to(253'072U);\n", "    b.grow_to(256'912U);\n")
s = s.replace("    for (const auto n : t.scan_cue_cells) assert(n >= 250'000U && n < 253'072U);\n",
              "    for (const auto n : t.scan_cue_cells) assert(n >= 250'000U && n < 256'912U);\n")
s = s.replace("    assert(t.scan_cue_cells.size() > 192U && t.scan_cue_cells.size() <= 960U);\n",
              "    assert(t.scan_cue_cells.size() > 900U && t.scan_cue_cells.size() <= 1'296U);\n")
s = s.replace("    assert(a.cue.size() > 192U && a.cue.size() <= 960U);\n",
              "    assert(a.cue.size() > 900U && a.cue.size() <= 1'296U);\n")
s = s.replace("    reset.grow_to(253'072U);\n", "    reset.grow_to(256'912U);\n")
p.write_text(s)
