from pathlib import Path

p = Path('src/visual_detail_cortex.cpp')
s = p.read_text()
old = '''    const bool continue_scan = visual_scan_valid_ && scan_gap <= 320ULL && scan_gaze_jump <= 0.22F &&\n        visual_scan_trace_.size() == kWorldFeatureCells &&\n        visual_scan_observations_.size() == kWorldFeatureCells;\n'''
new = '''    // Saccade amplitude is not a scene boundary. A large eye movement can still\n    // inspect another part of the same world; temporal discontinuity ends the\n    // current scan instead.\n    const bool continue_scan = visual_scan_valid_ && scan_gap <= 320ULL &&\n        visual_scan_trace_.size() == kWorldFeatureCells &&\n        visual_scan_observations_.size() == kWorldFeatureCells;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Saccade amplitude is not a scene boundary' not in s:
    raise SystemExit('round1 continuation anchor missing')
p.write_text(s)
