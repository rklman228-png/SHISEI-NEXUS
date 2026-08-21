from pathlib import Path

# Round 17: separate sustained luminance structure from temporal motion.
# The retina already has dedicated Motion ON/OFF pathways. Feeding 30% of the
# previous retinal image into Lum ON/OFF made static structure depend strongly
# on saccade order because the same retinal receptor had just viewed another
# world location. Keep Lum ON/OFF as sustained center-surround; temporal contrast
# remains fully available through Motion ON/OFF. No semantic information exists.

p = Path('src/vision.cpp')
s = p.read_text()
old = '''                const float lum_drive = 2.20F * (center_lum - surround_lum) +\n                                        0.30F * temporal;\n'''
new = '''                // Sustained luminance structure must not inherit the previous\n                // world location merely because a saccade reused this retinal\n                // receptor. Temporal contrast has its own Motion ON/OFF pathway.\n                const float lum_drive = 2.20F * (center_lum - surround_lum);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Temporal contrast has its own Motion ON/OFF pathway' not in s:
    raise SystemExit('round17 sustained luminance anchor missing')
p.write_text(s)
