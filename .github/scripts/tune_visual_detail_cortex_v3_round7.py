from pathlib import Path

# First-order predictive coding: store the latest world-feature value and a
# learned short-term trend. This predicts smooth retinal adaptation instead of
# repeatedly treating it as spatial novelty.

p = Path('include/shisei/brain.hpp')
s = p.read_text()
old = '''    std::vector<float> visual_world_prediction_mean_;\n    std::vector<float> visual_world_prediction_variance_;\n    std::vector<std::uint16_t> visual_world_prediction_observations_;\n'''
new = '''    std::vector<float> visual_world_prediction_mean_;\n    std::vector<float> visual_world_prediction_variance_;\n    std::vector<float> visual_world_prediction_trend_;\n    std::vector<std::uint16_t> visual_world_prediction_observations_;\n'''
if old not in s: raise SystemExit('prediction state declaration anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''        visual_world_prediction_mean_.clear();\n        visual_world_prediction_variance_.clear();\n        visual_world_prediction_observations_.clear();\n'''
new = '''        visual_world_prediction_mean_.clear();\n        visual_world_prediction_variance_.clear();\n        visual_world_prediction_trend_.clear();\n        visual_world_prediction_observations_.clear();\n'''
if old not in s: raise SystemExit('prediction state clear anchor missing')
s = s.replace(old, new, 1)

old = '''    visual_world_prediction_mean_.assign(kWorldFeatureCells, 0.0F);\n    visual_world_prediction_variance_.assign(kWorldFeatureCells, 0.0F);\n    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);\n'''
new = '''    visual_world_prediction_mean_.assign(kWorldFeatureCells, 0.0F);\n    visual_world_prediction_variance_.assign(kWorldFeatureCells, 0.0F);\n    visual_world_prediction_trend_.assign(kWorldFeatureCells, 0.0F);\n    visual_world_prediction_observations_.assign(kWorldFeatureCells, 0U);\n'''
if old not in s: raise SystemExit('prediction state assign anchor missing')
s = s.replace(old, new, 1)

old = '''                const float mean = visual_world_prediction_mean_[idx];\n                const float variance = visual_world_prediction_variance_[idx];\n                const float sigma = std::sqrt(std::max(0.0025F, variance));\n                const float tolerance = 0.115F + 1.45F * sigma;\n                const float excess = std::max(0.0F, std::abs(current - mean) - tolerance);\n'''
new = '''                const float mean = visual_world_prediction_mean_[idx];\n                const float trend = obs >= 2U ? visual_world_prediction_trend_[idx] : 0.0F;\n                const float predicted = mean + trend;\n                const float variance = visual_world_prediction_variance_[idx];\n                const float sigma = std::sqrt(std::max(0.0025F, variance));\n                const float tolerance = 0.115F + 1.45F * sigma;\n                const float excess = std::max(0.0F, std::abs(current - predicted) - tolerance);\n'''
if old not in s: raise SystemExit('prediction comparison anchor missing')
s = s.replace(old, new, 1)

old = '''            if (obs == 0U) {\n                visual_world_prediction_mean_[idx] = current;\n                visual_world_prediction_variance_[idx] = 0.0025F;\n                visual_world_prediction_observations_[idx] = 1U;\n            } else {\n                // Early in a fixation sequence the retina is still adapting,\n                // so the cortical prediction mean must follow that smooth trend\n                // quickly. Treating the trend itself as variance would make a\n                // later local detail change look normal, so variance learns more\n                // conservatively from the residual after the mean update.\n                const float mean_alpha = obs < 4U ? 0.62F : 0.055F;\n                const float variance_alpha = obs < 4U ? 0.08F : 0.055F;\n                const float old_mean = visual_world_prediction_mean_[idx];\n                const float delta = current - old_mean;\n                const float new_mean = old_mean + mean_alpha * delta;\n                visual_world_prediction_mean_[idx] = new_mean;\n                const float residual = current - new_mean;\n                visual_world_prediction_variance_[idx] =\n                    (1.0F - variance_alpha) * visual_world_prediction_variance_[idx] +\n                    variance_alpha * residual * residual;\n                if (visual_world_prediction_observations_[idx] !=\n                    std::numeric_limits<std::uint16_t>::max()) {\n                    ++visual_world_prediction_observations_[idx];\n                }\n            }\n'''
new = '''            if (obs == 0U) {\n                visual_world_prediction_mean_[idx] = current;\n                visual_world_prediction_variance_[idx] = 0.0025F;\n                visual_world_prediction_trend_[idx] = 0.0F;\n                visual_world_prediction_observations_[idx] = 1U;\n            } else {\n                const float old_value = visual_world_prediction_mean_[idx];\n                const float observed_delta = current - old_value;\n                const float old_trend = visual_world_prediction_trend_[idx];\n                const float trend_alpha = obs < 4U ? 0.72F : 0.18F;\n                const float new_trend = old_trend + trend_alpha * (observed_delta - old_trend);\n                visual_world_prediction_trend_[idx] = new_trend;\n                visual_world_prediction_mean_[idx] = current;\n\n                const float predicted_before_update = old_value + (obs >= 2U ? old_trend : 0.0F);\n                const float residual = current - predicted_before_update;\n                const float variance_alpha = obs < 4U ? 0.07F : 0.04F;\n                visual_world_prediction_variance_[idx] =\n                    (1.0F - variance_alpha) * visual_world_prediction_variance_[idx] +\n                    variance_alpha * residual * residual;\n                if (visual_world_prediction_observations_[idx] !=\n                    std::numeric_limits<std::uint16_t>::max()) {\n                    ++visual_world_prediction_observations_[idx];\n                }\n            }\n'''
if old not in s: raise SystemExit('prediction update anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)
