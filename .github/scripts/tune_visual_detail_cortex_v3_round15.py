from pathlib import Path

# Final spatial error population: prediction error remains continuous for
# energy/learning, but nearby high-error cells compete laterally so one local
# source recruits one error neuron rather than a cloud of redundant neighbours.
# This is generic retinotopic inhibition; it has no object/person/task labels.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
start_marker = '''    if (had_prediction) {\n        const bool have_error_baseline = visual_world_error_baseline_.size() == kWorldPlane &&\n'''
end_marker = '''    visual_world_prediction_valid_ = true;\n'''
start = s.find(start_marker)
end = s.find(end_marker, start)
if start < 0 or end < 0: raise SystemExit('prediction-error block anchors missing')
old = s[start:end]
new = r'''    if (had_prediction) {
        const bool have_error_baseline = visual_world_error_baseline_.size() == kWorldPlane &&
            std::any_of(visual_world_error_baseline_.begin(), visual_world_error_baseline_.end(),
                        [](float v) { return v > 1.0e-6F; });
        early_vision_telemetry_.prediction_innovation_field.assign(kWorldPlane, 0.0F);

        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            const float e = position_error[q];
            early_vision_telemetry_.prediction_error_energy += e;
            early_vision_telemetry_.fine_prediction_error_energy += position_fine_error[q];
            const float expected_error = have_error_baseline
                ? visual_world_error_baseline_[q] : 0.0F;
            const float innovation = have_error_baseline
                ? std::max(0.0F, e - (1.08F * expected_error + 0.055F))
                : e;
            early_vision_telemetry_.prediction_innovation_field[q] = innovation;
        }

        // Strong local prediction errors compete in a ~5-cell Chebyshev
        // neighbourhood. The 96x96 world sheet therefore keeps spatially
        // distinct surprises separate while suppressing redundant clouds from
        // one edge/texture transition. Raw error energy above is untouched.
        std::vector<std::uint32_t> candidates;
        candidates.reserve(kWorldPlane / 8U);
        for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
            if (position_error[q] > 1.75F) candidates.push_back(q);
        }
        std::sort(candidates.begin(), candidates.end(), [&](std::uint32_t a, std::uint32_t b) {
            return position_error[a] > position_error[b];
        });

        std::vector<std::uint32_t> selected;
        selected.reserve(candidates.size());
        constexpr int inhibition_radius = 5;
        for (const auto q : candidates) {
            const int x = static_cast<int>(q % kWorldSide);
            const int y = static_cast<int>(q / kWorldSide);
            bool suppressed = false;
            for (const auto kept : selected) {
                const int kx = static_cast<int>(kept % kWorldSide);
                const int ky = static_cast<int>(kept / kWorldSide);
                if (std::max(std::abs(x - kx), std::abs(y - ky)) <= inhibition_radius) {
                    suppressed = true;
                    break;
                }
            }
            if (suppressed) continue;
            selected.push_back(q);

            early_vision_telemetry_.mismatch_world_cells.push_back(q);
            const auto target = error0 + q;
            const auto db = static_cast<std::size_t>(target) * cfg_.dendrites_per_neuron;
            const auto branch = static_cast<std::uint16_t>(q % cfg_.dendrites_per_neuron);
            const float innovation = early_vision_telemetry_.prediction_innovation_field[q];
            dendrite_v_[db + branch] += 1.10F + 0.20F * std::min(2.0F,
                std::max(position_error[q], innovation));
            activate(target);
        }

        if (visual_world_error_baseline_.size() == kWorldPlane) {
            for (std::uint32_t q = 0; q < kWorldPlane; ++q) {
                const float e = position_error[q];
                float& baseline = visual_world_error_baseline_[q];
                if (!have_error_baseline) baseline = e;
                else baseline += 0.08F * (e - baseline);
            }
        }
    }

'''
s = s[:start] + new + s[end:]
p.write_text(s)
