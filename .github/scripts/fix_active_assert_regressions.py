from pathlib import Path

# A real spontaneous motor command must recruit enough dendritic branches to
# become an actual motor spike. The old one-branch 22.0 stimulus registered an
# exploration attempt but often produced no action at all.
p = Path('src/brain_motor.cpp')
s = p.read_text()
old = '''    // Babbling is an action, not a desired symbol. A spontaneously selected\n    // actuator population is excited and only its actual neural activity may\n    // produce an output and therefore a learned reafferent inverse model.\n    for (auto n = first; n < last; ++n) stimulate(n, 22.0F);\n    motor_channel_command_until_ms_[chosen] = now + kMotorNoveltyCooldownMs;\n'''
new = '''    // Babbling is an action, not a desired symbol. Recruit several dendritic\n    // branches of the chosen actuator ensemble so an exploration is a real\n    // motor event rather than a subthreshold bookkeeping counter. No byte is\n    // privileged; every actuator population gets the same innate motor drive.\n    const auto exploration_branches = std::min<std::uint16_t>(3U, cfg_.dendrites_per_neuron);\n    for (auto n = first; n < last; ++n) {\n        const auto base = static_cast<std::size_t>(n) * cfg_.dendrites_per_neuron;\n        for (std::uint16_t k = 0; k < exploration_branches; ++k) {\n            const auto branch = static_cast<std::uint16_t>(\n                (n + static_cast<std::uint32_t>(k) * 7U) % cfg_.dendrites_per_neuron);\n            dendrite_v_[base + branch] += 1.35F;\n        }\n        activate(n);\n    }\n    motor_channel_command_until_ms_[chosen] = now + kMotorNoveltyCooldownMs;\n'''
if old not in s:
    raise SystemExit('motor exploration anchor missing')
p.write_text(s.replace(old, new, 1))

# Human Eye v3/v4 physiology uses 192x192 receptors. This regression test still
# encoded the old v2 96x96 target and only appeared green because NDEBUG disabled
# its assertions.
p = Path('tests/vision_state.cpp')
s = p.read_text()
s = s.replace('// expands it to 96x96 while preserving/interpolating physiological history.',
              '// is now migrated to the 192x192 receptor mosaic while preserving/interpolating physiological history.', 1)
s = s.replace('shisei::VisionSystem full(2048,2048);assert(full.receptor_side()==96);',
              'shisei::VisionSystem full(2048,2048);assert(full.receptor_side()==192);', 1)
s = s.replace('assert(full.adaptation().size()==2U*96U*96U);assert(full.previous_luminance().size()==2U*96U*96U);',
              'assert(full.adaptation().size()==2U*192U*192U);assert(full.previous_luminance().size()==2U*192U*192U);', 1)
p.write_text(s)

# Emit useful numbers before an assertion abort so tuning is data-driven.
p = Path('tests/early_visual_cortex.cpp')
s = p.read_text()
anchor = '''    assert(!ht.simple_cells.empty() && !vt.simple_cells.empty());\n    assert(!ht.complex_cells.empty() && !vt.complex_cells.empty());\n    // 0=horizontal, 2=vertical: low-level cortical preference follows geometry.\n'''
insert = '''    std::cerr<<"orientation_raw h=["<<ht.orientation_spikes[0]<<","<<ht.orientation_spikes[1]<<","<<ht.orientation_spikes[2]<<","<<ht.orientation_spikes[3]<<"] v=["<<vt.orientation_spikes[0]<<","<<vt.orientation_spikes[1]<<","<<vt.orientation_spikes[2]<<","<<vt.orientation_spikes[3]<<"] simple="<<ht.simple_cells.size()<<"/"<<vt.simple_cells.size()<<" complex="<<ht.complex_cells.size()<<"/"<<vt.complex_cells.size()<<std::endl;\n    assert(!ht.simple_cells.empty() && !vt.simple_cells.empty());\n    assert(!ht.complex_cells.empty() && !vt.complex_cells.empty());\n    // 0=horizontal, 2=vertical: low-level cortical preference follows geometry.\n'''
if anchor not in s:
    raise SystemExit('EVC diagnostic anchor missing')
p.write_text(s.replace(anchor, insert, 1))

# Keep round-2 anatomy in the already proven validator path.
exec(Path('.github/scripts/tune_early_visual_cortex_v1_round2.py').read_text(), globals())
