from pathlib import Path

# Round 22: stabilize the finer 12x12 retinotopic code by making the
# trans-saccadic world estimate prefer repeated, consistent observations over
# one fixation's peak response. Smaller tiles expose single-sample retinal gain
# outliers that the coarser 8x8 code used to average away. This changes only
# generic low-level pooling; no semantic features or labels are added.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''            const float cv = sigma / (0.10F + mean);\n            const float magnitude_reliability = 1.0F / (1.0F + 1.05F * cv);\n\n            const float polarity_variance = obs > 1U\n                ? visual_scan_pair_polarity_m2_[idx] / static_cast<float>(obs - 1U) : 0.10F;\n            const float polarity_reliability =\n                1.0F / (1.0F + 1.20F * std::sqrt(std::max(0.0F, polarity_variance)));\n            const float support = std::min(\n                1.0F, 0.38F + 0.20F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));\n            const float magnitude = (0.58F * peak + 0.42F * mean) *\n                                    magnitude_reliability * support;\n'''
new = '''            const float cv = sigma / (0.10F + mean);\n            // Fine retinotopy must not let one adapted receptor sample own a\n            // world feature. Repeated agreement is stronger evidence than a\n            // one-fixation peak, while a genuinely new single observation is\n            // still retained at reduced confidence.\n            const float magnitude_reliability = 1.0F / (1.0F + 1.80F * cv);\n\n            const float polarity_variance = obs > 1U\n                ? visual_scan_pair_polarity_m2_[idx] / static_cast<float>(obs - 1U) : 0.10F;\n            const float polarity_reliability =\n                1.0F / (1.0F + 1.55F * std::sqrt(std::max(0.0F, polarity_variance)));\n            const float support = std::min(\n                1.0F, 0.20F + 0.25F * static_cast<float>(std::min<std::uint16_t>(obs, 4U)));\n            const float magnitude = (0.15F * peak + 0.85F * mean) *\n                                    magnitude_reliability * support;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Repeated agreement is stronger evidence' not in s:
    raise SystemExit('round22 stable-pair pooling anchor missing')
p.write_text(s)
