from pathlib import Path

# The world sheet should preserve the information carried by retinal firing
# rate/response, not re-quantize it through a second spike-count threshold.
# Spiking eye/binocular cells still exist and project onward; this only makes
# the local feed-forward retinotopic drive use the analog rate available at
# their input, like rate-coded ganglion/LGN drive into cortex.

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''            const float binocular = static_cast<float>(visual_detail_binocular_frame_counts_[rel]);\n            const float monocular_support = 0.18F * static_cast<float>(\n                visual_detail_eye_frame_counts_[left] + visual_detail_eye_frame_counts_[right]);\n            const float activity = std::sqrt(std::max(0.0F, binocular + monocular_support));\n            if (activity <= 0.0F) continue;\n'''
new = '''            const float left_rate = visual_detail_eye_frame_response_[left];\n            const float right_rate = visual_detail_eye_frame_response_[right];\n            const float paired_rate = 0.5F * (left_rate + right_rate);\n            const float total_rate = left_rate + right_rate;\n            const float eye_balance = total_rate > 1.0e-6F\n                ? 1.0F - std::min(1.0F, std::abs(left_rate - right_rate) / total_rate)\n                : 0.0F;\n            const float coincidence = std::sqrt(std::max(\n                0.0F, static_cast<float>(visual_detail_binocular_frame_counts_[rel])));\n            // Continuous retinal rate carries the spatial detail. Coincident\n            // binocular spikes provide only a small reliability gain instead\n            // of becoming the quantized feature value themselves.\n            const float activity = std::sqrt(std::max(0.0F, paired_rate)) *\n                                   (0.88F + 0.12F * eye_balance) +\n                                   0.06F * coincidence;\n            if (activity <= 0.0F) continue;\n'''
if old not in s: raise SystemExit('spike-count world activity anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)
