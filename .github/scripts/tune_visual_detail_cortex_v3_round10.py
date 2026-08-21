from pathlib import Path

p = Path('include/shisei/brain.hpp')
s = p.read_text()
old = '''    std::vector<float> visual_world_prediction_trend_;\n    std::vector<std::uint16_t> visual_world_prediction_observations_;\n'''
new = '''    std::vector<float> visual_world_prediction_trend_;\n    std::vector<float> visual_world_error_baseline_;\n    std::vector<std::uint16_t> visual_world_prediction_observations_;\n'''
if old not in s: raise SystemExit('visual error baseline state anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''        visual_world_prediction_trend_.clear();\n        visual_world_prediction_observations_.clear();\n'''
new = '''        visual_world_prediction_trend_.clear();\n        visual_world_error_baseline_.clear();\n        visual_world_prediction_observations_.clear();\n'''
if old not in s: raise SystemExit('visual error baseline clear anchor missing')
s = s.replace(old, new, 1)

old = '''    visual_world_prediction_trend_.assign(kWorldFeatureCells, 0.0F);\n    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);\n'''
new = '''    visual_world_prediction_trend_.assign(kWorldFeatureCells, 0.0F);\n    visual_world_error_baseline_.assign(kWorldPlane, 0.0F);\n    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);\n'''
if old not in s: raise SystemExit('visual error baseline assign anchor missing')
s = s.replace(old, new, 1)

old = '''    early_vision_telemetry_.prediction_error_energy = 0.0F;\n    early_vision_telemetry_.fine_prediction_error_energy = 0.0F;\n    early_vision_telemetry_.prediction_error_field = position_error;\n    if (had_prediction) {\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n            const float e = position_error[q];\n            early_vision_telemetry_.prediction_error_energy += e;\n            early_vision_telemetry_.fine_prediction_error_energy += position_fine_error[q];\n            if (e <= 0.24F) continue;\n            early_vision_telemetry_.mismatch_world_cells.push_back(q);\n            const auto target = error0 + q;\n            const auto db = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>(q % cfg_.dendrites_per_neuron);\n            dendrite_v_[db + branch] += 1.10F + 0.20F * std::min(2.0F, e);\n            activate(target);\n        }\n    }\n'''
new = '''    early_vision_telemetry_.prediction_error_energy = 0.0F;\n    early_vision_telemetry_.fine_prediction_error_energy = 0.0F;\n    early_vision_telemetry_.prediction_error_field = position_error;\n    if (had_prediction) {\n        const bool have_error_baseline = visual_world_error_baseline_.size() == kWorldPlane &&\n            std::any_of(visual_world_error_baseline_.begin(), visual_world_error_baseline_.end(),\n                        [](float v) { return v > 1.0e-6F; });\n\n        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n            const float e = position_error[q];\n            early_vision_telemetry_.prediction_error_energy += e;\n            early_vision_telemetry_.fine_prediction_error_energy += position_fine_error[q];\n\n            // Predictive coding has two levels here: feature prediction above,\n            // then habituation to its own repeatable residual. A retinal gain or\n            // adaptation artifact that repeats at the same retinotopic/world\n            // location becomes expected; a new local excess still recruits an\n            // error neuron. No object/task/identity information participates.\n            const float expected_error = have_error_baseline\n                ? visual_world_error_baseline_[q] : 0.0F;\n            const float innovation = have_error_baseline\n                ? std::max(0.0F, e - (1.08F * expected_error + 0.055F))\n                : e;\n            if (innovation <= 0.18F) continue;\n\n            early_vision_telemetry_.mismatch_world_cells.push_back(q);\n            const auto target = error0 + q;\n            const auto db = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;\n            const auto branch = static_cast<std::uint16_t>(q % cfg_.dendrites_per_neuron);\n            dendrite_v_[db + branch] += 1.10F + 0.20F * std::min(2.0F, innovation);\n            activate(target);\n        }\n\n        if (visual_world_error_baseline_.size() == kWorldPlane) {\n            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {\n                const float e = position_error[q];\n                float& baseline = visual_world_error_baseline_[q];\n                if (!have_error_baseline) baseline = e;\n                else baseline += 0.08F * (e - baseline);\n            }\n        }\n    }\n'''
if old not in s: raise SystemExit('visual error emission anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)
