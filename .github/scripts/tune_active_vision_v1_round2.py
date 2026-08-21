from pathlib import Path

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()

old = '''        const float retention = std::exp(-static_cast<float>(scan_gap) / 900.0F);\n        for (auto& v : visual_scan_trace_) v *= retention;\n        if (scan_gaze_jump > 0.008F &&\n'''
new = '''        // A scan is a set of complementary fixations on one continuing scene.\n        // Do not privilege whichever patch happened to be inspected last: the\n        // max-pooled world trace is commutative across fixation order and is\n        // cleared only when the temporal scan boundary is crossed.\n        if (scan_gaze_jump > 0.008F &&\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'max-pooled world trace is commutative' not in s:
    raise SystemExit('round2 retention anchor missing')

old = '''            const float seen = static_cast<float>(std::min<std::uint16_t>(8U, visual_scan_observations_[idx]));\n            const float score = v * (1.0F + 0.025F * seen);\n            candidates.emplace_back(score, q);\n'''
new = '''            // Observation count is useful reliability telemetry, but must not\n            // change the identity of the scan cue merely because one fixation\n            // happened earlier or overlapped another. Rank by the retained\n            // gaze-stable feature itself.\n            const float score = v;\n            candidates.emplace_back(score, q);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Rank by the retained' not in s:
    raise SystemExit('round2 ranking anchor missing')

p.write_text(s)
