from pathlib import Path

# Round 18: make sustained luminance contrast robust to receptor-local gain.
# After a saccade, the same world edge lands on photoreceptors with different
# adaptation histories. A raw center-surround difference therefore changes with
# retinal gain even when scene structure is unchanged. Use a Weber-like local
# ratio for Lum ON/OFF so common multiplicative gain largely cancels; temporal
# information remains on Motion ON/OFF. This is generic retinal physiology only.

p = Path('src/vision.cpp')
s = p.read_text()
old = '''                // Sustained luminance structure must not inherit the previous\n                // world location merely because a saccade reused this retinal\n                // receptor. Temporal contrast has its own Motion ON/OFF pathway.\n                const float lum_drive = 2.20F * (center_lum - surround_lum);\n'''
new = '''                // Sustained luminance structure must not inherit either the\n                // previous world location or its receptor-local gain history.\n                // A Weber-like center/surround ratio suppresses common gain\n                // changes while retaining local edge polarity and strength.\n                const float lum_den = 0.08F + 0.5F * (center_lum + surround_lum);\n                const float lum_drive = 1.10F *\n                    ((center_lum - surround_lum) / lum_den);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Weber-like center/surround ratio' not in s:
    raise SystemExit('round18 sustained luminance anchor missing')
p.write_text(s)
