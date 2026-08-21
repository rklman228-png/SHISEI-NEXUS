from pathlib import Path

# Round 20: remove the old 192-cell episodic bottleneck after developmental
# growth and replace one-hot visual feature bins with overlapping local tuning
# populations. Existing episodes are never rewritten; only future record/recall
# can use the larger capacity. No semantic/object/identity labels are introduced.

# 1) Episodic memory can expand its future cue/engram capacity without touching
# already stored episodes.
p = Path('include/shisei/memory.hpp')
s = p.read_text()
if 'expand_engram_limit' not in s:
    anchor = '''    [[nodiscard]] const std::vector<Episode>& episodes() const noexcept { return episodes_; }\n    void restore(std::vector<Episode> episodes) { episodes_ = std::move(episodes); }\n'''
    repl = '''    [[nodiscard]] const std::vector<Episode>& episodes() const noexcept { return episodes_; }\n    [[nodiscard]] std::uint16_t max_engram() const noexcept { return max_engram_; }\n    void expand_engram_limit(std::uint16_t limit) noexcept {\n        max_engram_ = std::max(max_engram_, std::max<std::uint16_t>(8U, limit));\n    }\n    void restore(std::vector<Episode> episodes) { episodes_ = std::move(episodes); }\n'''
    if anchor not in s: raise SystemExit('round20 memory interface anchor missing')
    s = s.replace(anchor, repl, 1)
    p.write_text(s)

# 2) Developmental growth scales episodic binding bandwidth. A 100k newborn
# keeps the historical limit; a grown ~250k brain reaches the 1536-cell ceiling.
# The value is stored in BrainConfig on the next checkpoint, so reload is exact.
p = Path('src/brain_core.cpp')
s = p.read_text()
if 'kDevelopedEngramCeiling' not in s:
    old = '''    BrainConfig next = cfg_;\n    next.neurons = target_neurons;\n    const std::uint64_t seed = maintenance_rng_.next() ^\n'''
    new = '''    BrainConfig next = cfg_;\n    next.neurons = target_neurons;\n    constexpr std::uint32_t kDevelopedEngramCeiling = 1536U;\n    const auto developmental_engram = std::min<std::uint32_t>(\n        kDevelopedEngramCeiling,\n        std::max<std::uint32_t>(cfg_.memory_engram_neurons, target_neurons / 160U));\n    next.memory_engram_neurons = static_cast<std::uint16_t>(developmental_engram);\n    const std::uint64_t seed = maintenance_rng_.next() ^\n'''
    if old not in s: raise SystemExit('round20 growth config anchor missing')
    s = s.replace(old, new, 1)

    old = '''    network_.grow_to(next, seed);\n    cfg_ = next;\n\n    soma_v_.resize(cfg_.neurons, -65.0F);\n'''
    new = '''    network_.grow_to(next, seed);\n    cfg_ = next;\n    memory_.expand_engram_limit(cfg_.memory_engram_neurons);\n\n    soma_v_.resize(cfg_.neurons, -65.0F);\n'''
    if old not in s: raise SystemExit('round20 growth memory anchor missing')
    s = s.replace(old, new, 1)
    p.write_text(s)

# 3) Each 4x4 low-level feature lattice now recruits the best-tuned cell plus
# its direct neighbours. Adjacent physical measurements therefore share cells,
# while larger changes progressively diverge. This fixes the old pathology in
# which a one-bin move was as unrelated as a many-bin move.
p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
if 'overlapping local tuning population' not in s:
    old = '''                    const auto cell = code_neuron(group, tile, bin);\n                    early_vision_telemetry_.scan_cue_cells.push_back(cell);\n                    early_vision_telemetry_.scan_retained_energy +=\n                        texture + mean_mag + 0.35F * std::abs(polarity);\n                    stimulate(cell, 12.0F);\n'''
    new = '''                    // Overlapping local tuning population on the 4x4\n                    // feature lattice. The centre is strongest; immediately\n                    // neighbouring tunings are co-recruited more weakly.\n                    const auto feature_y = static_cast<int>(bin / 4U);\n                    const auto feature_x = static_cast<int>(bin % 4U);\n                    static constexpr std::array<std::array<int,2>,5> tuning_offsets{{\n                        {{0,0}}, {{-1,0}}, {{1,0}}, {{0,-1}}, {{0,1}}\n                    }};\n                    for (std::size_t k = 0; k < tuning_offsets.size(); ++k) {\n                        const int fx = feature_x + tuning_offsets[k][0];\n                        const int fy = feature_y + tuning_offsets[k][1];\n                        if (fx < 0 || fy < 0 || fx >= 4 || fy >= 4) continue;\n                        const auto tuned_bin = static_cast<std::uint32_t>(fy * 4 + fx);\n                        const auto cell = code_neuron(group, tile, tuned_bin);\n                        early_vision_telemetry_.scan_cue_cells.push_back(cell);\n                        stimulate(cell, k == 0U ? 12.0F : 7.0F);\n                    }\n                    early_vision_telemetry_.scan_retained_energy +=\n                        texture + mean_mag + 0.35F * std::abs(polarity);\n'''
    if old not in s: raise SystemExit('round20 one-hot population anchor missing')
    s = s.replace(old, new, 1)
    old = '''        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n                  early_vision_telemetry_.scan_cue_cells.end());\n    }\n'''
    new = '''        std::sort(early_vision_telemetry_.scan_cue_cells.begin(),\n                  early_vision_telemetry_.scan_cue_cells.end());\n        early_vision_telemetry_.scan_cue_cells.erase(\n            std::unique(early_vision_telemetry_.scan_cue_cells.begin(),\n                        early_vision_telemetry_.scan_cue_cells.end()),\n            early_vision_telemetry_.scan_cue_cells.end());\n    }\n'''
    if old not in s: raise SystemExit('round20 cue sort anchor missing')
    s = s.replace(old, new, 1)
    p.write_text(s)

# 4) Validation now requires the grown memory to retain the whole distributed
# cue instead of silently canonicalizing it back to 192 cells.
p = Path('tests/active_vision.cpp')
s = p.read_text()
s = s.replace('''    assert(t.scan_cue_cells.size() == 192U);\n''',
              '''    assert(t.scan_cue_cells.size() > 192U && t.scan_cue_cells.size() <= 960U);\n    assert(b.config().memory_engram_neurons >= t.scan_cue_cells.size());\n''')
s = s.replace('''    assert(a.cue.size() <= 192U);\n''',
              '''    assert(a.cue.size() > 192U && a.cue.size() <= 960U);\n''')
p.write_text(s)
