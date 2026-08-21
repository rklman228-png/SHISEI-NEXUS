from pathlib import Path

# Round 33: make the compact complex stage pool one 2x2 simple-cell block per
# 24x24 complex cell, instead of projecting every simple spike into an extra
# 3x3 complex neighbourhood. The 48->24 reduction itself already supplies
# local phase/position tolerance (four neighbouring simple positions converge
# on one complex position); the second 3x3 dilation was redundant and erased
# fine spatial differences. Anatomy and neuron indices remain unchanged.

p = Path('src/brain_core.cpp')
s = p.read_text()
old = '''    // Neighbouring simple cells of the same orientation converge on overlapping\n    // complex-cell pools. The shared branch creates limited position tolerance\n    // while preserving orientation and local spatial structure.\n    for (int oy = -1; oy <= 1; ++oy) {\n        for (int ox = -1; ox <= 1; ++ox) {\n            const int tx = cx + ox;\n            const int ty = cy + oy;\n            if (tx < 0 || ty < 0 || tx >= static_cast<int>(kComplexSide) ||\n                ty >= static_cast<int>(kComplexSide)) continue;\n            const auto target = complex_begin(cfg_) + ori * kComplexPlane +\n                static_cast<std::uint32_t>(ty) * kComplexSide + static_cast<std::uint32_t>(tx);\n            const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>((ori * 7U) % cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += (ox == 0 && oy == 0) ? 0.62F : 0.30F;\n            activate(target);\n        }\n    }\n'''
new = '''    // The 48x48 -> 24x24 reduction already pools a local 2x2 group of\n    // same-orientation simple cells into one complex cell. That is the compact\n    // model's phase/position tolerance. Do not dilate each event into another\n    // 3x3 complex neighbourhood: that second pooling stage destroys fine\n    // retinotopic differences in dense scenes.\n    const auto target = complex_begin(cfg_) + ori * kComplexPlane +\n        static_cast<std::uint32_t>(cy) * kComplexSide + static_cast<std::uint32_t>(cx);\n    const auto base = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n    const auto branch = static_cast<std::uint16_t>((ori * 7U) % cfg_.dendrites_per_neuron);\n    dendrite_v_[base + branch] += 0.62F;\n    activate(target);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Do not dilate each event into another' not in s:
    raise SystemExit('round33 complex pooling anchor missing')
p.write_text(s)
