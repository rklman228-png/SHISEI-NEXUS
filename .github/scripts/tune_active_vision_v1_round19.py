from pathlib import Path

# Round 19: stabilize chromatic opponent structure across saccades.
# L/M/S cone outputs share receptor-local adaptation, so raw RG/BY opponent
# amplitudes can drift when the same world patch lands on receptors with a
# different gain history. Divisive normalization by local luminance preserves
# opponent sign/detail while cancelling common gain. No semantic information.

p = Path('src/vision.cpp')
s = p.read_text()
old = '''                const float rg_drive = 2.35F * (center_rg - 0.35F * surround_rg);\n                const float by_drive = 2.20F * (center_by - 0.30F * surround_by);\n'''
new = '''                // Chromatic opponent cells also use divisive local gain\n                // control. The denominator is achromatic, so actual RG/BY\n                // polarity remains available while receptor gain history is\n                // suppressed across saccades.\n                const float rg_den = 0.10F + center_lum + 0.35F * surround_lum;\n                const float by_den = 0.10F + center_lum + 0.30F * surround_lum;\n                const float rg_drive = 1.18F *\n                    ((center_rg - 0.35F * surround_rg) / rg_den);\n                const float by_drive = 1.12F *\n                    ((center_by - 0.30F * surround_by) / by_den);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'Chromatic opponent cells also use divisive local gain' not in s:
    raise SystemExit('round19 chromatic normalization anchor missing')
p.write_text(s)
