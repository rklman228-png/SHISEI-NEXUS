from pathlib import Path

# Round 29: keep round28's gaze-history-invariant retinal structural pathway,
# but restore low-level sensitivity to small chromatic detail in the existing
# early visual cortex without moving any anatomical ranges. Human V1 keeps
# luminance/orientation columns and chromatic blobs interdigitated rather than
# collapsing all opponent channels onto an identical retinotopic target. With
# the compact fixed-size early cortex used here, represent that interdigitation
# as a one-cell retinotopic phase offset for the four chromatic opponent
# pathways only. Luminance ON/OFF remain bit-for-bit on the old map, so line,
# motion and stereo geometry are untouched; the grown detail cortex still sees
# the original afferent before this projection. No object/identity labels or
# task-specific scene knowledge are introduced.

p = Path('src/brain_core.cpp')
s = p.read_text()
old = '''        const auto target = simple_begin(cfg_) + ori * kV1Plane + cell;\n        const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n'''
new = '''        int mapped_x = x;\n        int mapped_y = y;\n        // Interdigitate RG/BY opponent blobs with the luminance orientation\n        // map while preserving local topology and the existing neuron ranges.\n        // Opponent signs occupy opposite one-cell phases; clipping only affects\n        // the outermost retinal row/column.\n        if (channel == 2U) mapped_x = std::max(0, x - 1);       // RG ON\n        else if (channel == 3U) mapped_x = std::min(\n            static_cast<int>(VisionSystem::kHighResGanglionSide) - 1, x + 1); // RG OFF\n        else if (channel == 4U) mapped_y = std::max(0, y - 1);  // BY ON\n        else if (channel == 5U) mapped_y = std::min(\n            static_cast<int>(VisionSystem::kHighResGanglionSide) - 1, y + 1); // BY OFF\n        const auto mapped_cell = static_cast<std::uint32_t>(mapped_y) *\n            VisionSystem::kHighResGanglionSide + static_cast<std::uint32_t>(mapped_x);\n        const auto target = simple_begin(cfg_) + ori * kV1Plane + mapped_cell;\n        const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Interdigitate RG/BY opponent blobs' not in s:
    raise SystemExit('round29 simple-cell chromatic interdigitation anchor missing')
p.write_text(s)
