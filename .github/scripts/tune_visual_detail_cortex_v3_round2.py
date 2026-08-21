from pathlib import Path

p = Path('tests/visual_detail_v3.cpp')
s = p.read_text()
old = '''    b.set_gaze(0.5F, 0.5F);\n    b.present_visual_frame(expected, 70U, false);\n    b.present_visual_frame(observed, 70U, false);\n    assert(b.motor_begin_id() == motor);\n'''
new = '''    b.set_gaze(0.5F, 0.5F);\n    // Two ordinary fixations let generic predictive coding estimate the\n    // retina's own adaptation variance before the comparison fixation.\n    b.present_visual_frame(expected, 70U, false);\n    b.present_visual_frame(expected, 70U, false);\n    b.present_visual_frame(observed, 70U, false);\n    assert(b.motor_begin_id() == motor);\n'''
if old not in s: raise SystemExit('comparison fixation anchor missing')
s = s.replace(old, new, 1)
p.write_text(s)
