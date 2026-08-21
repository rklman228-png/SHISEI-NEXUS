from pathlib import Path

p = Path('src/brain_core.cpp')
s = p.read_text()

old = '''    for (const auto& ev : events) {\n        if (ev.target >= cfg_.neurons) continue;\n        const auto branch = static_cast<std::uint16_t>(ev.compartment % cfg_.dendrites_per_neuron);\n'''
new = '''    for (const auto& ev : events) {\n        if (ev.target >= cfg_.neurons) continue;\n        // The append-only early detail cortex has explicit retinal/binocular/\n        // remapping anatomy. Random birth-graph edges are allowed to carry its\n        // output into generic cortex, but they must not inject arbitrary noise\n        // back into the retinotopic sheet. Learned feedback can be added later\n        // as its own structured pathway.\n        if (is_visual_detail_neuron(ev.target)) continue;\n        const auto branch = static_cast<std::uint16_t>(ev.compartment % cfg_.dendrites_per_neuron);\n'''
if old not in s: raise SystemExit('due-event detail gate anchor missing')
s = s.replace(old, new, 1)

old = '''    calcium_[neuron] = std::min(4.0F, calcium_[neuron] + 0.18F);\n    adaptation_[neuron] += 1.4F;\n'''
new = '''    if (is_visual_detail_neuron(neuron)) {\n        // Retina already performs strong adaptation. Keep only mild cortical\n        // accommodation here so repeated fixations do not turn the same fine\n        // structure into a different code purely through generic dynamics.\n        calcium_[neuron] = std::min(2.0F, calcium_[neuron] + 0.07F);\n        adaptation_[neuron] += 0.32F;\n    } else {\n        calcium_[neuron] = std::min(4.0F, calcium_[neuron] + 0.18F);\n        adaptation_[neuron] += 1.4F;\n    }\n'''
if old not in s: raise SystemExit('detail adaptation anchor missing')
s = s.replace(old, new, 1)

old = '''        if (!sleeping_ && !population_busy && calcium_[neuron] > 0.06F &&\n            ((clock_.now_ms() + neuron) % 11U) == 0U) {\n'''
new = '''        if (!sleeping_ && !population_busy && !is_visual_detail_neuron(neuron) &&\n            calcium_[neuron] > 0.06F && ((clock_.now_ms() + neuron) % 11U) == 0U) {\n'''
if old not in s: raise SystemExit('detail rebound anchor missing')
s = s.replace(old, new, 1)

old = '''        const float working_bias = sleeping_ ? 0.0F : std::min(0.45F, calcium_[neuron] * 0.12F);\n'''
new = '''        const float working_bias = (sleeping_ || is_visual_detail_neuron(neuron))\n            ? 0.0F : std::min(0.45F, calcium_[neuron] * 0.12F);\n'''
if old not in s: raise SystemExit('detail working-bias anchor missing')
s = s.replace(old, new, 1)

old = '''        bool still_active = std::abs(soma_v_[neuron] + 65.0F) > 0.05F ||\n                            (!sleeping_ && calcium_[neuron] > 0.015F);\n'''
new = '''        bool still_active = std::abs(soma_v_[neuron] + 65.0F) > 0.05F ||\n                            (!sleeping_ && !is_visual_detail_neuron(neuron) &&\n                             calcium_[neuron] > 0.015F);\n'''
if old not in s: raise SystemExit('detail active-tail anchor missing')
s = s.replace(old, new, 1)

p.write_text(s)
