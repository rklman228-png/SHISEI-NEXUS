from pathlib import Path

p = Path('include/shisei/brain.hpp')
s = p.read_text()
anchor = '    std::vector<float> visual_world_prediction_;\n'
addition = '    std::vector<float> visual_world_prediction_variance_;\n'
if addition not in s:
    if anchor not in s: raise SystemExit('prediction state anchor missing')
    s = s.replace(anchor, anchor + addition, 1)
p.write_text(s)

p = Path('src/brain_core.cpp')
s = p.read_text()
# State allocation follows the round3/4 stable feature representation.
old = '        visual_world_prediction_.assign(kStableFeatureCells, 0.0F);\n        visual_world_prediction_confidence_.assign(kV1Plane, 0.0F);\n'
new = '        visual_world_prediction_.assign(kStableFeatureCells, 0.0F);\n        visual_world_prediction_variance_.assign(kStableFeatureCells, 0.035F);\n        visual_world_prediction_confidence_.assign(kV1Plane, 0.0F);\n'
if old in s:
    s = s.replace(old, new, 1)
elif 'visual_world_prediction_variance_.assign(kStableFeatureCells' not in s:
    raise SystemExit('stable prediction allocation anchor missing')
old = '        visual_world_prediction_.clear();\n        visual_world_prediction_confidence_.clear();\n'
new = '        visual_world_prediction_.clear();\n        visual_world_prediction_variance_.clear();\n        visual_world_prediction_confidence_.clear();\n'
if old in s:
    s = s.replace(old, new, 1)

# Require uncertainty state in the finalized cortical representation.
old = '        visual_world_prediction_.size() != kStableFeatureCells ||\n        visual_world_prediction_confidence_.size() != kV1Plane) return false;\n'
new = '        visual_world_prediction_.size() != kStableFeatureCells ||\n        visual_world_prediction_variance_.size() != kStableFeatureCells ||\n        visual_world_prediction_confidence_.size() != kV1Plane) return false;\n'
if old in s:
    s = s.replace(old, new, 1)
elif 'visual_world_prediction_variance_.size() != kStableFeatureCells' not in s:
    raise SystemExit('finalize precondition anchor missing')

# Normalize prediction error by the variability learned from repeated fixations.
start = s.index('    const auto coarse_error =', s.index('bool Brain::finalize_visual_detail_frame() {'))
end = s.index('    bool any_error = false;', start)
new_errors = r'''    const auto normalized_feature_error = [&](std::uint32_t ch, std::uint32_t cur, std::uint32_t pred) {
        const auto pi = static_cast<std::size_t>(ch) * kV1Plane + pred;
        const auto ci = static_cast<std::size_t>(ch) * kV1Plane + cur;
        const float d = std::abs(world[ci] - visual_world_prediction_[pi]);
        // Expected local variance acts like predictive precision. Repeated
        // saccade/illumination jitter becomes low-precision and stops dominating
        // surprise, while stable micro-detail remains high-precision.
        const float sigma = std::sqrt(0.018F + std::max(0.0F, visual_world_prediction_variance_[pi]));
        return std::min(3.0F, d / sigma);
    };
    const auto coarse_error = [&](std::uint32_t cur, std::uint32_t pred) {
        float sum = 0.0F, maxd = 0.0F;
        for (std::uint32_t ch = 0; ch < kCoarseChannels; ++ch) {
            const float z = normalized_feature_error(ch, cur, pred);
            sum += z;
            maxd = std::max(maxd, z);
        }
        return 0.16F * maxd + 0.026F * sum;
    };
    const auto fine_error = [&](std::uint32_t cur, std::uint32_t pred) {
        float sum = 0.0F, maxd = 0.0F;
        for (std::uint32_t ch = kFineBegin; ch < kStableFeatureChannels; ++ch) {
            const float z = normalized_feature_error(ch, cur, pred);
            sum += z;
            maxd = std::max(maxd, z);
        }
        return 0.19F * maxd + 0.032F * sum;
    };

'''
s = s[:start] + new_errors + s[end:]

# Replace the predictor update with mean + variance learning. Variance is based on
# pre-update residuals so predictable changes raise uncertainty only where they recur.
start = s.index('    // Faster confidence-weighted acquisition', s.index('bool Brain::finalize_visual_detail_frame() {'))
end = s.index('    visual_world_prediction_valid_ = true;', start)
new_update = r'''    // Learn both expected feature value and expected variability. This is a
    // generic predictive-coding precision map, not a recognition template.
    for (std::uint32_t cell = 0; cell < kV1Plane; ++cell) {
        if (coverage[cell] < 0.07F) continue;
        auto& conf = visual_world_prediction_confidence_[cell];
        const bool known = conf >= 0.12F;
        const float alpha = known ? 0.16F : 1.0F;
        const float var_alpha = known ? 0.14F : 1.0F;
        for (std::uint32_t ch = 0; ch < kStableFeatureChannels; ++ch) {
            const auto i = static_cast<std::size_t>(ch) * kV1Plane + cell;
            if (known) {
                const float residual = world[i] - visual_world_prediction_[i];
                const float r2 = std::min(2.0F, residual * residual);
                visual_world_prediction_variance_[i] =
                    (1.0F - var_alpha) * visual_world_prediction_variance_[i] + var_alpha * r2;
                visual_world_prediction_[i] += alpha * residual;
            } else {
                visual_world_prediction_[i] = world[i];
                visual_world_prediction_variance_[i] = 0.020F;
            }
        }
        conf = std::min(1.0F, conf + 0.30F * std::min(1.0F, coverage[cell]));
    }
'''
s = s[:start] + new_update + s[end:]

# Precision-normalized errors are slightly larger at truly stable unexpected
# features, so require stronger local evidence before emitting mismatch islands.
s = s.replace('if (error < 0.34F || (fine < 0.205F && error < 0.46F)) continue;',
              'if (error < 0.42F || (fine < 0.245F && error < 0.54F)) continue;', 1)
p.write_text(s)
