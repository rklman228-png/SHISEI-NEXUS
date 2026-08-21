from pathlib import Path

# Round 28: separate sustained structural contrast from slow receptor/pupil
# history. The ordinary cone/rod planes, adaptation state and temporal motion
# remain untouched. In parallel, the retina keeps instantaneous optical L/M/S
# signals before pupil gain and receptor-local adaptation; sustained Lum/RG/BY
# ganglion drives use divisive center-surround contrast from this fast pathway.
# Thus a saccade does not change scene structure merely because a different
# receptor had a different previous adaptation state. This is low-level retinal
# physiology only: no object, face, landmark or identity information exists.

p = Path('src/vision.cpp')
s = p.read_text()

# Add instantaneous structural planes next to the adapted retinal planes.
old = '''    std::array<std::vector<float>, 2> l_plane, m_plane, s_plane, rod_plane, lum_plane, old_lum;\n'''
new = '''    std::array<std::vector<float>, 2> l_plane, m_plane, s_plane, rod_plane, lum_plane, old_lum;\n    std::array<std::vector<float>, 2> structural_lum, structural_rg, structural_by;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'structural_lum, structural_rg, structural_by' not in s:
    raise SystemExit('round28 structural planes declaration anchor missing')

old = '''        old_lum[eye].assign(rplane, 0.0F);\n        if (collect_debug) result.debug.retinal_rgb[eye].assign(rplane, {});\n'''
new = '''        old_lum[eye].assign(rplane, 0.0F);\n        structural_lum[eye].assign(rplane, 0.0F);\n        structural_rg[eye].assign(rplane, 0.0F);\n        structural_by[eye].assign(rplane, 0.0F);\n        if (collect_debug) result.debug.retinal_rgb[eye].assign(rplane, {});\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'structural_lum[eye].assign' not in s:
    raise SystemExit('round28 structural allocation anchor missing')

# Capture optical cone-like signals BEFORE pupil_gain_ and slow adaptation.
old = '''                rgb.r = clamp01(rgb.r * pupil_gain_);\n                rgb.g = clamp01(rgb.g * pupil_gain_);\n                rgb.b = clamp01(rgb.b * pupil_gain_);\n                const float raw_l = clamp01(0.381F * rgb.r + 0.578F * rgb.g + 0.041F * rgb.b);\n'''
new = '''                const auto p = static_cast<std::size_t>(y) * rside + x;\n                const float optical_l = clamp01(0.381F * rgb.r + 0.578F * rgb.g + 0.041F * rgb.b);\n                const float optical_m = clamp01(0.197F * rgb.r + 0.724F * rgb.g + 0.079F * rgb.b);\n                const float optical_s = clamp01(0.024F * rgb.r + 0.129F * rgb.g + 0.847F * rgb.b);\n                structural_lum[eye][p] = 0.50F * (optical_l + optical_m);\n                structural_rg[eye][p] = optical_l - optical_m;\n                structural_by[eye][p] = optical_s - 0.50F * (optical_l + optical_m);\n\n                rgb.r = clamp01(rgb.r * pupil_gain_);\n                rgb.g = clamp01(rgb.g * pupil_gain_);\n                rgb.b = clamp01(rgb.b * pupil_gain_);\n                const float raw_l = clamp01(0.381F * rgb.r + 0.578F * rgb.g + 0.041F * rgb.b);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'const float optical_l' not in s:
    raise SystemExit('round28 pre-adaptation capture anchor missing')

# Remove duplicate p declaration later in the receptor block.
s = s.replace(
    '''                const auto ri = receptor_index(eye, x, y);\n                const auto p = static_cast<std::size_t>(y) * rside + x;\n''',
    '''                const auto ri = receptor_index(eye, x, y);\n''', 1)

# After rounds18/19 have stabilized the existing equations, replace sustained
# drives with the instantaneous optical contrast planes. Motion still uses the
# adapted old/current luminance temporal signal below.
old = '''                const float center_lum = mean_at(lum_plane[eye], cx, cy, center_r);\n                const float surround_lum = mean_at(lum_plane[eye], cx, cy, surround_r);\n                const float prev_center = mean_at(old_lum[eye], cx, cy, center_r);\n'''
new = '''                const float center_lum = mean_at(lum_plane[eye], cx, cy, center_r);\n                const float surround_lum = mean_at(lum_plane[eye], cx, cy, surround_r);\n                const float structural_center_lum = mean_at(structural_lum[eye], cx, cy, center_r);\n                const float structural_surround_lum = mean_at(structural_lum[eye], cx, cy, surround_r);\n                const float prev_center = mean_at(old_lum[eye], cx, cy, center_r);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'structural_center_lum' not in s:
    raise SystemExit('round28 structural luminance ganglion anchor missing')

# Round18 final luminance equation.
old = '''                const float lum_den = 0.08F + 0.5F * (center_lum + surround_lum);\n                const float lum_drive = 1.10F *\n                    ((center_lum - surround_lum) / lum_den);\n'''
new = '''                const float lum_den = 0.055F +\n                    0.5F * (structural_center_lum + structural_surround_lum);\n                const float lum_drive = 1.18F *\n                    ((structural_center_lum - structural_surround_lum) / lum_den);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'structural_center_lum - structural_surround_lum' not in s:
    raise SystemExit('round28 round18 luminance equation anchor missing')

old = '''                const float center_rg = mean_at(rg, cx, cy, center_r);\n                const float surround_rg = mean_at(rg, cx, cy, surround_r);\n                const float center_by = mean_at(by, cx, cy, center_r);\n                const float surround_by = mean_at(by, cx, cy, surround_r);\n'''
new = '''                const float center_rg = mean_at(structural_rg[eye], cx, cy, center_r);\n                const float surround_rg = mean_at(structural_rg[eye], cx, cy, surround_r);\n                const float center_by = mean_at(structural_by[eye], cx, cy, center_r);\n                const float surround_by = mean_at(structural_by[eye], cx, cy, surround_r);\n'''
if old in s:
    s = s.replace(old, new, 1)
elif 'mean_at(structural_rg[eye]' not in s:
    raise SystemExit('round28 structural chromatic ganglion anchor missing')

# Round19 final colour equations use the structural luminance denominator too.
old = '''                const float rg_den = 0.10F + center_lum + 0.35F * surround_lum;\n                const float by_den = 0.10F + center_lum + 0.30F * surround_lum;\n'''
new = '''                const float rg_den = 0.075F + structural_center_lum +\n                                     0.35F * structural_surround_lum;\n                const float by_den = 0.075F + structural_center_lum +\n                                     0.30F * structural_surround_lum;\n'''
if old in s:
    s = s.replace(old, new, 1)
elif '0.075F + structural_center_lum' not in s:
    raise SystemExit('round28 round19 chromatic denominator anchor missing')

p.write_text(s)
