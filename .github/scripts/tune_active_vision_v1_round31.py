from pathlib import Path

# Round 31: stop the compact complex-cell stage from erasing local detail.
# The old projection let every firing simple cell drive every cell in a full
# 3x3 complex neighbourhood (8 neighbours at 0.30 each). Dense scenes therefore
# saturated nearly the same complex-cell set even when V1/simple populations
# differed substantially. Keep the same 24x24x4 anatomy and one-cell position
# tolerance, but use a compact Gaussian-like receptive field: strong centre,
# weaker axial neighbours, weak diagonals. This is generic low-level pooling;
# no scene/object/identity information is introduced.

p = Path('src/brain_core.cpp')
s = p.read_text()
old = '''            const auto target = complex_begin(cfg_) + ori * kComplexPlane +\n                static_cast<std::uint32_t>(ty) * kComplexSide + static_cast<std::uint32_t>(tx);\n            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>((ori * 7U) % cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += (ox == 0 && oy == 0) ? 0.62F : 0.30F;\n            activate(target);\n'''
new = '''            const auto target = complex_begin(cfg_) + ori * kComplexPlane +\n                static_cast<std::uint32_t>(ty) * kComplexSide + static_cast<std::uint32_t>(tx);\n            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>((ori * 7U) % cfg_.dendrites_per_neuron);\n            const bool centre = ox == 0 && oy == 0;\n            const bool axial = !centre && (ox == 0 || oy == 0);\n            const float pool_drive = centre ? 0.66F : (axial ? 0.20F : 0.10F);\n            dendrite_v_[base + branch] += pool_drive;\n            activate(target);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'const float pool_drive = centre ? 0.66F' not in s:
    raise SystemExit('round31 complex pooling anchor missing')
p.write_text(s)
